#include "BoardNavigationController.h"
#include "Misc/ConfigCacheIni.h"
#include "BoardPauseMenu.h"
#include "BoardParchmentStyle.h"
#include "BoardSfxBank.h"
#include "TravellerLocomotionComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "BoardBiomeTravel.h"
#include "BoardNavigationSettings.h"
#include "BoardObjectiveDirections.h"
#include "BoardTextSettings.h"
#include "BoardRumorWidget.h"
#include "BoardDecisionWidget.h"
#include "BoardRunPresentation.h"
#include "BoardRunSubsystem.h"
#include "BoardRunRules.h"
#include "BoardVisualTransition.h"
#include "BoardTurnResolutionWidget.h"
#include "BoardInventoryWidget.h"
#include "BoardTutorialWidget.h"
#include "GameFramework/SaveGame.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"
#include "Widgets/SViewport.h"

DEFINE_LOG_CATEGORY_STATIC(LogBoardNavigation, Log, All);

namespace
{
constexpr TCHAR PreviousBoardSeedOption[] = TEXT("PreviousBoardSeed");
constexpr float WalkBlendTime = 0.16f;

UAnimInstance* GetPawnAnimInstance(APawn* Pawn)
{
    const ACharacter* Character = Cast<ACharacter>(Pawn);
    USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
    return Mesh ? Mesh->GetAnimInstance() : nullptr;
}

FText GetBoardNodeLabel(const FBoardNavigationNode& Node)
{
    if (Node.bIsFinish)
    {
        return NSLOCTEXT("BoardNavigation", "Finish", "Finish");
    }
    switch (Node.NodeType)
    {
    case EBoardNodeType::Graveyard:
        return NSLOCTEXT("BoardNavigation", "Encounter", "Encounter");
    case EBoardNodeType::Rumor:
        return Node.bLocalInn ? NSLOCTEXT("BoardNavigation", "LocalInn", "Local Inn")
            : NSLOCTEXT("BoardNavigation", "VillagerInteraction", "Villager");
    default:
        return NSLOCTEXT("BoardNavigation", "Travel", "Travel");
    }
}

AActor* FindBoardGenerator(UWorld& World)
{
    for (TActorIterator<AActor> It(&World); It; ++It)
    {
        if (It->FindFunction(TEXT("GetBoardData"))
            && FindFProperty<FMulticastDelegateProperty>(It->GetClass(), TEXT("OnBoardGenerated")))
        {
            return *It;
        }
    }
    return nullptr;
}

bool SetBoardSeed(AActor& Board, int32 Seed)
{
    if (const auto* Property = FindFProperty<FIntProperty>(Board.GetClass(), TEXT("GenerationSeed")))
    {
        Property->SetPropertyValue_InContainer(&Board, Seed);
        return true;
    }
    return false;
}


}

ABoardNavigationGameMode::ABoardNavigationGameMode()
{
    static ConstructorHelpers::FClassFinder<APawn> BoardPawn(TEXT("/Game/RomanianPCG/Characters/Player/BP_BoardTraveller_Test"));
    DefaultPawnClass = BoardPawn.Class;
    PlayerControllerClass = ABoardNavigationController::StaticClass();
    HUDClass = ABoardNavigationHUD::StaticClass();
}

void ABoardNavigationGameMode::StartPlay()
{
    if (AActor* Generator = FindBoardGenerator(*GetWorld()))
    {
        if (const FBoardReturnState* Return = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>()->GetBoardReturn())
        {
            SetBoardSeed(*Generator, Return->Seed);
        }
        else if (UGameplayStatics::HasOption(OptionsString, TEXT("RunSeed")))
        {
            SetBoardSeed(*Generator, UGameplayStatics::GetIntOption(OptionsString, TEXT("RunSeed"), 0));
        }
        else if (GetDefault<UBoardNavigationSettings>()->bRandomizeSeedOnNewRun)
        {
            int32 Seed = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->ChooseNewRunSeed();
            const int32 PreviousSeed = UGameplayStatics::GetIntOption(OptionsString, PreviousBoardSeedOption, INDEX_NONE);
            if (Seed == PreviousSeed)
            {
                Seed ^= 1;
            }
            SetBoardSeed(*Generator, Seed);
        }
    }
    Super::StartPlay();
}

ABoardNavigationController::ABoardNavigationController()
{
    bShowMouseCursor = true;
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd"));
    WalkAnimation = Walk.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ClosureSign(
        TEXT("/Game/RomanianPCG/Art/ThirdParty/Kenney_Scatter/FBX_format/sign"));
    RoadClosureSignMesh = ClosureSign.Object;
}

void ABoardNavigationController::BeginPlay()
{
    Super::BeginPlay();
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->EnsureMusic(this,false);
    SetBoardInputMode();
    if (IsLocalController() && GetLocalPlayer())
    {
        InventoryWidget = CreateWidget<UBoardInventoryWidget>(this);
        InventoryWidget->AddToPlayerScreen(5);
    }

#if !UE_BUILD_SHIPPING
    bDebug = GetDefault<UBoardNavigationSettings>()->bDrawConnections;
#endif
    AActor* Generator = FindBoardGenerator(*GetWorld());
    if (!Generator)
    {
        UE_LOG(LogBoardNavigation, Error, TEXT("The board map has no generator with the board data contract."));
        return;
    }
    Board = Generator;
    const auto* Event = FindFProperty<FMulticastDelegateProperty>(Generator->GetClass(), TEXT("OnBoardGenerated"));
    BoardGenerated.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(ABoardNavigationController, RefreshBoard));
    Event->AddDelegate(BoardGenerated, Generator);
    RefreshBoard();
    GetWorldTimerManager().SetTimerForNextTick(this, &ABoardNavigationController::ApplyRunConditions);
}

void ABoardNavigationController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopTravelAnimation();
    StopAmbience();
    if (UAudioComponent* Audio=ArrivalSfx.Get()) Audio->Stop();
    ArrivalSfx.Reset();
    if(UAudioComponent* Audio=InnAmbience.Get()) Audio->Stop();
    InnAmbience.Reset();
    ClearBlockedRoadSigns();
    CancelTurnResolution();
    RemoveDecision();
    if (InventoryWidget) { InventoryWidget->RemoveFromParent(); InventoryWidget=nullptr; }
    if (TutorialWidget) { TutorialWidget->RemoveFromParent(); TutorialWidget=nullptr; }
    if (RumorWidget)
    {
        RumorWidget->RemoveFromParent();
        RumorWidget = nullptr;
    }
    if (AActor* Generator = Board.Get())
    {
        if (const auto* Event = FindFProperty<FMulticastDelegateProperty>(Generator->GetClass(), TEXT("OnBoardGenerated")))
        {
            Event->RemoveDelegate(BoardGenerated, Generator);
        }
    }
    Super::EndPlay(EndPlayReason);
}

void ABoardNavigationController::OnPossess(APawn* BoardPawn)
{
    Super::OnPossess(BoardPawn);

    BoardPawn->bUseControllerRotationYaw = false;
    BoardPawn->bUseControllerRotationPitch = false;
    BoardPawn->bUseControllerRotationRoll = false;
    if (ACharacter* BoardCharacter = Cast<ACharacter>(BoardPawn))
    {
        BoardCharacter->GetCharacterMovement()->DisableMovement();
    }
    if (USpringArmComponent* Boom = BoardPawn->FindComponentByClass<USpringArmComponent>())
    {
        const FRotator CameraRotation = Boom->GetComponentRotation();
        Boom->SetUsingAbsoluteRotation(true);
        Boom->SetWorldRotation(CameraRotation);

        // Frame a full outgoing road hop even when it points toward the bottom of the view.
        const UBoardNavigationSettings& Settings = *GetDefault<UBoardNavigationSettings>();
        const float MaxSpacing = FMath::Max(Settings.MinimumNodeSpacing, Settings.MaximumNodeSpacing);
        Boom->TargetArmLength = FMath::Max(Boom->TargetArmLength, 2.4f * MaxSpacing);
        Boom->bDoCollisionTest = false;
        CameraHomeLength=Boom->TargetArmLength;
        CameraHomeRotation=Boom->GetComponentRotation();
        CameraHomeOffset=Boom->TargetOffset;
        CameraPan=CameraPanSmoothed=CameraOrbit=FVector2D::ZeroVector; CameraZoom=1.f;
        bCameraInitialized=true;
    }
    StartAtCurrentNode();
}

void ABoardNavigationController::OnUnPossess()
{
    bCameraInitialized=false;
    const bool bInterruptedJourney=IsTravelling();
    CancelTurnResolution();
    if (bInterruptedJourney && GetGameInstance())
    {
        auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
        Run->CancelCommittedMove();
        Run->ApplyConditions(*GetWorld(),true);
    }
    StopTravelAnimation();
    ActiveLink = nullptr;
    if(RumorWidget) { RumorWidget->RemoveFromParent(); RumorWidget=nullptr; }
    RemoveDecision();
    Super::OnUnPossess();
}

void ABoardNavigationController::OpenPauseMenu() { UBoardPauseMenu::Show(this); }

void ABoardNavigationController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ABoardNavigationController::OpenPauseMenu);
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ABoardNavigationController::NewRun);
    InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ABoardNavigationController::ReplayCurrentRun);
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ABoardNavigationController::ClickArrow);
    InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ABoardNavigationController::FastForwardTurnResolution);
    InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ABoardNavigationController::ZoomCameraIn);
    InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ABoardNavigationController::ZoomCameraOut);
    InputComponent->BindKey(EKeys::Home, IE_Pressed, this, &ABoardNavigationController::ResetBoardCamera);
#if !UE_BUILD_SHIPPING
    InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &ABoardNavigationController::DebugUnlockInventory);
#endif
}

void ABoardNavigationController::RefreshBoard()
{
    if (bRestoringBoardSeed || bBiomeTravelPending || bRunRestartPending)
    {
        return;
    }
    if (bNotifying)
    {
        bRefreshPending = true;
        return;
    }
    TGuardValue<bool> Refreshing(bRefreshing,true);
    bRefreshPending = false;
    CancelTurnResolution();
    RemoveDecision();
    DismissRumor();
    StopTravelAnimation();
    ClearBlockedRoadSigns();
    ActiveLink = nullptr;
    Graph = {};
    RoadSnapshot = {};
    CurrentNode = INDEX_NONE;
    CommittedMoveCost = 0;
    BoardSeed = 0;

    AActor* Generator = Board.Get();
    FBoardRoadSnapshot Snapshot;
    if (!Generator || !Snapshot.Read(*Generator))
    {
        return;
    }
    const UBoardBiomeTravel* Travel = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    if (const FBoardReturnState* Return = Travel->GetBoardReturn(); Return && Return->Seed != Snapshot.Seed)
    {
        UFunction* Regenerate = Generator->FindFunction(TEXT("RegenerateBoard"));
        if (!Regenerate || !SetBoardSeed(*Generator, Return->Seed))
        {
            UE_LOG(LogBoardNavigation, Error, TEXT("Could not restore board seed %d."), Return->Seed);
            return;
        }
        TGuardValue<bool> Restoring(bRestoringBoardSeed, true);
        Generator->ProcessEvent(Regenerate, nullptr);
        Snapshot = {};
        if (!Snapshot.Read(*Generator) || Snapshot.Seed != Return->Seed)
        {
            UE_LOG(LogBoardNavigation, Error, TEXT("Board generation did not restore seed %d."), Return->Seed);
            return;
        }
    }
    UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    const bool bReturning = Travel->GetBoardReturn() != nullptr;
    const UBoardNavigationSettings& Settings = bReturning ? Run->GetRules() : *GetDefault<UBoardNavigationSettings>();
    FString RuleError;
    if (!FBoardRunRules::Validate(Settings, RuleError))
    {
        UE_LOG(LogBoardNavigation, Error, TEXT("Invalid run settings: %s"), *RuleError);
        return;
    }
    if (!Graph.Build(Snapshot, Settings))
    {
        UE_LOG(LogBoardNavigation, Error, TEXT("Seed %d could not produce a valid forward road graph."), Snapshot.Seed);
        Graph = {};
        return;
    }

    const bool bPrepared = bReturning
        ? Run->IsInitialized() && Run->GetState().Seed == Snapshot.Seed
            && FBoardRunRules::AssignNodes(Graph, Settings, Snapshot.Seed, Run->GetState().TerrainAssignmentAttempt,false)
        : Run->BeginRun(Snapshot.Seed, Graph, Settings);
    if (!bPrepared)
    {
        UE_LOG(LogBoardNavigation, Error, TEXT("Could not certify or restore a solvable board assignment."));
        Graph = {};
        return;
    }
    if (bReturning) Run->RestoreFolklore(Graph);
    if (!bReturning && Run->IsTutorialActive())
    {
        // The lesson deliberately detours through advice, trade and an encounter.
        // Protect that guided first run from running out of time or food while
        // practising; regular runs retain their certified economy unchanged.
        Run->TryGrantAdditionalDays(4,TEXT("tutorial/learning-allowance"));
        Run->AdjustResources(0,40);
    }
    if (!bReturning) bReportPresented = false;
    BoardSeed = Snapshot.Seed;
    UE_LOG(LogBoardNavigation, Display, TEXT("Seed %d: %d nodes, routes %dÃ¢â‚¬â€œ%d moves (mean %.1f)."),
        BoardSeed, Graph.Nodes.Num(), Graph.Shortest, Graph.Longest, Graph.Mean);
    RoadSnapshot = Snapshot;
    EnableBridgeDeckQueries();
    StartAtCurrentNode();
    RefreshBlockedRoadSigns();
}

void ABoardNavigationController::EnableBridgeDeckQueries()
{
    // Board travel is scripted (no movement sweep), so query the bridge deck
    // surface explicitly instead of relying on character collision.
    BridgeDeckComponents.Reset();
    if (!GetWorld()) return;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        TArray<UStaticMeshComponent*> MeshComponents;
        It->GetComponents<UStaticMeshComponent>(MeshComponents);
        for (UStaticMeshComponent* Component : MeshComponents)
        {
            const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
            if (!Mesh || !(Mesh->GetName().Contains(TEXT("BridgeDeck")) || Component->GetName().Contains(TEXT("ISM_Bridges")))) continue;
            BridgeDeckComponents.Add(Component);
            Component->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Component->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        }
    }
}

float ABoardNavigationController::BridgeAdjustedPawnZ(const FVector& RoadPosition, float DeltaSeconds) const
{
    const float RoadZ = RoadPosition.Z + PawnHeight;
    if (!GetWorld()) return RoadZ;

    TArray<FHitResult> Hits;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BoardBridgeDeckHeight), false);
    Params.AddIgnoredActor(GetPawn());
    GetWorld()->LineTraceMultiByChannel(Hits,
        RoadPosition + FVector(0.f, 0.f, 240.f),
        RoadPosition - FVector(0.f, 0.f, 140.f),
        ECC_Visibility, Params);

    float TargetZ = RoadZ;
    bool bFoundBridge = false;
    for (const FHitResult& Hit : Hits)
    {
        const UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
        const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
        if (Mesh && (Mesh->GetName().Contains(TEXT("BridgeDeck")) || Component->GetName().Contains(TEXT("ISM_Bridges"))))
        {
            TargetZ = FMath::Max(TargetZ, Hit.ImpactPoint.Z + PawnHeight);
            bFoundBridge = true;
        }
    }

    // Instanced deck meshes may have no usable simple collision. The scripted pawn
    // needs their visible deck height regardless of collision settings.
    if (!bFoundBridge)
    {
        // PCG may finish spawning its instanced bridge decks after RefreshBoard.
        // Recover the component list when the initial registration found none.
        if (BridgeDeckComponents.IsEmpty())
        {
            for (TActorIterator<AActor> It(GetWorld()); It; ++It)
            {
                TArray<UStaticMeshComponent*> Components;
                It->GetComponents<UStaticMeshComponent>(Components);
                for (UStaticMeshComponent* Component : Components)
                    if (const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr)
                        if (Mesh->GetName().Contains(TEXT("BridgeDeck")) || Component->GetName().Contains(TEXT("ISM_Bridges"))) BridgeDeckComponents.Add(Component);
            }
        }
        for (const TWeakObjectPtr<UStaticMeshComponent>& WeakComponent : BridgeDeckComponents)
        {
                const UStaticMeshComponent* Component = WeakComponent.Get();
                const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
                if (!Mesh) continue;
                const FBox DeckBounds = Mesh->GetBoundingBox();
                auto CheckDeck = [&](const FTransform& WorldTransform)
                {
                    const FVector Local = WorldTransform.InverseTransformPosition(RoadPosition);
                    if (Local.X < DeckBounds.Min.X || Local.X > DeckBounds.Max.X ||
                        Local.Y < DeckBounds.Min.Y || Local.Y > DeckBounds.Max.Y) return;
                    const float DeckZ = WorldTransform.TransformPosition(
                        FVector(Local.X, Local.Y, DeckBounds.Max.Z)).Z;
                    TargetZ = FMath::Max(TargetZ, DeckZ + PawnHeight);
                };
                if (const UInstancedStaticMeshComponent* Instances = Cast<UInstancedStaticMeshComponent>(Component))
                {
                    for (int32 Index = 0; Index < Instances->GetInstanceCount(); ++Index)
                    {
                        FTransform WorldTransform;
                        if (Instances->GetInstanceTransform(Index, WorldTransform, true))
                            CheckDeck(WorldTransform);
                    }
                }
                else CheckDeck(Component->GetComponentTransform());
        }
    }
    const APawn* TravelPawn = GetPawn();
    const float CurrentZ = TravelPawn ? TravelPawn->GetActorLocation().Z : RoadZ;
    // The board character's visual feet sit slightly above its capsule base on
    // bridge geometry. Correct that visual gap only while over a raised deck.
    constexpr float BridgeFootInset = 18.f;
    if (TargetZ > RoadZ + 1.f) return TargetZ - BridgeFootInset;
    return FMath::FInterpTo(CurrentZ, RoadZ, DeltaSeconds, 9.f);
}

void ABoardNavigationController::ClearBlockedRoadSigns()
{
    for (const TWeakObjectPtr<AActor>& Sign : BlockedRoadSigns)
    {
        if (Sign.IsValid()) Sign->Destroy();
    }
    BlockedRoadSigns.Reset();
    MarkedBlockedRoadLinks.Reset();
}

void ABoardNavigationController::RefreshBlockedRoadSigns()
{
    const FBoardRoadSnapshot& Snapshot = RoadSnapshot;
    // The physical road is undirected; navigation links are not. Mark reverse-only
    // entrances at junctions without changing the seeded board or gameplay graph.
    UWorld* World = GetWorld();
    if (!World || Graph.Nodes.IsEmpty() || !Graph.Nodes.IsValidIndex(CurrentNode)) return;
    UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (!Run || !Run->IsInitialized()) return;
    const TArray<int32>& Visited = Run->GetState().ArrivedNodeIDs;

    UStaticMesh* SignMesh = RoadClosureSignMesh.Get();
    if (!SignMesh)
    {
        UE_LOG(LogBoardNavigation, Warning, TEXT("Road closure sign mesh was not found."));
        return;
    }

    TMap<int32, int32> TileDegree;
    for (const FIntPoint& Edge : Snapshot.Edges)
    {
        ++TileDegree.FindOrAdd(Edge.X);
        ++TileDegree.FindOrAdd(Edge.Y);
    }

    int32 SignCount = 0;
    for (int32 From = 0; From < Graph.Links.Num(); ++From)
    {
        for (const FBoardRoadLink& Link : Graph.Links[From])
        {
            const int32 To = Link.Destination;
            // Reconstruct markers at all previously reached junctions on map return.
            if (!Graph.Nodes.IsValidIndex(To) || Link.Path.Points.Num() < 2
                || (!Visited.Contains(To) && To != CurrentNode)) continue;
            const FIntPoint LinkKey(From, To);
            if (MarkedBlockedRoadLinks.Contains(LinkKey)) continue;
            const bool bPreviouslyMarked = Run->GetMarkedBlockedRoadLinks().Contains(LinkKey);
            if (!bPreviouslyMarked && Visited.Contains(From)) continue;
            const int32 Tile = Graph.Nodes[To].AnchorTileID;
            if (Tile == INDEX_NONE || TileDegree.FindRef(Tile) < 3) continue;

            // A road already usable from this junction needs no warning sign.
            bool bReverseAllowed = false;
            for (const FBoardRoadLink& Reverse : Graph.Links[To])
            {
                if (Reverse.Destination == From) { bReverseAllowed = true; break; }
            }
            if (bReverseAllowed) continue;

            const double Length = Link.Path.Length();
            if (Length < 80.0) continue;
            const FVector Junction = Link.Path.At(Length);
            const FVector RoadPoint = Link.Path.At(FMath::Max(0.0, Length - 115.0));
            FVector Approach = Junction - RoadPoint;
            Approach.Z = 0.f;
            if (!Approach.Normalize()) continue;
            const FVector Side(-Approach.Y, Approach.X, 0.f);
            const FVector Location = RoadPoint + Side * 42.f;
            // The Kenney signboard's front is its local -Y face, not +X.
            // Rotate that face toward the junction the player approaches from.
            const FRotator Facing = (Junction - Location).Rotation() + FRotator(0.f, 270.f, 0.f);

            AActor* Sign = World->SpawnActor<AActor>(AActor::StaticClass(), Location, Facing);
            if (!Sign) continue;
            UStaticMeshComponent* Post = NewObject<UStaticMeshComponent>(Sign, TEXT("ClosureSignPost"));
            Sign->SetRootComponent(Post);
            Post->SetStaticMesh(SignMesh);
            Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Post->SetMobility(EComponentMobility::Movable);
            const FBoxSphereBounds MeshBounds = SignMesh->GetBounds();
            const float Height = MeshBounds.BoxExtent.Z * 2.f;
            const float Scale = Height > 1.f ? 185.f / Height : 1.f;
            Post->RegisterComponent();
            // A bare AActor has no root at SpawnActor time. Set the root's world
            // transform after registration, or signs can collapse near world origin.
            Post->SetWorldTransform(FTransform(Facing, Location, FVector(Scale)));

            UTextRenderComponent* Cross = NewObject<UTextRenderComponent>(Sign, TEXT("ClosureRedX"));
            Cross->SetupAttachment(Post);
            Cross->SetText(FText::FromString(TEXT("X")));
            Cross->SetTextRenderColor(FColor(220, 20, 15));
            Cross->SetHorizontalAlignment(EHTA_Center);
            Cross->SetVerticalAlignment(EVRTA_TextCenter);
            Cross->SetWorldSize(48.f);
            // Centre the X on the wooden board's forward face, with a tiny
            // surface offset to prevent z-fighting (instead of floating above it).
            Cross->SetRelativeLocation(MeshBounds.Origin
                + FVector(0.f, MeshBounds.BoxExtent.Y + 2.f / Scale,
                    MeshBounds.BoxExtent.Z * 0.50f));
            Cross->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
            Cross->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Cross->RegisterComponent();
            Cross->SetWorldScale3D(FVector::OneVector);
            BlockedRoadSigns.Add(Sign);
            MarkedBlockedRoadLinks.Add(LinkKey);
            Run->MarkBlockedRoadLink(LinkKey);
            ++SignCount;
        }
    }
    UE_LOG(LogBoardNavigation, Display, TEXT("Seed %d: placed %d diegetic blocked-road signs."), Snapshot.Seed, SignCount);
}

void ABoardNavigationController::StartAtCurrentNode()
{
    APawn* BoardPawn = GetPawn();
    if (!BoardPawn || !Graph.Nodes.IsValidIndex(Graph.Start))
    {
        return;
    }

    const bool bStarting = CurrentNode == INDEX_NONE;
    bool bRestoredReturn = false;
    if (bStarting)
    {
        CurrentNode = Graph.Start;
        UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
        UBoardBiomeTravel* Travel = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
        if (const FBoardReturnState* Return = Travel->GetBoardReturn())
        {
            if (!Run->IsInitialized() || BoardSeed != Return->Seed || Run->GetState().Seed != BoardSeed
                || Run->GetState().NodeID != Return->NodeID || !Graph.Nodes.IsValidIndex(Return->NodeID))
            {
                UE_LOG(LogBoardNavigation, Error, TEXT("Board return does not match the active run; refusing to reset progress."));
                CurrentNode = INDEX_NONE;
                return;
            }
            CurrentNode = Return->NodeID;
            BoardPawn->SetActorRotation(Return->PawnRotation);
            bRestoredReturn = true;
        }
        else if (!Run->IsInitialized() || Run->GetState().Seed != BoardSeed)
        {
            CurrentNode = INDEX_NONE;
            return;
        }
    }
    PawnHeight = GetDefault<UBoardNavigationSettings>()->RoadHeight;
    if (const UCapsuleComponent* Capsule = BoardPawn->FindComponentByClass<UCapsuleComponent>())
    {
        PawnHeight += Capsule->GetScaledCapsuleHalfHeight();
    }
    const FBoardNavigationNode Node = Graph.Nodes[CurrentNode];
    BoardPawn->SetActorLocation(Node.WorldPosition + FVector(0, 0, PawnHeight), false, nullptr, ETeleportType::TeleportPhysics);
    if (bStarting)
    {
        TGuardValue<bool> Notifying(bNotifying, true);
        ApplyRunConditions();
        if (bRestoredReturn) GetGameInstance()->GetSubsystem<UBoardBiomeTravel>()->CompleteBoardReturn();
        OnNavigationReady.Broadcast(Node, BoardSeed);
    }
    if(bStarting && !bRefreshing) PresentRecoveryDecision();
    else if(bStarting && CurrentNode!=Graph.Start)
    {
        bRecoveryDecisionPending=true;
        GetWorldTimerManager().SetTimerForNextTick(this,&ABoardNavigationController::PresentRecoveryDecision);
    }
}

FBoardRunState ABoardNavigationController::GetRunState() const
{
    return GetRunStateView();
}

const FBoardRunState& ABoardNavigationController::GetRunStateView() const
{
    return GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->GetState();
}

FBoardResources ABoardNavigationController::GetBoardResources() const { return GetRunStateView().Resources; }

FBoardTravelTurn ABoardNavigationController::GetTravelTurn() const
{
    return GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->GetConditions();
}

int32 ABoardNavigationController::GetDestinationCost(int32 NodeID) const
{
    return GetDestinationMoveQuote(NodeID).TimeCost;
}

FBoardMoveQuote ABoardNavigationController::GetDestinationMoveQuote(int32 NodeID) const
{
    return Graph.Nodes.IsValidIndex(NodeID)
        ? GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->GetMoveQuote(Graph.Nodes[NodeID].Terrain) : FBoardMoveQuote{};
}

void ABoardNavigationController::ApplyRunConditions()
{
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->ApplyConditions(*GetWorld(), true);
}

void ABoardNavigationController::AdjustBoardResources(int32 BaniDelta, int32 FoodDelta)
{
    if (!IsNavigationReady() || bRunRestartPending || bBiomeTravelPending || IsTravelling()) return;
    if (GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->AdjustResources(BaniDelta, FoodDelta))
    {
        TGuardValue<bool> Notifying(bNotifying, true);
        OnBoardResourcesChanged.Broadcast(GetBoardResources());
    }
}

TArray<FBoardNavigationNode> ABoardNavigationController::GetAvailableDestinations() const
{
    TArray<FBoardNavigationNode> Destinations;
    if (GetRunStateView().Status == EBoardRunStatus::InProgress && GetRunStateView().PendingRumorNodeID==INDEX_NONE
        && !bBiomeTravelPending && !bRunRestartPending && !bRecoveryDecisionPending && !IsRumorOpen() && !DecisionWidget && (!TutorialWidget || TutorialWidget->GetFocusPage()==6) && GetRunStateView().RecoveryOffer.Status!=EBoardRecoveryOfferStatus::Pending && GetPawn()
        && !IsTravelling() && Graph.Links.IsValidIndex(CurrentNode))
    {
        const int32 Guided=GetGuidedTutorialDestination();
        for (const FBoardRoadLink& Link : Graph.Links[CurrentNode])
        {
            if(Guided==INDEX_NONE || Link.Destination==Guided)
                Destinations.Add(Graph.Nodes[Link.Destination]);
        }
    }
    return Destinations;
}

TArray<int32> ABoardNavigationController::GetOutgoingNodeIDs(int32 NodeID) const
{
    TArray<int32> Destinations;
    if (Graph.Links.IsValidIndex(NodeID))
    {
        for (const FBoardRoadLink& Link : Graph.Links[NodeID])
        {
            Destinations.Add(Link.Destination);
        }
    }
    return Destinations;
}

// Follow a real directed road through a villager, an inn, and a graveyard.
// Search states include the learning milestone, so a branch is never suggested
// solely because it appears geometrically close to the traveller.
int32 ABoardNavigationController::GetGuidedTutorialDestination() const
{
    const UBoardRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardRunSubsystem>() : nullptr;
    if (!Run || !Run->IsTutorialActive() || Run->HasTutorialStep(128) || !Run->HasTutorialStep(1)
        || !Graph.Links.IsValidIndex(CurrentNode)) return INDEX_NONE;

    const int32 StartingStage = !Run->HasTutorialStep(16) ? 0
        : (!Run->HasTutorialStep(32) || !Run->HasTutorialStep(64)) ? 1 : 2;
    struct FGuideState { int32 Node; int32 Stage; int32 First; int32 Distance; };
    TArray<FGuideState> Queue;
    TSet<int64> Visited;
    Queue.Add({CurrentNode,StartingStage,INDEX_NONE,0});
    Visited.Add(static_cast<int64>(CurrentNode)*4+StartingStage);
    int32 BestFirst=INDEX_NONE, BestStage=-1, BestDistance=MAX_int32;
    for (int32 Index=0; Index<Queue.Num(); ++Index)
    {
        const FGuideState State=Queue[Index];
        if (State.Distance>0 && (State.Stage>BestStage || (State.Stage==BestStage && State.Distance<BestDistance)))
        {
            BestStage=State.Stage;
            BestFirst=State.First;
            BestDistance=State.Distance;
        }
        if(State.Stage==3) return State.First;
        if (!Graph.Links.IsValidIndex(State.Node)) continue;
        for (const FBoardRoadLink& Link : Graph.Links[State.Node])
        {
            if (!Graph.Nodes.IsValidIndex(Link.Destination)) continue;
            const FBoardNavigationNode& Node=Graph.Nodes[Link.Destination];
            int32 Stage=State.Stage;
            if(Stage==0 && Node.NodeType==EBoardNodeType::Rumor && !Node.bLocalInn) Stage=1;
            else if(Stage==1 && Node.NodeType==EBoardNodeType::Rumor && Node.bLocalInn) Stage=2;
            else if(Stage==2 && Node.NodeType==EBoardNodeType::Graveyard) Stage=3;
            const int64 Key=static_cast<int64>(Link.Destination)*4+Stage;
            if(Visited.Contains(Key)) continue;
            Visited.Add(Key);
            Queue.Add({Link.Destination,Stage,State.Distance==0 ? Link.Destination : State.First,State.Distance+1});
        }
    }
    // A seed lacking the full ordered route still follows the greatest achievable
    // tutorial progress; do not invent adjacency or alter the authored board.
    return BestFirst;
}

bool ABoardNavigationController::SelectDestination(int32 NodeID)
{
    if (bTimeTransitionPaused || GetRunStateView().Status != EBoardRunStatus::InProgress || bNotifying || bBiomeTravelPending || bRunRestartPending || bRecoveryDecisionPending || IsRumorOpen() || DecisionWidget || GetRunStateView().RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        || GetRunStateView().PendingRumorNodeID!=INDEX_NONE || !GetPawn() || IsTravelling() || !Graph.Links.IsValidIndex(CurrentNode))
    {
        return false;
    }
    if (!Graph.Nodes.IsValidIndex(NodeID)) return false;
    const int32 GuidedDestination=GetGuidedTutorialDestination();
    if(GuidedDestination!=INDEX_NONE && NodeID!=GuidedDestination) return false;
    if (TutorialWidget)
    {
        if (TutorialWidget->GetFocusPage()!=6) return false;
        TutorialWidget->RemoveFromParent(); TutorialWidget=nullptr;
        GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->MarkTutorialStep(1);
    }
    const FBoardRoadLink* Link = Graph.Links[CurrentNode].FindByPredicate(
        [NodeID](const FBoardRoadLink& Candidate) { return Candidate.Destination == NodeID; });
    if (!Link)
    {
        return false;
    }
    if (ShowNodeTutorial(Graph.Nodes[NodeID])) return false;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    const auto Before=Run->GetState();
    const auto Quote=Run->CommitMove(Graph.Nodes[NodeID]);
    if(Quote.TimeCost-Quote.FolkloreTimeCost>Quote.BaseTimeCost)
        SetFeedback(TEXT("[!] Insufficient Food - this journey will take longer. Travel is still possible."));
    CommittedMoveCost=Quote.TimeCost;
    CommittedFoodCost=Quote.FoodCost;
    if (CommittedMoveCost <= 0) return false;
    // Footsteps start after the turn-resolution zoom, when the pawn begins moving.
    // UI sounds follow their matching resolution rows, never the initial click.
    DistanceTravelled = 0.0;
    ActiveLink = Link;
    PresentedArrival=*Run->GetCommittedArrival();
    ResolutionFoodDelta=PresentedArrival.Resources.Food-Before.Resources.Food;
    ResolutionBaniDelta=PresentedArrival.Resources.Bani-Before.Resources.Bani;
    bPlayRoosterOnArrival=FBoardRunRules::GetTurn(PresentedArrival).TravelDay>FBoardRunRules::GetTurn(Before).TravelDay
        && FBoardRunRules::GetTurn(PresentedArrival).Phase==EBoardTimePhase::Morning;
    bPlayedTimeSfx=bPlayedFoodSfx=bPlayedBaniSfx=bPlayedRoosterSfx=false;
    ResolutionProgress=0.f; bFastResolution=false; bFastTravel=false;
    ResolutionWidget=CreateWidget<UBoardTurnResolutionWidget>(this);
    if (ResolutionWidget)
    {
        ResolutionWidget->InitializeResult(Before,PresentedArrival,CommittedFoodCost);
        ResolutionWidget->AddToViewport(9000);
        GetWorld()->GetSubsystem<UBoardVisualTransition>()->BeginCoordinatedTurn(FBoardRunRules::GetTurn(PresentedArrival));
    }
    else StartTravelAnimation(); // A missing viewport must never strand a committed journey.
    const FBoardNavigationNode Node = Graph.Nodes[NodeID];
    TGuardValue<bool> Notifying(bNotifying, true);
    OnNodeSelected.Broadcast(Node);
    return true;
}

void ABoardNavigationController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
    // Rate-limited field diagnostics for notebook frame hitches.
    if (DeltaSeconds >= .10f)
    {
        static double LastHitchReport = -100.0;
        const double Now = FPlatformTime::Seconds();
        if (Now - LastHitchReport >= 5.0)
        {
            LastHitchReport = Now;
            UE_LOG(LogBoardNavigation, Warning, TEXT("Board hitch: %.1f ms, travelling=%d, transition=%d."),
                DeltaSeconds * 1000.f, IsTravelling() ? 1 : 0, bBiomeTravelPending ? 1 : 0);
        }
    }
#endif
    TickBoardCamera(DeltaSeconds);
    BeginTutorialIfNeeded();
    if (bRefreshPending)
    {
        RefreshBoard();
    }
    if(IsNavigationReady() && !IsTravelling() && GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->HasTutorialStep(128))
        FinishTutorialIfReady();
    if(IsNavigationReady() && !IsTravelling() && (GetRunStateView().PendingRumorNodeID!=INDEX_NONE || GetRunStateView().VillagerShopNodeID!=INDEX_NONE)
        && (!RumorWidget || !RumorWidget->IsInViewport()))
    { RumorWidget=nullptr; ShowRumor(Graph.Nodes[CurrentNode]); }
    if(IsNavigationReady() && GetRunStateView().RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        && !IsTravelling() && !IsRumorOpen() && (!DecisionWidget || !DecisionWidget->IsInViewport()))
    { RemoveDecision(); ShowDecision(false); } // Re-present, never reroll, a recorded offer.
    if(IsNavigationReady() && GetRunStateView().Status!=EBoardRunStatus::InProgress && !bReportPresented && !bRunRestartPending && !bBiomeTravelPending)
    {
        if (!bOutcomeReactionStarted)
        {
            bOutcomeReactionStarted = true;
            UBoardSfxBank::Play(this, GetRunStateView().Status == EBoardRunStatus::Succeeded ? TEXT("Victory") : TEXT("Defeat"));
            if (APawn* BoardPawn = GetPawn())
            {
                if (UTravellerLocomotionComponent* Locomotion = BoardPawn->FindComponentByClass<UTravellerLocomotionComponent>())
                {
                    const FVector CameraLocation = PlayerCameraManager
                        ? PlayerCameraManager->GetCameraLocation()
                        : BoardPawn->GetActorLocation() + BoardPawn->GetActorForwardVector() * 500.0f;
                    Locomotion->PlayOutcome(GetRunStateView().Status == EBoardRunStatus::Succeeded, CameraLocation);
                }
            }
        }
        ShowDecision(true);
        bReportPresented=DecisionWidget!=nullptr;
    }
    TickTurnResolution(DeltaSeconds);
    UpdateAmbience();
    const bool bCanHoverRoute=IsNavigationReady() && !IsTravelling() && !IsTurnResolving() && !bTimeTransitionPaused
        && !bBiomeTravelPending && !bRunRestartPending && !bNotifying && !IsRumorOpen() && !DecisionWidget
        && GetRunStateView().Status==EBoardRunStatus::InProgress;
    const int32 HoveredNow=bCanHoverRoute ? GetHoveredNode() : INDEX_NONE;
    if (HoveredNow!=HoveredSfxNode)
    {
        HoveredSfxNode=HoveredNow;
        if (HoveredNow!=INDEX_NONE) UBoardSfxBank::Play(this,TEXT("UIHover"));
    }
    if (IsTravelling() && !bTimeTransitionPaused && !IsTurnResolving())
    {
        TickTravel(DeltaSeconds);
    }
    if (bDebug)
    {
        DrawConnections();
    }
}

void ABoardNavigationController::StopAmbience()
{
    if (UAudioComponent* Audio=AmbiencePrimary.Get()) Audio->Stop();
    if (UAudioComponent* Audio=AmbienceSecondary.Get()) Audio->Stop();
    if (UAudioComponent* Audio=RainLoop.Get()) Audio->Stop();
    AmbiencePrimary.Reset(); AmbienceSecondary.Reset(); RainLoop.Reset();
    AmbienceDay=INDEX_NONE;
}

void ABoardNavigationController::UpdateAmbience()
{
    if (!IsNavigationReady() || bBiomeTravelPending || bRunRestartPending) return;
    const FBoardTravelTurn Turn=GetTravelTurn();
    const bool bNight=Turn.Phase==EBoardTimePhase::Evening;
    if (AmbienceDay!=Turn.TravelDay || bAmbienceNight!=bNight || !AmbiencePrimary.IsValid())
    {
        if (UAudioComponent* Audio=AmbiencePrimary.Get()) Audio->Stop();
        if (UAudioComponent* Audio=AmbienceSecondary.Get()) Audio->Stop();
        AmbienceDay=Turn.TravelDay;
        bAmbienceNight=bNight;
        AmbiencePrimary=UBoardSfxBank::StartLoop(this,bNight ? TEXT("AmbienceNight") : TEXT("AmbienceDay"),.10f);
        AmbienceSecondary=UBoardSfxBank::StartLoop(this,bNight ? TEXT("AmbienceNight2") : TEXT("AmbienceDay2"),.055f);
    }
    const bool bRaining=Turn.Weather==EBoardWeather::Rain;
    if (bRaining && (!RainLoop.IsValid() || !RainLoop->IsPlaying()))
    {
        if (UAudioComponent* Stopped=RainLoop.Get()) Stopped->Stop();
        RainLoop=UBoardSfxBank::StartLoop(this,TEXT("Rain"),.23f);
    }
    else if (!bRaining && RainLoop.IsValid())
    {
        if (UAudioComponent* Audio=RainLoop.Get()) Audio->Stop();
        RainLoop.Reset();
    }
}

void ABoardNavigationController::TickTravel(float DeltaSeconds)
{
    APawn* BoardPawn = GetPawn();
    if (!BoardPawn)
    {
        ActiveLink = nullptr;
        return;
    }
    const UBoardNavigationSettings& Settings = *GetDefault<UBoardNavigationSettings>();
    const FBoardRoadPath& Path = ActiveLink->Path;
    const double Length = Path.Length();
    DistanceTravelled = FMath::Min(Length, DistanceTravelled + DeltaSeconds * FMath::Max(1.0f, Settings.TravelSpeed * (bFastTravel ? 1.4f : 0.55f)));
    const FVector Position = Path.At(DistanceTravelled);
    const FVector Tangent = Path.At(DistanceTravelled + 20.0) - Path.At(DistanceTravelled - 20.0);
    const FRotator Desired(0.0, Tangent.Rotation().Yaw, 0.0);
    BoardPawn->SetActorLocationAndRotation(FVector(Position.X, Position.Y, BridgeAdjustedPawnZ(Position, DeltaSeconds)),
        FMath::RInterpTo(BoardPawn->GetActorRotation(), Desired, DeltaSeconds, Settings.RotationInterpSpeed));

    if (DistanceTravelled >= Length)
    {
        CurrentNode = ActiveLink->Destination;
        ActiveLink = nullptr;
        bFastTravel=false;
        StopTravelAnimation();
        const FBoardNavigationNode Arrived = Graph.Nodes[CurrentNode];
        UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
        const FBoardResources Before = Run->GetState().Resources;
        const bool bRevisit=Run->GetState().ArrivedNodeIDs.Contains(Arrived.NodeID);
        Run->Arrive(Arrived, CommittedMoveCost, CommittedFoodCost);
        // Select one arrival variation within the highest-priority gameplay role.
        // A villager on farm terrain must play the villager cue, never both.
        TArray<FName> ArrivalChoices;
        if(Arrived.NodeType==EBoardNodeType::Graveyard) ArrivalChoices={TEXT("ArrivalGraveyard")};
        else if(Arrived.NodeType==EBoardNodeType::Rumor) ArrivalChoices={TEXT("ArrivalVillager")};
        else switch(Arrived.Terrain)
        {
            case EBoardTerrain::Rest: ArrivalChoices={TEXT("ArrivalRest")};break;
            case EBoardTerrain::Forest: ArrivalChoices={TEXT("ArrivalForest"),TEXT("ArrivalForest2")};break;
            case EBoardTerrain::Marshland: ArrivalChoices={TEXT("ArrivalMarshland"),TEXT("ArrivalMarshland2")};break;
            case EBoardTerrain::Hills:
            case EBoardTerrain::MountainPath: ArrivalChoices={TEXT("ArrivalHills"),TEXT("ArrivalHills2")};break;
            case EBoardTerrain::FarmFields: ArrivalChoices={TEXT("ArrivalFarm"),TEXT("ArrivalFarm2"),TEXT("ArrivalFarm3")};break;
            default: ArrivalChoices={TEXT("NodeArrival")};break;
        }
        const FName ArrivalCue=ArrivalChoices[FMath::RandHelper(ArrivalChoices.Num())];
        // Exactly one sound represents node arrival. Gameplay role wins over terrain above.
        // Stop an earlier arrival tail before starting the next one; resource cues already
        // play during turn resolution and must not stack on this arrival.
        if (UAudioComponent* Previous=ArrivalSfx.Get()) Previous->Stop();
        ArrivalSfx=UBoardSfxBank::PlayTracked(this,ArrivalCue);
        const bool bRetreated=Run->GetState().NodeID!=Arrived.NodeID;
        if (bRetreated)
        {
            // A zero-cost relocation, never another arrival/quote/encounter callback.
            CurrentNode=Run->GetState().NodeID;
            BoardPawn->SetActorLocation(Graph.Nodes[CurrentNode].WorldPosition+FVector(0,0,PawnHeight),false,nullptr,ETeleportType::TeleportPhysics);
        }
        RefreshBlockedRoadSigns();
        SetFeedback(FBoardRunPresentation::ArrivalFeedback(Run->GetState()));
        ApplyRunConditions();
        const FBoardTravelTurn Turn = GetTravelTurn();
        const bool bExpired = Run->GetState().Status == EBoardRunStatus::Expired;
        TGuardValue<bool> Notifying(bNotifying, true);
        if (Before.Food != Run->GetState().Resources.Food || Before.Bani != Run->GetState().Resources.Bani)
            OnBoardResourcesChanged.Broadcast(Run->GetState().Resources);
        OnPawnArrived.Broadcast(Arrived);
        OnTurnConsumed.Broadcast(Arrived, Turn);
        if (Run->GetState().Status == EBoardRunStatus::Succeeded)
        {
            OnFinishReached.Broadcast(Arrived);
        }
        else if (bExpired)
        {
            OnRunTimeExpired.Broadcast(Arrived, Turn);
        }
        else if (!bRefreshPending && IsValid(BoardPawn) && GetPawn() == BoardPawn)
        {
            if (bRetreated || bRevisit) PresentRecoveryDecision();
            else if (Arrived.NodeType == EBoardNodeType::Graveyard)
            {
                UBoardBiomeTravel* Travel = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
                bBiomeTravelPending = Travel->EnterGraveyard(*GetWorld(),
                    {BoardSeed, CurrentNode, BoardPawn->GetActorRotation()});
            }
            else if (Arrived.NodeType == EBoardNodeType::Rumor)
            {
                ShowRumor(Arrived);
            }
            else PresentRecoveryDecision();
        }
    }
}

void ABoardNavigationController::SetTimeTransitionPaused(bool bPaused)
{
    if (bTimeTransitionPaused == bPaused) return;
    bTimeTransitionPaused = bPaused;
    if (bPaused) StopTravelAnimation();
    else if (IsTravelling()) StartTravelAnimation();
}

void ABoardNavigationController::StartTravelAnimation()
{
    if (!TravelFootsteps.IsValid() && IsTravelling() && !bTimeTransitionPaused)
        TravelFootsteps = UBoardSfxBank::StartFootsteps(this);
    UAnimInstance* Anim = GetPawnAnimInstance(GetPawn());
    if (!Anim || !WalkAnimation)
    {
        return;
    }

    // Use the existing locomotion slot while the board controller drives the pawn along the road.
    if (UAnimMontage* Montage = Anim->PlaySlotAnimationAsDynamicMontage(
        WalkAnimation, TEXT("DefaultSlot"), WalkBlendTime, WalkBlendTime))
    {
        const FName Section = Montage->GetSectionName(0);
        Anim->Montage_SetNextSection(Section, Section, Montage);
        TravelMontage = Montage;
    }
}

void ABoardNavigationController::StopTravelAnimation()
{
    if (UAudioComponent* Footsteps = TravelFootsteps.Get())
        Footsteps->Stop();
    TravelFootsteps.Reset();
    if (UAnimMontage* Montage = TravelMontage.Get())
    {
        if (UAnimInstance* Anim = GetPawnAnimInstance(GetPawn()))
        {
            Anim->Montage_Stop(WalkBlendTime, Montage);
        }
    }
    TravelMontage.Reset();
}

void ABoardNavigationController::NewRun()
{
    if (IsNavigationReady() && !bRunRestartPending && !IsTravelling() && !bNotifying && !bBiomeTravelPending && !IsRumorOpen()
        && GetRunStateView().Status != EBoardRunStatus::InProgress) RestartBoardRun();
}

void ABoardNavigationController::ReplayCurrentRun()
{
    if (IsNavigationReady() && GetRunStateView().Status != EBoardRunStatus::InProgress) ReplayRun(BoardSeed);
}

void ABoardNavigationController::ReplayRun(int32 Seed)
{
    if (IsTravelling() || bNotifying || bBiomeTravelPending || bRunRestartPending || IsRumorOpen() || DecisionWidget) return;
    bRunRestartPending = true;
    const FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
    UGameplayStatics::OpenLevel(this, FName(*Map), true, FString::Printf(TEXT("RunSeed=%d"), Seed));
}

void ABoardNavigationController::RestartBoardRun()
{
    bRunRestartPending = true;
    const FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
    const FString Options = FString::Printf(TEXT("%s=%d"), PreviousBoardSeedOption, BoardSeed);
    UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

bool ABoardNavigationController::IsBackpackExerciseDone() const
{ return InventoryWidget && InventoryWidget->HasFinishedBackpackTutorialActions(); }

void ABoardNavigationController::ResetBackpackExercise()
{ if(InventoryWidget) InventoryWidget->ResetBackpackTutorialActions(); }

bool ABoardNavigationController::IsJournalExerciseDone() const
{ return InventoryWidget && InventoryWidget->HasOpenedJournalForTutorial(); }

bool ABoardNavigationController::IsTutorialInnInfoRequired() const
{
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    return Run && Run->IsTutorialActive() && !Run->HasTutorialStep(32)
        && Graph.Nodes.IsValidIndex(CurrentNode) && Graph.Nodes[CurrentNode].bLocalInn;
}

bool ABoardNavigationController::IsTutorialInnItemRequired() const
{
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    return Run && Run->IsTutorialActive() && !Run->HasTutorialStep(64)
        && Graph.Nodes.IsValidIndex(CurrentNode) && Graph.Nodes[CurrentNode].bLocalInn;
}

void ABoardNavigationController::ShowJournalLesson()
{
    UBoardRunSubsystem* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (!Run || !Run->IsTutorialActive() || Run->HasTutorialStep(16) || TutorialWidget) return;
    if (InventoryWidget) InventoryWidget->ResetJournalTutorialAction();
    TutorialWidget=CreateWidget<UBoardTutorialWidget>(this);
    if (!TutorialWidget) return;
    TutorialWidget->AddToViewport(10000);
    TutorialWidget->Present(GetDefault<UBoardTextSettings>()->JournalTitle,
        GetDefault<UBoardTextSettings>()->JournalBody,
        [WeakThis=TWeakObjectPtr<ABoardNavigationController>(this)]()
        {
            if (!WeakThis.IsValid() || !WeakThis->IsJournalExerciseDone()) return;
            auto* Self=WeakThis.Get();
            Self->TutorialWidget->RemoveFromParent();
            Self->TutorialWidget=nullptr;
            Self->GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->MarkTutorialStep(16);
            Self->FinishTutorialIfReady();
        },5);
}

void ABoardNavigationController::BeginTutorialIfNeeded()
{
    if (!IsNavigationReady() || TutorialWidget || IsTravelling() || bBiomeTravelPending || bRunRestartPending) return;
    UBoardRunSubsystem* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (Run && Run->IsTutorialActive() && !Run->HasTutorialStep(1))
        ShowTutorialIntro(0);
}

void ABoardNavigationController::ShowTutorialIntro(int32 Page)
{
    const UBoardTextSettings* Copy=GetDefault<UBoardTextSettings>();
    const FString Titles[] = {Copy->CameraTitle,Copy->DeadlineTitle,Copy->WeatherTitle,
        Copy->ResourcesTitle,Copy->BackpackTitle,Copy->JournalTitle,Copy->RoadTitle};
    const FString Texts[] = {Copy->CameraBody,Copy->DeadlineBody,Copy->WeatherBody,
        Copy->ResourcesBody,Copy->BackpackBody,Copy->JournalBody,Copy->RoadBody};
    if(Page<0 || Page>=UE_ARRAY_COUNT(Titles)) return;
    if(!TutorialWidget)
    {
        TutorialWidget=CreateWidget<UBoardTutorialWidget>(this);
        if(!TutorialWidget) return;
        TutorialWidget->AddToViewport(10000);
    }
    TutorialWidget->Present(Titles[Page], Texts[Page], [WeakThis=TWeakObjectPtr<ABoardNavigationController>(this),Page]()
    {
        if (!WeakThis.IsValid()) return;
        auto* Self=WeakThis.Get();
        // Guided order: camera -> backpack -> deadline -> weather -> resources -> road.
        const int32 NextPage = Page==0 ? 4 : Page==4 ? 1 : Page==1 ? 2 : Page==2 ? 3 : Page==3 ? 6 : INDEX_NONE;
        if (NextPage!=INDEX_NONE) Self->ShowTutorialIntro(NextPage);
        else
        {
            Self->TutorialWidget->RemoveFromParent();
            Self->TutorialWidget=nullptr;
            Self->GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->MarkTutorialStep(1);
        }
    },Page==0 ? 7 : Page);
}

bool ABoardNavigationController::ShowNodeTutorial(const FBoardNavigationNode& Node)
{
    UBoardRunSubsystem* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (!Run || !Run->IsTutorialActive() || !Run->HasTutorialStep(1)) return false;
    const int32 Bit=Node.NodeType==EBoardNodeType::Rumor ? 4
        : Node.NodeType==EBoardNodeType::Graveyard ? 8 : 2;
    if (Run->HasTutorialStep(Bit)) return false;
    const auto* Copy=GetDefault<UBoardTextSettings>();
    const FString Title=Bit==4 ? Copy->VillagerTitle : Bit==8 ? Copy->EncounterTitle : Copy->TravelTitle;
    const FString Body=Bit==4 ? Copy->VillagerBody : Bit==8 ? Copy->EncounterBody : Copy->TravelBody;
    TutorialWidget=CreateWidget<UBoardTutorialWidget>(this);
    if(!TutorialWidget) return false;
    TutorialWidget->AddToViewport(10000);
    const int32 Destination=Node.NodeID;
    TutorialWidget->Present(Title,Body,[WeakThis=TWeakObjectPtr<ABoardNavigationController>(this),Bit,Destination]()
    {
        if (!WeakThis.IsValid()) return;
        auto* Self=WeakThis.Get();
        Self->TutorialWidget->RemoveFromParent();
        Self->TutorialWidget=nullptr;
        Self->GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->MarkTutorialStep(Bit);
        Self->FinishTutorialIfReady();
        Self->SelectDestination(Destination);
    });
    return true;
}

void ABoardNavigationController::FinishTutorialIfReady()
{
    UBoardRunSubsystem* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (!Run || !Run->IsTutorialActive()) return;
    if(!Run->HasTutorialStep(1) || !Run->HasTutorialStep(2)
        || !Run->HasTutorialStep(4) || !Run->HasTutorialStep(8)
        || !Run->HasTutorialStep(16) || !Run->HasTutorialStep(32)
        || !Run->HasTutorialStep(64) || !Run->HasTutorialStep(128)) return;
    // A tutorial-completed preference is not a game save. USaveGame is abstract
    // and cannot be instantiated in packaged builds; persist the flag in user settings.
    if (GConfig)
    {
        bool bCompleted = false;
        GConfig->GetBool(TEXT("ARRH.Tutorial"), TEXT("Completed"), bCompleted, GGameUserSettingsIni);
        if (!bCompleted)
        {
            GConfig->SetBool(TEXT("ARRH.Tutorial"), TEXT("Completed"), true, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }
    }
}

void ABoardNavigationController::SetBoardInputMode()
{
    if (IsLocalController())
    {
        FInputModeGameAndUI InputMode;
        InputMode.SetHideCursorDuringCapture(false);
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
        {
            InputMode.SetWidgetToFocus(Viewport->GetGameViewportWidget());
        }
        SetInputMode(InputMode);
    }
}

void ABoardNavigationController::ShowRumor(const FBoardNavigationNode& Node)
{
    if (!GetLocalPlayer() || IsRumorOpen())
    {
        return;
    }

    TSubclassOf<UBoardRumorWidget> WidgetClass = GetDefault<UBoardNavigationSettings>()->RumorWidgetClass;
    if (!WidgetClass)
    {
        WidgetClass = UBoardRumorWidget::StaticClass();
    }
    UBoardRumorWidget* Widget = CreateWidget<UBoardRumorWidget>(this, WidgetClass);
    if (!Widget)
    {
        return;
    }

    if(Node.bLocalInn)
    {
        auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
        // Tutorial allowance guarantees the mandatory advice and one equipment purchase.
        // It is not granted on ordinary runs or repeat inn visits after the lesson.
        if (Run->IsTutorialActive() && (IsTutorialInnInfoRequired() || IsTutorialInnItemRequired())
            && Run->GetState().Resources.Bani<7)
            Run->AdjustResources(7-Run->GetState().Resources.Bani,0);
        Run->SetInnMusic(true);
        if(UAudioComponent* Previous=InnAmbience.Get()) Previous->Stop();
        InnAmbience=UBoardSfxBank::StartLoop(this,TEXT("InnAmbience"),.65f);
        if(UAudioComponent* Audio=InnAmbience.Get()) Audio->FadeIn(.8f,.65f);
        else UE_LOG(LogBoardNavigation,Warning,TEXT("Local Inn ambience failed to start; check SFX_ArrivalLocalInn asset."));
    }
    Widget->SetRumorNode(Node);
    Widget->SetRumorResult(GetRunStateView().LastRumorResult);
    Widget->SetIsFocusable(true);
    RumorWidget = Widget;
    if (!Widget->AddToPlayerScreen(10))
    {
        DismissRumor();
        return;
    }
    if (RumorWidget == Widget)
    {
        FInputModeUIOnly InputMode;
        InputMode.SetWidgetToFocus(Widget->TakeWidget());
        SetInputMode(InputMode);
    }
}

bool ABoardNavigationController::CanPayRumor() const
{ return GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->CanPayRumor(); }

bool ABoardNavigationController::ResolveRumor(bool bPay)
{
    if(!IsRumorOpen() || bNotifying || IsTravelling() || (!bPay && IsTutorialInnInfoRequired())) return false;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    const bool bTutorialInnInfo=bPay && IsTutorialInnInfoRequired();
    if(!Run->ResolveRumor(bPay)) return false;
    if(bTutorialInnInfo) Run->MarkTutorialStep(32);
    RumorWidget->SetRumorResult(Run->GetState().LastRumorResult);
    SetFeedback(bPay ? FString::Printf(TEXT("Shared %d Food with a villager and learned their advice. No extra conversation time."),Run->GetState().LastRumorResult.FoodSpent)
        : TEXT("Left the villager interaction. Conversation cost 2 hours. No advice learned."));
    ApplyRunConditions();
    TGuardValue<bool> Notifying(bNotifying,true);
    OnBoardResourcesChanged.Broadcast(Run->GetState().Resources);
    if(!bPay) OnTurnConsumed.Broadcast(Graph.Nodes[CurrentNode],GetTravelTurn());
    if(Run->GetState().Status==EBoardRunStatus::Expired)
    {
        DismissRumor();
        OnRunTimeExpired.Broadcast(Graph.Nodes[CurrentNode],GetTravelTurn());
    }
    return true;
}

bool ABoardNavigationController::PurchaseVillagerItem(EBoardItem Item,EBoardItem ItemToReplace)
{
    if(!IsRumorOpen() || bNotifying || IsTravelling() || bTimeTransitionPaused || bBiomeTravelPending) return false;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if(!Run->PurchaseItem(Item,ItemToReplace)) return false;
    if(IsTutorialInnItemRequired()) Run->MarkTutorialStep(64);
    TGuardValue<bool> Notifying(bNotifying,true);
    OnBoardResourcesChanged.Broadcast(Run->GetState().Resources);
    return true;
}
void ABoardNavigationController::DebugUnlockInventory()
{
#if !UE_BUILD_SHIPPING
    if(!IsNavigationReady() || IsTravelling() || IsRumorOpen() || DecisionWidget || bNotifying || bBiomeTravelPending || bTimeTransitionPaused) return;
    if(GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->DebugUnlockInventory())
        SetFeedback(TEXT("DEBUG INVENTORY ACTIVE: 7 owned items, 7 capacity; two equipment slots."));
#endif
}

void ABoardNavigationController::BoardGrantDay()
{
#if !UE_BUILD_SHIPPING
    if(IsTravelling() || bNotifying || bBiomeTravelPending) return;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    Run->TryGrantAdditionalDays(1,FString::Printf(TEXT("debug/day/%d"),Run->GetState().EventHistory.Num()));
#endif
}

void ABoardNavigationController::BoardGraveyard()
{
#if !UE_BUILD_SHIPPING
    UBoardRunSubsystem* Run=GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardRunSubsystem>() : nullptr;
    UBoardBiomeTravel* Travel=GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardBiomeTravel>() : nullptr;
    APawn* BoardPawn=GetPawn();
    if(!Run || !Travel || !Run->IsInitialized() || !IsValid(BoardPawn) || !IsNavigationReady()
        || IsTravelling() || bNotifying || bBiomeTravelPending)
    {
        UE_LOG(LogTemp,Warning,TEXT("BoardGraveyard: start a run and wait until the board is idle."));
        return;
    }
    // Use the current run/node identity so the existing transition and return contracts stay intact.
    bBiomeTravelPending=Travel->EnterGraveyard(*GetWorld(),
        {Run->GetState().Seed,Run->GetState().NodeID,BoardPawn->GetActorRotation()});
    UE_LOG(LogTemp,Display,TEXT("BoardGraveyard: %s"),bBiomeTravelPending ? TEXT("entering Graveyard") : TEXT("blocked by pending board decision or transition"));
#endif
}

void ABoardNavigationController::BoardGraveyardLayout(int32 Layout)
{
#if !UE_BUILD_SHIPPING
    if(Layout<0 || Layout>=8)
    {
        UE_LOG(LogTemp,Warning,TEXT("BoardGraveyardLayout: choose a layout from 0 to 7."));
        return;
    }
    UBoardRunSubsystem* Run=GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardRunSubsystem>() : nullptr;
    UBoardBiomeTravel* Travel=GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardBiomeTravel>() : nullptr;
    APawn* BoardPawn=GetPawn();
    if(!Run || !Travel || !Run->IsInitialized() || !IsValid(BoardPawn) || !IsNavigationReady()
        || IsTravelling() || bNotifying || bBiomeTravelPending || bTimeTransitionPaused)
    {
        UE_LOG(LogTemp,Warning,TEXT("BoardGraveyardLayout: start a run and wait until the board is idle."));
        return;
    }
    bBiomeTravelPending=Travel->DebugEnterGraveyardLayout(*GetWorld(),
        {Run->GetState().Seed,Run->GetState().NodeID,BoardPawn->GetActorRotation()},Layout);
    UE_LOG(LogTemp,Display,TEXT("BoardGraveyardLayout %d: %s"),Layout,
        bBiomeTravelPending ? TEXT("entering Graveyard") : TEXT("transition blocked"));
#endif
}

void ABoardNavigationController::DismissRumor()
{
    if(GetRunStateView().PendingRumorNodeID!=INDEX_NONE
        || (!bRefreshing && (IsTutorialInnInfoRequired() || IsTutorialInnItemRequired()))) return;
    if (UBoardRumorWidget* Widget = RumorWidget)
    {
        RumorWidget = nullptr;
        GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->CloseVillagerShop();
        GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->SetInnMusic(false);
        if(UAudioComponent* Audio=InnAmbience.Get()) Audio->FadeOut(1.5f,0.f);
        InnAmbience.Reset();
        Widget->RemoveFromParent();
        SetBoardInputMode();
        if(!bRefreshing && Graph.Nodes.IsValidIndex(CurrentNode)
            && Graph.Nodes[CurrentNode].NodeType==EBoardNodeType::Rumor
            && !Graph.Nodes[CurrentNode].bLocalInn)
            ShowJournalLesson();
        if(!bRefreshing) PresentRecoveryDecision();
    }
}

void ABoardNavigationController::ClickArrow()
{
    // Slate handles inventory clicks. Keep route hit-testing out of its visible geometry,
    // including disabled controls during commitment and when a button has keyboard focus.
    if (InventoryWidget && InventoryWidget->BlocksBoardPointer()) return;
    if (IsTurnResolving()) { FastForwardTurnResolution(); return; }
    if (SelectDestination(GetHoveredNode())) UBoardSfxBank::Play(this,TEXT("UIAccept"));
}

void ABoardNavigationController::FastForwardTurnResolution()
{
    if (IsTurnResolving() && !bFastResolution)
    {
        bFastResolution=true;
        bFastTravel=true;
        FastResolutionRate=(1.f-ResolutionProgress)/.35f;
    }
    else if (IsTravelling() && !bFastTravel)
    {
        bFastTravel=true;
    }
}

void ABoardNavigationController::TickTurnResolution(float DeltaSeconds)
{
    if (!ResolutionWidget) return;
    const float Duration=FMath::Clamp(GetDefault<UBoardNavigationSettings>()->TurnResolutionDuration*1.35f,2.8f,7.f);
    // Fast-forward completes in at most 0.35 s, without restarting a row or paying again.
    const float Rate=bFastResolution ? FMath::Max(1.f/Duration,FastResolutionRate) : 1.f/Duration;
    ResolutionProgress=FMath::Min(1.f,ResolutionProgress+DeltaSeconds*Rate);
    ResolutionWidget->SetProgress(ResolutionProgress);
    if (!bPlayedTimeSfx && ResolutionProgress>=.12f) { bPlayedTimeSfx=true; UBoardSfxBank::Play(this,TEXT("TimeSpent")); }
    if (!bPlayedFoodSfx && ResolutionProgress>=.40f)
    {
        bPlayedFoodSfx=true;
        const int32 FoodBefore=GetRunStateView().Resources.Food;
        if (FoodBefore>3 && PresentedArrival.Resources.Food<=3) UBoardSfxBank::Play(this,TEXT("FoodLow"));
        else if (CommittedFoodCost>0) UBoardSfxBank::Play(this,TEXT("FoodSpent"));
        else if (ResolutionFoodDelta>0) UBoardSfxBank::Play(this,TEXT("FoodEarned"));
    }
    if (!bPlayedBaniSfx && ResolutionProgress>=.66f) { bPlayedBaniSfx=true; if (ResolutionBaniDelta<0) UBoardSfxBank::Play(this,TEXT("BaniSpent")); else if (ResolutionBaniDelta>0) UBoardSfxBank::Play(this,TEXT("BaniEarned")); }
    if (!bPlayedRoosterSfx && ResolutionProgress>=.87f) { bPlayedRoosterSfx=true; if (bPlayRoosterOnArrival) UBoardSfxBank::Play(this,TEXT("Rooster")); }
    GetWorld()->GetSubsystem<UBoardVisualTransition>()->SetCoordinatedProgress(ResolutionProgress);
    if (ResolutionProgress>=1.f)
    {
        ResolutionWidget->RemoveFromParent(); ResolutionWidget=nullptr;
        if (!bTimeTransitionPaused) StartTravelAnimation();
    }
}

void ABoardNavigationController::CancelTurnResolution()
{
    if (!ResolutionWidget) return;
    ResolutionWidget->RemoveFromParent(); ResolutionWidget=nullptr;
    GetWorld()->GetSubsystem<UBoardVisualTransition>()->CancelForTravel();
}

float ABoardNavigationController::GetArrowScale() const
{
    int32 Width, Height;
    GetViewportSize(Width, Height);
    return FMath::Clamp(Height / 900.0f, 0.8f, 1.5f);
}

bool ABoardNavigationController::ProjectArrow(const FBoardNavigationNode& Node, FVector2D& Position) const
{
    const double Bob = 12.0 * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.6);
    const double Height = GetDefault<UBoardNavigationSettings>()->ArrowHeight + Bob;
    if(!ProjectWorldLocationToScreen(Node.WorldPosition + FVector(0, 0, Height), Position)) return false;
    int32 Width,ScreenHeight; GetViewportSize(Width,ScreenHeight);
    Position.X=FMath::Clamp(Position.X,32.0,FMath::Max(32.0,Width-32.0));
    Position.Y=FMath::Clamp(Position.Y,200.0,FMath::Max(200.0,ScreenHeight-50.0));
    return true;
}

int32 ABoardNavigationController::GetHoveredNode() const
{
    float MouseX, MouseY;
    if (!GetMousePosition(MouseX, MouseY))
    {
        return INDEX_NONE;
    }

    const float Scale = GetArrowScale();
    int32 Closest = INDEX_NONE;
    double Best = TNumericLimits<double>::Max();
    for (const FBoardNavigationNode& Node : GetAvailableDestinations())
    {
        FVector2D Position;
        if (ProjectArrow(Node, Position))
        {
            const FVector2D Offset = FVector2D(MouseX, MouseY) - Position;
            const double Distance = Offset.SizeSquared();
            if (FMath::Abs(Offset.X) <= 26 * Scale && Offset.Y >= -30 * Scale && Offset.Y <= 28 * Scale && Distance < Best)
            {
                Best = Distance;
                Closest = Node.NodeID;
            }
        }
    }
    return Closest;
}

void ABoardNavigationController::BoardNavDebug()
{
#if !UE_BUILD_SHIPPING
    bDebug = !bDebug;
#endif
}

void ABoardNavigationController::DrawConnections() const
{
    const FVector Lift(0, 0, 55);
    for (const TArray<FBoardRoadLink>& Links : Graph.Links)
    {
        for (const FBoardRoadLink& Link : Links)
        {
            const TArray<FVector>& Points = Link.Path.Points;
            for (int32 Index = 1; Index < Points.Num(); ++Index)
            {
                DrawDebugLine(GetWorld(), Points[Index - 1] + Lift, Points[Index] + Lift, FColor::Cyan, false, -1, 0, 2);
            }
            const FVector End = Points.Last() + Lift;
            DrawDebugDirectionalArrow(GetWorld(), Link.Path.At(Link.Path.Length() - 60.0) + Lift, End, 25, FColor::Yellow, false, -1, 0, 3);
        }
    }
}

ABoardNavigationHUD::ABoardNavigationHUD()
{
    static ConstructorHelpers::FObjectFinder<UTexture2D> Panels(TEXT("/Game/RomanianPCG/UI/panels"));
    static ConstructorHelpers::FObjectFinder<UFont> DisplayFont(TEXT("/Game/RomanianPCG/UI/Fonts/Marcellus/Marcellus-Regular_Font"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Sun(TEXT("/Game/RomanianPCG/UI/UI_Sun"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Rain(TEXT("/Game/RomanianPCG/UI/UI_Rain"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Fog(TEXT("/Game/RomanianPCG/UI/UI_Fog"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Compass(TEXT("/Game/RomanianPCG/UI/UI_Compass"));
    ParchmentPanels=Panels.Object;
    HudDisplayFont=DisplayFont.Object;
    WeatherSunIcon=Sun.Object; WeatherRainIcon=Rain.Object; WeatherFogIcon=Fog.Object;
    CompassIcon=Compass.Object;
}

void ABoardNavigationHUD::DrawParchment(FVector2D Pos,FVector2D Size,float Corner)
{
    if (!Canvas) return;
    // Independent atlas border pieces must repeat at their natural size;
    // never scale the entire atlas region as a single nine-slice.
    DrawRect(FLinearColor(.91f,.79f,.48f,.97f),Pos.X,Pos.Y,Size.X,Size.Y);
    const float Edge=FMath::Clamp(Corner*.28f,3.f,7.f);
    const FLinearColor Dark(.27f,.19f,.11f,.98f),Light(.98f,.91f,.64f,.97f);
    DrawRect(Dark,Pos.X,Pos.Y,Size.X,Edge);
    DrawRect(Dark,Pos.X,Pos.Y+Size.Y-Edge,Size.X,Edge);
    DrawRect(Dark,Pos.X,Pos.Y,Edge,Size.Y);
    DrawRect(Dark,Pos.X+Size.X-Edge,Pos.Y,Edge,Size.Y);
    // The edge ornament is stamped rather than stretched; lower and side
    // edges are rotated to keep the same outward-facing orientation.
    if (!ParchmentPanels) return;
    const float Tile=FMath::Clamp(Corner*.72f,12.f,24.f);
    const FVector2D UV(.080f,.030f),UVSize(.024f,.052f);
    const auto Stamp=[this,UV,UVSize,Tile](FVector2D P,float Angle)
    {
        Canvas->K2_DrawTexture(ParchmentPanels,P,FVector2D(Tile,Tile),UV,UVSize,
            FLinearColor::White,BLEND_Translucent,Angle,FVector2D(.5f,.5f));
    };
    for(float X=Tile;X+Tile<Size.X-Tile*.25f;X+=Tile)
    {
        Stamp(Pos+FVector2D(X,Edge),0.f);
        Stamp(Pos+FVector2D(X,Size.Y-Edge-Tile),180.f);
    }
    for(float Y=Tile;Y+Tile<Size.Y-Tile*.25f;Y+=Tile)
    {
        Stamp(Pos+FVector2D(Edge,Y),270.f);
        Stamp(Pos+FVector2D(Size.X-Edge-Tile,Y),90.f);
    }
    // Corners mask the joins between horizontal and vertical runs.
    for(int32 I=0;I<2;++I)for(int32 J=0;J<2;++J)
    {
        const float X=I ? Pos.X+Size.X-Edge*1.8f : Pos.X;
        const float Y=J ? Pos.Y+Size.Y-Edge*1.8f : Pos.Y;
        DrawRect(Light,X,Y,Edge*1.8f,Edge*1.8f);
        DrawRect(Dark,X+Edge*.45f,Y+Edge*.45f,Edge*.9f,Edge*.9f);
    }
}

void ABoardNavigationHUD::DrawWeatherWheel(EBoardWeather Weather,float Scale)
{
    if(!Canvas) return;
    Scale*=.81f; // Weather wheel is 10% smaller again (81% of original).
    const double Now=GetWorld()->GetTimeSeconds();
    if(!bWeatherSeen) {PreviousWeather=TargetWeather=Weather;bWeatherSeen=true;WeatherChangeStarted=Now;}
    if(Weather!=TargetWeather)
    {
        PreviousWeather=TargetWeather;TargetWeather=Weather;WeatherChangeStarted=Now;
    }
    const float Duration=1.35f;
    const float Raw=FMath::Clamp(float((Now-WeatherChangeStarted)/Duration),0.f,1.f);
    const float Ease=Raw*Raw*(3.f-2.f*Raw);
    const int32 From=int32(PreviousWeather), To=int32(TargetWeather);
    const int32 Turns=(To-From+3)%3;
    const float Rotation=(2.f*PI/3.f)*Turns*Ease;
    const FVector2D Size(275.f*Scale,175.f*Scale);
    const FVector2D Pos(Canvas->SizeX*.5f-Size.X*.5f,14.f);
    // The half-disc has a stepped, dark timber rim with a restrained brass inner edge,
    // echoing the pixel-cut ornament on the parchment panels.
    const FVector2D DiscCenter(Pos.X+Size.X*.5f,Pos.Y+Size.Y*.84f);
    const float DiscRadius=Size.X*.49f;
    const float Rim=FMath::Max(5.f,7.f*Scale);
    const FLinearColor RimDark(.17f,.12f,.065f,.94f);
    const FLinearColor RimGold(.58f,.43f,.20f,.88f);
    // One triangle fan gives a uniform translucent grey: no stacked alpha bands.
    const FLinearColor DiscGrey(.25f,.27f,.28f,.56f);
    constexpr int32 ArcSteps=256;
    for(int32 I=0;I<ArcSteps;++I)
    {
        const float A0=PI*(1.f-float(I)/ArcSteps);
        const float A1=PI*(1.f-float(I+1)/ArcSteps);
        const FVector2D P0=DiscCenter+FVector2D(FMath::Cos(A0),-FMath::Sin(A0))*DiscRadius;
        const FVector2D P1=DiscCenter+FVector2D(FMath::Cos(A1),-FMath::Sin(A1))*DiscRadius;
        FCanvasUVTri Tri;
        Tri.V0_Pos=DiscCenter;
        Tri.V1_Pos=P0;
        Tri.V2_Pos=P1;
        Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=FVector2D::ZeroVector;
        Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=DiscGrey;
        Canvas->K2_DrawTriangle(nullptr,{Tri});
    }
    // Joined perimeter: the flat base touches both ends of the curved rim.
    for(int32 I=0;I<ArcSteps;++I)
    {
        const float A0=PI*(1.f-float(I)/ArcSteps);
        const float A1=PI*(1.f-float(I+1)/ArcSteps);
        const FVector2D P0=DiscCenter+FVector2D(FMath::Cos(A0),-FMath::Sin(A0))*DiscRadius;
        const FVector2D P1=DiscCenter+FVector2D(FMath::Cos(A1),-FMath::Sin(A1))*DiscRadius;
        DrawLine(P0.X,P0.Y,P1.X,P1.Y,RimDark,Rim);
        const float InnerRadius=DiscRadius-Rim*.65f;
        const FVector2D G0=DiscCenter+FVector2D(FMath::Cos(A0),-FMath::Sin(A0))*InnerRadius;
        const FVector2D G1=DiscCenter+FVector2D(FMath::Cos(A1),-FMath::Sin(A1))*InnerRadius;
        DrawLine(G0.X,G0.Y,G1.X,G1.Y,RimGold,FMath::Max(2.f,3.3f*Scale));
    }
    DrawRect(RimDark,DiscCenter.X-DiscRadius,DiscCenter.Y-Rim*.5f,DiscRadius*2.f,Rim);
    DrawRect(RimGold,DiscCenter.X-DiscRadius+Rim,DiscCenter.Y-Rim*.5f,
        DiscRadius*2.f-Rim*2.f,FMath::Max(2.f,3.3f*Scale));
    const FVector2D Center(Pos.X+Size.X*.5f,Pos.Y+132.f*Scale);
    const float Radius=57.f*Scale,IconSize=76.f*Scale;
    UTexture2D* Icons[]={WeatherSunIcon,WeatherRainIcon,WeatherFogIcon};
    for(int32 I=0;I<3;++I)
    {
        if(!Icons[I])continue;
        const float Angle=PI*.5f-float((I-From+3)%3)*(2.f*PI/3.f)+Rotation;
        const FVector2D TopLeft=Center+FVector2D(FMath::Cos(Angle),-FMath::Sin(Angle))*Radius-FVector2D(IconSize*.5f);
        const float ClipTop=Pos.Y+18.f*Scale,ClipBottom=Pos.Y+121.f*Scale;
        const float DrawTop=FMath::Max(TopLeft.Y,ClipTop),DrawBottom=FMath::Min(TopLeft.Y+IconSize,ClipBottom);
        if(DrawBottom<=DrawTop)continue;
        // The next weather symbol fades in only once it reaches the visible crown.
        const float Reveal=I==From ? 1.f : FMath::Clamp((Pos.Y+101.f*Scale-(TopLeft.Y+IconSize*.5f))/(17.f*Scale),0.f,1.f);
        if(Reveal<=0.f)continue;
        const float UVTop=(DrawTop-TopLeft.Y)/IconSize,UVHeight=(DrawBottom-DrawTop)/IconSize;
        // Offset silhouette gives each weather symbol a soft, readable drop shadow.
        const FVector2D ShadowOffset(2.5f*Scale,3.f*Scale);
        Canvas->K2_DrawTexture(Icons[I],FVector2D(TopLeft.X+ShadowOffset.X,DrawTop+ShadowOffset.Y),
            FVector2D(IconSize,DrawBottom-DrawTop),FVector2D(0.f,UVTop),
            FVector2D(1.f,UVHeight),FLinearColor(.02f,.025f,.03f,Reveal*.48f),
            BLEND_Translucent,0.f,FVector2D(.5f,.5f));
        Canvas->K2_DrawTexture(Icons[I],FVector2D(TopLeft.X,DrawTop),FVector2D(IconSize,DrawBottom-DrawTop),
            FVector2D(0.f,UVTop),FVector2D(1.f,UVHeight),FLinearColor(1.f,1.f,1.f,Reveal),BLEND_Translucent,0.f,FVector2D(.5f,.5f));
    }
    const TCHAR* WeatherNames[]={TEXT("Clear Skies"),TEXT("Rain"),TEXT("Heavy Fog")};
    const float TextScale=1.78f*Scale;
    const FString Label=WeatherNames[Raw<.55f ? From : To];
    float TW,TH;GetTextSize(Label,TW,TH,BoardParchmentStyle::CanvasFont(),TextScale);
    UFont* Face=BoardParchmentStyle::CanvasFont();
    const int32 PixelSize=FMath::Max(1,FMath::RoundToInt(Face->LegacyFontSize*TextScale));
    FCanvasTextItem WeatherText(FVector2D(FMath::RoundToInt(Center.X-TW*.5f),
        FMath::RoundToInt(Pos.Y+117.f*Scale)),FText::FromString(Label),
        FSlateFontInfo(Face,PixelSize),FLinearColor(.96f,.93f,.84f));
    WeatherText.EnableShadow(FLinearColor(.025f,.02f,.015f,.75f),FVector2D(2.f*Scale,2.5f*Scale));
    Canvas->DrawItem(WeatherText);
}

void ABoardNavigationHUD::DrawCompass(float Scale)
{
    if(!Canvas || !CompassIcon) return;
    // Anchor opposite the centred top weather wheel, at a deliberately smaller scale.
    const float Side=FMath::Min(143.f*Scale,Canvas->SizeY*.184f); // 15% larger for compass lettering.
    const FVector2D Position((Canvas->SizeX-Side)*.5f,Canvas->SizeY-Side-20.f*Scale);
    // North is the objective from the player's present location, never world +Y.
    // The same convention is used by innkeeper advice at its referenced fork.
    if(!PlayerOwner || !PlayerOwner->GetPawn()) return;
    const FVector Origin=PlayerOwner->GetPawn()->GetActorLocation();
    FVector Objective=FVector::ZeroVector;
    bool bHasObjective=false;
    if(const ABoardNavigationController* Navigation=Cast<ABoardNavigationController>(PlayerOwner))
    {
        if(Navigation->Graph.Nodes.IsValidIndex(Navigation->Graph.Finish))
        {
            Objective=Navigation->Graph.Nodes[Navigation->Graph.Finish].WorldPosition;
            bHasObjective=true;
        }
    }
    else if(GetWorld() && GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>())
    {
        if(!GraveyardExit.IsValid())
        {
            for(TActorIterator<ATriggerBox> It(GetWorld());It;++It)
                if(It->ActorHasTag(TEXT("Graveyard.EncounterExit")))
                {
                    GraveyardExit=*It;
                    break;
                }
        }
        if(GraveyardExit.IsValid())
        {
            Objective=GraveyardExit->GetActorLocation();
            bHasObjective=true;
        }
    }
    if(!bHasObjective) return;
    const FVector NorthWorld=BoardObjectiveDirections::NorthVector(Origin,Objective);
    if(NorthWorld.IsNearlyZero()) return;
    // Projecting a distant target fails when it is behind the camera, making
    // the compass disappear. Use camera-relative horizontal bearing instead.
    const FRotator Heading(0.f,PlayerOwner->GetControlRotation().Yaw,0.f);
    const float Right=FVector::DotProduct(NorthWorld,FRotationMatrix(Heading).GetUnitAxis(EAxis::Y));
    const float Forward=FVector::DotProduct(NorthWorld,Heading.Vector());
    const float Rotation=FMath::RadiansToDegrees(FMath::Atan2(Right,Forward));
    Canvas->K2_DrawTexture(CompassIcon,Position,FVector2D(Side,Side),FVector2D::ZeroVector,
        FVector2D(1.f,1.f),FLinearColor::White,BLEND_Translucent,Rotation,FVector2D(.5f,.5f));
}

float ABoardNavigationHUD::DrawRunPanels(const FBoardRunState& State, const FBoardTravelTurn& Turn, float Scale)
{
    // Canvas magnification blurred the imported Marcellus glyph atlas.
    // Prefer the engine's pre-sized large font at native resolution for this HUD.
    UFont* Font = BoardParchmentStyle::CanvasFont();
    const float TextScale = 1.53f * Scale;
    const float DetailScale = 1.16f * Scale;
    // Keep both lines inside the repeating 12px border and corner ornaments.
    const float PaddingX = 27.f * Scale, PaddingY = 18.f * Scale;
    const float Gap = 8.f * Scale, Margin = 24.f;
    const FString Time = FBoardRunPresentation::RemainingTime(Turn.TimeUnitsRemaining);
    const TCHAR* Difficulties[] = {TEXT("Easy"), TEXT("Medium"), TEXT("Hard")};
    const TCHAR* Phases[] = {TEXT("Morning"), TEXT("Noon"), TEXT("Afternoon"), TEXT("Evening")};
    const FString Detail = FString::Printf(TEXT("%s | Day %d | %s"),
        Difficulties[static_cast<int32>(State.Difficulty)], Turn.TravelDay, Phases[static_cast<int32>(Turn.Phase)]);
    float TimeW, TimeH, DetailW, DetailH;
    GetTextSize(Time, TimeW, TimeH, Font, TextScale);
    GetTextSize(Detail, DetailW, DetailH, Font, DetailScale);
    const FString Food = FText::Format(NSLOCTEXT("BoardNavigation", "HudFood", "Food  {0}"), FText::AsNumber(State.Resources.Food)).ToString();
    const FString Bani = FText::Format(NSLOCTEXT("BoardNavigation", "HudBani", "Bani  {0}"), FText::AsNumber(State.Resources.Bani)).ToString();
    float FoodW, FoodH, BaniW, BaniH;
    GetTextSize(Food, FoodW, FoodH, Font, TextScale);
    GetTextSize(Bani, BaniW, BaniH, Font, TextScale);
    // Both corners use the same content-driven dimensions and safe ornament inset.
    const float PanelW=FMath::Max(296.f*Scale,
        FMath::Max(FMath::Max(TimeW,DetailW),FMath::Max(FoodW,BaniW))+2*PaddingX+16.f*Scale);
    const float PanelH=FMath::Max(TimeH+DetailH,FoodH+BaniH)+Gap+2*PaddingY+8.f*Scale;
    const float RightX=Canvas->SizeX-Margin-PanelW;
    DrawParchment(FVector2D(Margin,Margin),FVector2D(PanelW,PanelH),22.f*Scale);
    DrawParchment(FVector2D(RightX,Margin),FVector2D(PanelW,PanelH),22.f*Scale);
    const FLinearColor Ink(.18f,.11f,.06f);
    // Subtle warning breath: one full dark-to-red-to-dark cycle every 3s.
    // The two resources trigger independently; no flashing or panel-scale changes.
    const bool bLowTime=State.InitialDeadline>0 &&
        Turn.TimeUnitsRemaining*4<State.InitialDeadline;
    const bool bLowFood=State.Resources.Food<4;
    const float Phase=GetWorld()->GetTimeSeconds()*(2.f*PI/3.f);
    const float Breath=FMath::SmoothStep(0.f,1.f,.5f-.5f*FMath::Cos(Phase));
    static UFont* StrongFont=LoadObject<UFont>(nullptr,
        TEXT("/Game/RomanianPCG/UI/Fonts/Alegreya/static/Alegreya-Bold_Font.Alegreya-Bold_Font"));
    if(StrongFont && !StrongFont->IsRooted()) StrongFont->AddToRoot();
    const auto DrawLabel=[this,Font,&Ink,Breath](const FString& Label,float CenterX,float Y,float Size,bool bWarning,bool bBold)
    {
        UFont* Face=bBold && StrongFont ? StrongFont : Font;
        const float BreathingScale=bWarning ? 1.f+.055f*Breath : 1.f;
        float Width=0.f,Height=0.f;
        GetTextSize(Label,Width,Height,Face,Size);
        // Keep the font atlas at a fixed pixel size: rounding an animated font size
        // caused visible one-pixel jumps even while the HUD was otherwise idle.
        const int32 PixelSize=FMath::Max(1,FMath::RoundToInt(Face->LegacyFontSize*Size));
        const FLinearColor WarningInk=FMath::Lerp(FLinearColor(.10f,.08f,.07f),
            FLinearColor(.70f,.06f,.055f),Breath);
        const float DrawX=CenterX-Width*BreathingScale*.5f;
        const float DrawY=Y-Height*(BreathingScale-1.f)*.5f;
        FCanvasTextItem TextItem(FVector2D(DrawX,DrawY),
            FText::FromString(Label),FSlateFontInfo(Face,PixelSize),bWarning ? WarningInk : Ink);
        TextItem.Scale=FVector2D(BreathingScale,BreathingScale);
        Canvas->DrawItem(TextItem);
    };
    // Centre each panel's two-line group and lower it slightly inside the ornament frame.
    const float LeftY=Margin+(PanelH-(TimeH+Gap+DetailH))*.5f+2.f*Scale;
    const float RightY=Margin+(PanelH-(FoodH+Gap+BaniH))*.5f+2.f*Scale;
    DrawLabel(Time,Margin+PanelW*.5f,LeftY,TextScale,bLowTime,false);
    DrawLabel(Detail,Margin+PanelW*.5f,LeftY+TimeH+Gap,DetailScale,false,false);
    DrawLabel(Food,RightX+PanelW*.5f,RightY,TextScale,bLowFood,true);
    DrawLabel(Bani,RightX+PanelW*.5f,RightY+FoodH+Gap,TextScale,false,true);
    return Margin + PanelH + PaddingY;
}

void ABoardNavigationHUD::DrawHUD()
{
    Super::DrawHUD();
    const ABoardNavigationController* Navigation = Cast<ABoardNavigationController>(PlayerOwner);
    if(!Canvas) return;
    if(!Navigation)
    {
        if(GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>())
        {
            const UBoardRunSubsystem* Run = GetWorld()->GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
            float InstructionsY = 24.f;
            if (Run && Run->IsInitialized())
            {
                const float HudScale=FMath::Clamp(Canvas->SizeY / 900.f,.8f,1.5f);
                InstructionsY = DrawRunPanels(Run->GetState(), Run->GetConditions(), HudScale);
                DrawWeatherWheel(Run->GetConditions().Weather,HudScale);
                DrawCompass(HudScale);
                const AGraveyardTravelGameMode* Grave=GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>();
                if(Grave && Grave->IsChurchMessageOpen())
                {
                    const float Width=FMath::Min(980.f*HudScale,Canvas->SizeX*.84f);
                    const float Height=FMath::Min(410.f*HudScale,Canvas->SizeY*.65f);
                    const float X=(Canvas->SizeX-Width)*.5f;
                    const float Y=(Canvas->SizeY-Height)*.5f;
                    DrawParchment(FVector2D(X,Y),FVector2D(Width,Height),22.f*HudScale);
                    const FString Message=Grave->GetChurchMessage();
                    TArray<FString> Lines;
                    Message.ParseIntoArrayLines(Lines,false);
                    const float Scale=1.25f*HudScale;
                    const float Step=47.f*HudScale;
                    float TextY=Y+34.f*HudScale;
                    for(const FString& Line:Lines)
                    {
                        // Each authored line is deliberately short enough for this panel.
                        DrawText(Line,FLinearColor(.30f,.20f,.12f),X+36.f*HudScale,TextY,
                            BoardParchmentStyle::CanvasFont(),Scale);
                        TextY+=Line.IsEmpty() ? Step*.55f : Step;
                    }
                }
                const FString BellPrompt=Grave ? Grave->GetBellPrompt() : FString();
                if(!BellPrompt.IsEmpty())
                {
                    if(Grave && Grave->IsBellMode())
                    {
                        // Portrait instruction card at screen left; keep the bell itself clear.
                        const float Width=300.f*HudScale;
                        const float Height=276.f*HudScale;
                        const float X=24.f*HudScale;
                        const float Y=FMath::Max(InstructionsY+14.f*HudScale,240.f*HudScale);
                        DrawParchment(FVector2D(X,Y),FVector2D(Width,Height),14.f*HudScale);
                        const FLinearColor Ink(.30f,.20f,.12f);
                        const float TextX=X+22.f*HudScale;
                        const float Step=38.f*HudScale;
                        DrawText(TEXT("BELL MELODY"),Ink,TextX,Y+20.f*HudScale,
                            BoardParchmentStyle::CanvasFont(),1.25f*HudScale);
                        DrawText(TEXT("UP / DOWN"),Ink,TextX,Y+20.f*HudScale+Step,
                            BoardParchmentStyle::CanvasFont(),1.15f*HudScale);
                        DrawText(TEXT("LEFT / RIGHT"),Ink,TextX,Y+20.f*HudScale+Step*2,
                            BoardParchmentStyle::CanvasFont(),1.15f*HudScale);
                        DrawText(TEXT("E - Leave"),Ink,TextX,Y+20.f*HudScale+Step*3,
                            BoardParchmentStyle::CanvasFont(),1.15f*HudScale);
                        const FString Feedback=BellPrompt.StartsWith(TEXT("Match the crypt melody"))
                            ? TEXT("Match the crypt clue") : BellPrompt;
                        DrawText(Feedback,Ink,TextX,Y+20.f*HudScale+Step*4.4f,
                            BoardParchmentStyle::CanvasFont(),.96f*HudScale);
                    }
                    else
                    {
                        const float Width=FMath::Min(690.f*HudScale,Canvas->SizeX*.7f);
                        const float Height=85.f*HudScale;
                        const float X=(Canvas->SizeX-Width)*.5f;
                        const float Y=Canvas->SizeY-260.f*HudScale;
                        DrawParchment(FVector2D(X,Y),FVector2D(Width,Height),14.f*HudScale);
                        float TextW,TextH;
                        const float PromptScale=1.15f*HudScale;
                        GetTextSize(BellPrompt,TextW,TextH,BoardParchmentStyle::CanvasFont(),PromptScale);
                        DrawText(BellPrompt,FLinearColor(.30f,.20f,.12f),X+(Width-TextW)*.5f,Y+(Height-TextH)*.5f,
                            BoardParchmentStyle::CanvasFont(),PromptScale);
                    }
                }
            }
            if(Run && Run->IsTutorialActive() && !Run->HasTutorialStep(128))
            {
                const AGraveyardTravelGameMode* Grave=GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>();
                const float PanelW=430.f,PanelH=350.f,Left=24.f,Top=InstructionsY+8.f;
                DrawParchment(FVector2D(Left,Top),FVector2D(PanelW,PanelH),20.f);
                const FLinearColor Ink(.24f,.13f,.07f),Done(.12f,.43f,.19f);
                DrawText(TEXT("EXPLORE THE GRAVEYARD"),Ink,Left+24,Top+24,BoardParchmentStyle::CanvasFont(),1.45f);
                DrawText(TEXT("Practise the three controls:"),Ink,Left+24,Top+82,BoardParchmentStyle::CanvasFont(),1.2f);
                DrawText(TEXT("1. WASD  -  Walk"),Grave && Grave->HasTutorialWalked() ? Done : Ink,
                    Left+26,Top+137,BoardParchmentStyle::CanvasFont(),1.35f);
                DrawText(TEXT("2. MOUSE  -  Look around"),Grave && Grave->HasTutorialLooked() ? Done : Ink,
                    Left+26,Top+189,BoardParchmentStyle::CanvasFont(),1.35f);
                DrawText(TEXT("3. SHIFT + WASD  -  Sprint"),Grave && Grave->HasTutorialSprinted() ? Done : Ink,
                    Left+26,Top+241,BoardParchmentStyle::CanvasFont(),1.35f);
                DrawText(TEXT("The lesson closes once all three are done."),Ink,
                    Left+24,Top+301,BoardParchmentStyle::CanvasFont(),1.03f);
                return;
            }
            // No debug instruction or projected exit labels in the biome.
            // The physical exit sign and its trigger remain authoritative.
        }
        return;
    }

    const float BaseScale = Navigation->GetArrowScale();
    float DebugY = 24;
    if (Navigation->IsNavigationReady())
    {
        // Hold the presented endpoint through the road walk; gameplay still commits on arrival.
        const auto& State = Navigation->IsTravelling() ? Navigation->PresentedArrival : Navigation->GetRunStateView();
        const FBoardTravelTurn Turn = Navigation->IsTravelling() ? FBoardRunRules::GetTurn(State) : Navigation->GetTravelTurn();
        if (Navigation->IsTurnResolving()) return;
        DebugY = DrawRunPanels(State, Turn, BaseScale);
        // Tutorial pointers are painted in the highest Slate layer, over the journal and HUD.
        if (!Navigation->IsTravelling() && State.Status != EBoardRunStatus::InProgress)
        {
            const float PanelW=680.f*BaseScale,PanelH=116.f*BaseScale;
            const float X=(Canvas->SizeX-PanelW)*.5f,Y=226.f*BaseScale;
            DrawParchment(FVector2D(X,Y),FVector2D(PanelW,PanelH),19.f*BaseScale);
            const FString Result=State.Status==EBoardRunStatus::Succeeded
                ? TEXT("DESTINATION REACHED") : TEXT("JOURNEY FAILED");
            const FString Action=TEXT("Enter: New Run     |     R: Replay");
            float TitleW,TitleH,ActionW,ActionH;
            GetTextSize(Result,TitleW,TitleH,BoardParchmentStyle::CanvasFont(),1.8f*BaseScale);
            GetTextSize(Action,ActionW,ActionH,BoardParchmentStyle::CanvasFont(),1.25f*BaseScale);
            const FLinearColor Ink(.24f,.13f,.07f);
            UFont* Face=BoardParchmentStyle::CanvasFont();
            const auto DrawEndText=[this,Face,&Ink](const FString& Label,float TextX,float TextY,float Size)
            {
                const int32 PixelSize=FMath::Max(1,FMath::RoundToInt(Face->LegacyFontSize*Size));
                FCanvasTextItem Item(FVector2D(FMath::RoundToInt(TextX),FMath::RoundToInt(TextY)),
                    FText::FromString(Label),FSlateFontInfo(Face,PixelSize),Ink);
                Canvas->DrawItem(Item);
            };
            DrawEndText(Result,X+(PanelW-TitleW)*.5f,Y+24.f*BaseScale,1.8f*BaseScale);
            DrawEndText(Action,X+(PanelW-ActionW)*.5f,Y+70.f*BaseScale,1.25f*BaseScale);
        }
    }

    // No transient travel debug banner; the resource HUD and destination cards remain.
    // Camera controls are taught through the guided tutorial; no persistent debug strip.
    TArray<FBox2D> Cards;
    // Upcoming-node labels are background context. Paint them first so the
    // actionable destination parchment cards always appear above them.
    DrawUpcomingNodeFloaters(*Navigation,BaseScale,DebugY,Cards);
    const int32 Hovered = Navigation->GetHoveredNode();
    for (const FBoardNavigationNode& Node : Navigation->GetAvailableDestinations())
    {
        FVector2D Position;
        if (!Navigation->ProjectArrow(Node, Position))
        {
            continue;
        }
        const bool bHovered = Hovered == Node.NodeID;
        const float Scale = BaseScale * (bHovered ? 1.14f : 1.0f);
        const FLinearColor Fill = bHovered ? FLinearColor(1.0f, 0.95f, 0.64f) : FLinearColor(0.98f, 0.65f, 0.24f);
        const FLinearColor Border(0.09f, 0.05f, 0.03f);
        const auto DrawHead = [&](float Width, float Top, float Tip, const FLinearColor& Color)
        {
            FCanvasUVTri Triangle;
            Triangle.V0_Pos = Position + FVector2D(-Width, Top) * Scale;
            Triangle.V1_Pos = Position + FVector2D(Width, Top) * Scale;
            Triangle.V2_Pos = Position + FVector2D(0.0, Tip) * Scale;
            Triangle.V0_UV = Triangle.V1_UV = Triangle.V2_UV = FVector2D::ZeroVector;
            Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = Color;
            Canvas->K2_DrawTriangle(nullptr, {Triangle});
        };
        DrawRect(Border, Position.X - 6 * Scale, Position.Y - 17 * Scale, 12 * Scale, 21 * Scale);
        DrawHead(13, -2, 16, Border);
        DrawRect(Fill, Position.X - 4 * Scale, Position.Y - 15 * Scale, 8 * Scale, 17 * Scale);
        DrawHead(9, 0, 12, Fill);

        TArray<FString> Lines; Navigation->GetDestinationDescription(Node.NodeID).ParseIntoArrayLines(Lines,false);
        bool bSplitTitle=false;
        if(!Lines.IsEmpty())
        {
            FString Location,Effect;
            if(Lines[0].Split(TEXT(" - "),&Location,&Effect) && !Effect.IsEmpty())
            {
                Lines[0]=Location;
                Lines.Insert(Effect,1);
                bSplitTitle=true;
            }
        }
        const float CardScale=FMath::Clamp(BaseScale*.90f,.74f,1.04f);
        float FontScale=1.04f*CardScale+2.f/BoardParchmentStyle::CanvasFont()->LegacyFontSize,TextW=0,LineH=0;
        for(const auto& Line:Lines)
        {
            float W,H; GetTextSize(Line,W,H,BoardParchmentStyle::CanvasFont(),FontScale);
            TextW=FMath::Max(TextW,W); LineH=FMath::Max(LineH,H);
        }
        const float PadX=24.f*CardScale,PadY=20.f*CardScale,Gap=5.f*CardScale;
        const FVector2D Size(290.f*CardScale,(bSplitTitle ? 146.f : 118.f)*CardScale);
        const float MaxTextW=Size.X-2*PadX;
        if(TextW>MaxTextW) { const float Fit=MaxTextW/TextW; FontScale*=Fit; LineH*=Fit; TextW=MaxTextW; }
        const float TotalH=Lines.Num()*(LineH+Gap)-Gap;
        if(TotalH>Size.Y-2*PadY)
        {
            const float Fit=(Size.Y-2*PadY)/TotalH;
            FontScale*=Fit; LineH*=Fit;
        }
        FVector2D Top(Position.X-Size.X*.5f,Position.Y-Size.Y-28*Scale);
        const auto ClampCard=[&]()
        {
            Top.X=FMath::Clamp(Top.X,12.0,FMath::Max(12.0,Canvas->SizeX-Size.X-12));
            Top.Y=FMath::Clamp(Top.Y,12.0,FMath::Max(12.0,Canvas->SizeY-Size.Y-60));
            // Keep the run-resource panels readable when a node nears the top edge.
            if(Top.Y<DebugY+8 && (Top.X<420*BaseScale || Top.X+Size.X>Canvas->SizeX-220*BaseScale))
                Top.Y=FMath::Min<double>(DebugY+8,Canvas->SizeY-Size.Y-60);
        };
        ClampCard();
        for(int32 Attempt=0;Attempt<6;++Attempt)
        {
            const auto* Hit=Cards.FindByPredicate([&](const auto& B){return B.Intersect(FBox2D(Top,Top+Size));});
            if(!Hit) break;
            if(Hit->Max.X+12+Size.X<Canvas->SizeX-12) Top.X=Hit->Max.X+12;
            else if(Hit->Min.X-12-Size.X>12) Top.X=Hit->Min.X-12-Size.X;
            else Top.Y=Hit->Max.Y+12;
            ClampCard();
        }
        Top.X=FMath::RoundToFloat(Top.X);
        Top.Y=FMath::RoundToFloat(Top.Y);
        Cards.Add(FBox2D(Top,Top+Size));
        DrawParchment(Top,Size,13.f*CardScale);
        if(bHovered) DrawRect(FLinearColor(1.f,.74f,.36f,.75f),Top.X+6,Top.Y+5,Size.X-12,2*CardScale);
        DrawLine(Top.X+Size.X*.5f,Top.Y+Size.Y,Position.X,Position.Y-18*Scale,FLinearColor(.8f,.7f,.5f,.8f));
        static UFont* BoldFace=LoadObject<UFont>(nullptr,
            TEXT("/Game/RomanianPCG/UI/Fonts/Alegreya/static/Alegreya-Bold_Font.Alegreya-Bold_Font"));
        if(BoldFace && !BoldFace->IsRooted()) BoldFace->AddToRoot();
        UFont* Regular=BoardParchmentStyle::CanvasFont();
        const auto DrawCardText=[this,FontScale](const FString& Value,UFont* Face,float X,float Y,const FLinearColor& Color,bool bTitle)
        {
            FCanvasTextItem Item(FVector2D(FMath::RoundToInt(X),FMath::RoundToInt(Y)),FText::FromString(Value),
                FSlateFontInfo(Face,FMath::Max(1,FMath::RoundToInt(Face->LegacyFontSize*FontScale)+(bTitle ? 2 : 0))),Color);
            Canvas->DrawItem(Item);
        };
        for(int32 I=0;I<Lines.Num();++I)
        {
            FString Label=Lines[I],Value;
            if(I==0 || (bSplitTitle && I==1)) Label=Label.ToUpper();
            // Bold the stop name, Feature: and Estimated cost: without emboldening values.
            if(I>0 && Lines[I].Split(TEXT(":"),&Label,&Value)) Label+=TEXT(":");
            UFont* LabelFace=BoldFace ? BoldFace : Regular;
            float LabelW=0,LabelH=0,ValueW=0,ValueH=0;
            const float LabelScale=FontScale+(I==0 ? 2.f/FMath::Max(1,LabelFace->LegacyFontSize) : 0.f);
            GetTextSize(Label,LabelW,LabelH,LabelFace,LabelScale);
            if(!Value.IsEmpty()) GetTextSize(Value,ValueW,ValueH,Regular,FontScale);
            const float X=Top.X+(Size.X-LabelW-ValueW)*.5f;
            const float Y=Top.Y+(Size.Y-FMath::Min(TotalH,Size.Y-2*PadY))*.5f+I*(LineH+Gap);
            const FLinearColor Color=I==0 ? FLinearColor(.34f,.20f,.08f) : FLinearColor(.23f,.15f,.08f);
            DrawCardText(Label,LabelFace,X,Y,Color,I==0);
            if(!Value.IsEmpty()) DrawCardText(Value,Regular,X+LabelW,Y,Color,false);
        }
    }

    if (Navigation->bDebug && Navigation->IsNavigationReady())
    {
        const FBoardNavigationGraph& Graph = Navigation->Graph;
        const FString Status = FString::Printf(TEXT("Seed %d | Turn %d | Node %d | Route moves %d to %d (mean %.1f)"),
            Navigation->GetBoardSeed(), Navigation->GetRunStateView().MovesCompleted, Navigation->CurrentNode,
            Graph.Shortest, Graph.Longest, Graph.Mean);

        DrawText(Status, FLinearColor::White, 24, DebugY);
        for (const FBoardNavigationNode& Node : Graph.Nodes)
        {
            FVector2D Position;
            if (Navigation->ProjectWorldLocationToScreen(Node.WorldPosition + FVector(0, 0, 55), Position))
            {
                const FText TypeLabel = Node.NodeID == Graph.Start
                    ? NSLOCTEXT("BoardNavigation", "Start", "Start")
                    : GetBoardNodeLabel(Node);
                const FString Label = FString::Printf(TEXT("%d %s"), Node.NodeID, *TypeLabel.ToString());
                DrawText(Label, FLinearColor::White, Position.X, Position.Y);
            }
        }
    }
    // World-space node cards stay behind the persistent non-diegetic HUD.
    if(Navigation->IsNavigationReady())
    {
        const auto& PanelState=Navigation->IsTravelling() ? Navigation->PresentedArrival : Navigation->GetRunStateView();
        const FBoardTravelTurn PanelTurn=Navigation->IsTravelling() ? FBoardRunRules::GetTurn(PanelState) : Navigation->GetTravelTurn();
        DrawRunPanels(PanelState,PanelTurn,BaseScale);
        DrawWeatherWheel(PanelTurn.Weather,BaseScale);
        DrawCompass(BaseScale);
    }
}

FString ABoardNavigationController::GetDestinationDescription(int32 NodeID) const
{
    if(!Graph.Nodes.IsValidIndex(NodeID)) return {};
    return FBoardRunPresentation::NodeDebugCard(Graph.Nodes[NodeID],GetDestinationMoveQuote(NodeID),GetRunStateView(),bDebug);
}
void ABoardNavigationController::SetFeedback(const FString& Text)
{ FeedbackText=Text; FeedbackUntil=GetWorld()->GetTimeSeconds()+14; }
FString ABoardNavigationController::GetJourneyReport() const
{ return FBoardRunPresentation::JourneyReport(GetRunStateView()); }
bool ABoardNavigationController::IsRecoveryOpen() const
{ return DecisionWidget && !bJourneyDecision; }
bool ABoardNavigationController::CanAcceptRecovery() const
{ return GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->CanAcceptRecovery(); }
void ABoardNavigationController::RemoveDecision()
{
    if(DecisionWidget) DecisionWidget->RemoveFromParent();
    DecisionWidget=nullptr; bJourneyDecision=false;
}
void ABoardNavigationController::ShowDecision(bool bJourney)
{
    if(DecisionWidget || !GetLocalPlayer()) return;
    auto* Widget=CreateWidget<UBoardDecisionWidget>(this,UBoardDecisionWidget::StaticClass());
    if(!Widget) return;
    Widget->SetJourneyMode(bJourney); Widget->SetIsFocusable(true);
    if(bJourney) Widget->SetJourneyText(GetJourneyReport());
    DecisionWidget=Widget; bJourneyDecision=bJourney;
    Widget->AddToPlayerScreen(20);
    if (bJourney)
    {
        // Keep end-of-run camera pan, orbit and zoom usable while the report is minimized.
        // Slate buttons remain clickable in GameAndUI input mode.
        SetBoardInputMode();
    }
    else
    {
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(Widget->TakeWidget());
        SetInputMode(Mode);
    }
}
void ABoardNavigationController::PresentRecoveryDecision()
{
    bRecoveryDecisionPending=false;
    if(bRefreshing || bBiomeTravelPending || bRunRestartPending || !IsNavigationReady() || !GetPawn()
        || IsTravelling() || IsRumorOpen() || DecisionWidget) return;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if(Run->GetState().RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending || Run->EvaluateRecovery()) ShowDecision(false);
}
bool ABoardNavigationController::ResolveRecovery(bool bAccept)
{
    if(!IsRecoveryOpen() || IsTravelling() || bNotifying || IsRumorOpen()) return false;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    const int32 Price=Run->GetState().RecoveryOffer.FoodPrice;
    if(!Run->ResolveRecovery(bAccept)) return false;
    RemoveDecision(); SetBoardInputMode();
    SetFeedback(bAccept ? FString::Printf(TEXT("Surrendered %d Food. Gained one additional day."),Price)
        : TEXT("Declined the traveller's offer. No Food or time spent."));
    TGuardValue<bool> Notifying(bNotifying,true); OnBoardResourcesChanged.Broadcast(Run->GetState().Resources);
    return true;
}
void ABoardNavigationController::DismissJourneyReport()
{ if(DecisionWidget && bJourneyDecision) {RemoveDecision(); SetBoardInputMode();} }

void ABoardNavigationController::ReplayFromJourneyReport()
{
    if (GetRunStateView().Status == EBoardRunStatus::InProgress) return;
    if (APawn* BoardPawn = GetPawn())
        if (UTravellerLocomotionComponent* Locomotion = BoardPawn->FindComponentByClass<UTravellerLocomotionComponent>())
            Locomotion->ClearOutcome();
    ReplayCurrentRun();
}

void ABoardNavigationController::ReturnToMainMenuFromReport()
{
    if (APawn* BoardPawn = GetPawn())
        if (UTravellerLocomotionComponent* Locomotion = BoardPawn->FindComponentByClass<UTravellerLocomotionComponent>())
            Locomotion->ClearOutcome();
    RemoveDecision();
    UGameplayStatics::OpenLevel(this, TEXT("/Game/RomanianPCG/Maps/LVL_MainMenu"));
}
