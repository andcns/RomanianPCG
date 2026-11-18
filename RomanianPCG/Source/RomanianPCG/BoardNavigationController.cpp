#include "BoardNavigationController.h"
#include "BoardSfxBank.h"
#include "TravellerLocomotionComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "BoardBiomeTravel.h"
#include "BoardNavigationSettings.h"
#include "BoardRumorWidget.h"
#include "BoardDecisionWidget.h"
#include "BoardRunPresentation.h"
#include "BoardRunSubsystem.h"
#include "BoardRunRules.h"
#include "BoardVisualTransition.h"
#include "BoardTurnResolutionWidget.h"
#include "BoardInventoryWidget.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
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
        return NSLOCTEXT("BoardNavigation", "VillagerInteraction", "Villager interaction");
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
}

void ABoardNavigationController::BeginPlay()
{
    Super::BeginPlay();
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
    CancelTurnResolution();
    RemoveDecision();
    if (InventoryWidget) { InventoryWidget->RemoveFromParent(); InventoryWidget=nullptr; }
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
        CameraPan=CameraOrbit=FVector2D::ZeroVector; CameraZoom=1.f;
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

void ABoardNavigationController::SetupInputComponent()
{
    Super::SetupInputComponent();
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
    ActiveLink = nullptr;
    Graph = {};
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
    if (!bReturning) bReportPresented = false;
    BoardSeed = Snapshot.Seed;
    UE_LOG(LogBoardNavigation, Display, TEXT("Seed %d: %d nodes, routes %dÃ¢â‚¬â€œ%d moves (mean %.1f)."),
        BoardSeed, Graph.Nodes.Num(), Graph.Shortest, Graph.Longest, Graph.Mean);
    StartAtCurrentNode();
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
        && !bBiomeTravelPending && !bRunRestartPending && !bRecoveryDecisionPending && !IsRumorOpen() && !DecisionWidget && GetRunStateView().RecoveryOffer.Status!=EBoardRecoveryOfferStatus::Pending && GetPawn()
        && !IsTravelling() && Graph.Links.IsValidIndex(CurrentNode))
    {
        for (const FBoardRoadLink& Link : Graph.Links[CurrentNode])
        {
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

bool ABoardNavigationController::SelectDestination(int32 NodeID)
{
    if (bTimeTransitionPaused || GetRunStateView().Status != EBoardRunStatus::InProgress || bNotifying || bBiomeTravelPending || bRunRestartPending || bRecoveryDecisionPending || IsRumorOpen() || DecisionWidget || GetRunStateView().RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        || GetRunStateView().PendingRumorNodeID!=INDEX_NONE || !GetPawn() || IsTravelling() || !Graph.Links.IsValidIndex(CurrentNode))
    {
        return false;
    }
    const FBoardRoadLink* Link = Graph.Links[CurrentNode].FindByPredicate(
        [NodeID](const FBoardRoadLink& Candidate) { return Candidate.Destination == NodeID; });
    if (!Link)
    {
        return false;
    }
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
    bPlayRoosterOnArrival=FBoardRunRules::GetTurn(PresentedArrival).TravelDay>FBoardRunRules::GetTurn(Before).TravelDay && FMath::FRand()<.75f;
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
    TickBoardCamera(DeltaSeconds);
    if (bRefreshPending)
    {
        RefreshBoard();
    }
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
    if (bRaining && !RainLoop.IsValid()) RainLoop=UBoardSfxBank::StartLoop(this,TEXT("Rain"),.20f);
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
    BoardPawn->SetActorLocationAndRotation(Position + FVector(0, 0, PawnHeight),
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
        UBoardSfxBank::Play(this, TEXT("NodeArrival"));
        if (Run->GetState().Resources.Food > Before.Food) UBoardSfxBank::Play(this, TEXT("FoodEarned"));
        if (Run->GetState().Resources.Bani > Before.Bani) UBoardSfxBank::Play(this, TEXT("BaniEarned"));
        if (Run->GetState().Resources.Food <= 3 && Before.Food > 3) UBoardSfxBank::Play(this, TEXT("FoodLow"));
        const bool bRetreated=Run->GetState().NodeID!=Arrived.NodeID;
        if (bRetreated)
        {
            // A zero-cost relocation, never another arrival/quote/encounter callback.
            CurrentNode=Run->GetState().NodeID;
            BoardPawn->SetActorLocation(Graph.Nodes[CurrentNode].WorldPosition+FVector(0,0,PawnHeight),false,nullptr,ETeleportType::TeleportPhysics);
        }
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
    if(!IsRumorOpen() || bNotifying || IsTravelling()) return false;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if(!Run->ResolveRumor(bPay)) return false;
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

void ABoardNavigationController::DismissRumor()
{
    if(GetRunStateView().PendingRumorNodeID!=INDEX_NONE) return;
    if (UBoardRumorWidget* Widget = RumorWidget)
    {
        RumorWidget = nullptr;
        GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->CloseVillagerShop();
        Widget->RemoveFromParent();
        SetBoardInputMode();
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
    if (!bPlayedFoodSfx && ResolutionProgress>=.40f) { bPlayedFoodSfx=true; if (CommittedFoodCost>0) UBoardSfxBank::Play(this,TEXT("FoodSpent")); else if (ResolutionFoodDelta>0) UBoardSfxBank::Play(this,TEXT("FoodEarned")); }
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

float ABoardNavigationHUD::DrawRunPanels(const FBoardRunState& State, const FBoardTravelTurn& Turn, float Scale)
{
    UFont* Font = GEngine->GetMediumFont();
    const float TextScale = 2.6f * Scale;
    const float DetailScale = 1.5f * Scale;
    const float Padding = 16.f * Scale, Gap = 8.f * Scale, Margin = 24.f;
    const FString Time = FBoardRunPresentation::RemainingTime(Turn.TimeUnitsRemaining);
    const FString Weather = FBoardRunPresentation::WeatherStatus(Turn.Weather);
    const TCHAR* Difficulties[] = {TEXT("Easy"), TEXT("Medium"), TEXT("Hard")};
    const TCHAR* Phases[] = {TEXT("Morning"), TEXT("Noon"), TEXT("Afternoon"), TEXT("Evening")};
    const FString Detail = FString::Printf(TEXT("%s | Day %d | %s"),
        Difficulties[static_cast<int32>(State.Difficulty)], Turn.TravelDay, Phases[static_cast<int32>(Turn.Phase)]);
    float TimeW, TimeH, WeatherW, WeatherH, DetailW, DetailH;
    GetTextSize(Time, TimeW, TimeH, Font, TextScale);
    GetTextSize(Weather, WeatherW, WeatherH, Font, TextScale);
    GetTextSize(Detail, DetailW, DetailH, Font, DetailScale);
    const float LeftW = FMath::Max3(TimeW, WeatherW, DetailW) + 2 * Padding;
    const float LeftH = TimeH + WeatherH + DetailH + 2 * Gap + 2 * Padding;
    const FLinearColor Panel(.022f,.030f,.037f,.94f);
    DrawRect(Panel, Margin, Margin, LeftW, LeftH);
    DrawText(Time, FLinearColor::White, Margin + Padding, Margin + Padding, Font, TextScale);
    DrawText(Weather, FLinearColor(.78f,.88f,1.f), Margin + Padding,
        Margin + Padding + TimeH + Gap, Font, TextScale);
    DrawText(Detail, FLinearColor(.85f,.85f,.85f), Margin + Padding,
        Margin + Padding + TimeH + WeatherH + 2 * Gap, Font, DetailScale);

    const FString Food = FText::Format(NSLOCTEXT("BoardNavigation", "HudFood", "Food  {0}"), FText::AsNumber(State.Resources.Food)).ToString();
    const FString Bani = FText::Format(NSLOCTEXT("BoardNavigation", "HudBani", "Bani  {0}"), FText::AsNumber(State.Resources.Bani)).ToString();
    float FoodW, FoodH, BaniW, BaniH;
    GetTextSize(Food, FoodW, FoodH, Font, TextScale);
    GetTextSize(Bani, BaniW, BaniH, Font, TextScale);
    const float RightW = FMath::Max(FoodW, BaniW) + 2 * Padding;
    const float RightX = Canvas->SizeX - Margin - RightW;
    DrawRect(Panel, RightX, Margin, RightW, FoodH + BaniH + Gap + 2 * Padding);
    DrawText(Food, FLinearColor(1.f,.91f,.73f), RightX + Padding, Margin + Padding, Font, TextScale);
    DrawText(Bani, FLinearColor(1.f,.91f,.73f), RightX + Padding, Margin + Padding + FoodH + Gap, Font, TextScale);
    if(State.bDebugInventoryActive)
        DrawText(TEXT("DEBUG INVENTORY ACTIVE"),FLinearColor(1,.3f,.1f),Margin,Margin+LeftH+Padding,GEngine->GetMediumFont());
    return Margin + LeftH + Padding + (State.bDebugInventoryActive ? 24.f : 0.f);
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
                InstructionsY = DrawRunPanels(Run->GetState(), Run->GetConditions(), FMath::Clamp(Canvas->SizeY / 900.f,.8f,1.5f));
            DrawRect(FLinearColor(.02f,.03f,.04f,.94f),24,InstructionsY,FMath::Min(760.f,Canvas->SizeX-48.f),78);
            DrawText(TEXT("Graveyard - follow the path to the wooden exit sign."),FLinearColor::White,36,InstructionsY+12,GEngine->GetMediumFont(),1.3f);
            DrawText(TEXT("Reach the gate marked Exit to return to the road."),FLinearColor::White,36,InstructionsY+42,GEngine->GetMediumFont(),1.3f);
            if(!GraveyardExit.IsValid())
                for(TActorIterator<ATriggerBox> It(GetWorld());It;++It)
                    if(It->ActorHasTag(TEXT("Graveyard.EncounterExit"))) {GraveyardExit=*It;break;}
            if(const auto* ExitActor=GraveyardExit.Get())
            {
                FVector2D Exit;
                if(PlayerOwner->ProjectWorldLocationToScreen(ExitActor->GetActorLocation()+FVector(0,0,220),Exit))
                { DrawRect(FLinearColor(.02f,.03f,.04f,.94f),Exit.X-55,Exit.Y-5,190,28); DrawText(TEXT("[Exit] Return to the road"),FLinearColor::White,Exit.X-50,Exit.Y,GEngine->GetMediumFont()); }
            }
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
        if (!Navigation->IsTravelling() && State.Status != EBoardRunStatus::InProgress)
        {
            DrawRect(FLinearColor(.02f,.03f,.04f,.97f),24,DebugY-4,760*BaseScale,52*BaseScale);
            DrawText(State.Status == EBoardRunStatus::Succeeded ?
                TEXT("Finish reached! Enter: new run | R: replay") : TEXT("Time is up. Enter: new run | R: replay"),
                FLinearColor(1.0f, 0.72f, 0.34f), 24, DebugY, GEngine->GetMediumFont(),2.f*BaseScale);
            DebugY += 60*BaseScale;
        }
    }

    if(!Navigation->FeedbackText.IsEmpty() && GetWorld()->GetTimeSeconds()<Navigation->FeedbackUntil)
    {
        const float Width=FMath::Min(820.f,Canvas->SizeX-48.f);
        TArray<FString> Paragraphs,Lines; Navigation->FeedbackText.ParseIntoArrayLines(Paragraphs);
        for(const auto& Paragraph:Paragraphs)
        {
            TArray<FString> Words; Paragraph.ParseIntoArrayWS(Words); FString Line;
            for(const auto& Word:Words)
            {
                const FString Candidate=Line.IsEmpty() ? Word : Line+TEXT(" ")+Word;
                float W,H; GetTextSize(Candidate,W,H,GEngine->GetMediumFont());
                if(W>Width-20 && !Line.IsEmpty()) { Lines.Add(Line); Line=Word; }
                else Line=Candidate;
            }
            if(!Line.IsEmpty()) Lines.Add(Line);
        }
        const float Height=Lines.Num()*20.f+16;
        DrawRect(FLinearColor(.02f,.03f,.04f,.96f),24,DebugY+4,Width,Height);
        for(int32 I=0;I<Lines.Num();++I) DrawText(Lines[I],FLinearColor::White,34,DebugY+12+I*20,GEngine->GetMediumFont());
        DebugY+=Height+8;
    }
    const float HelpScale=FMath::Clamp(BaseScale,.8f,1.1f);
    const FString CameraHelp=TEXT("WASD / arrows: pan | Right-drag: orbit | Wheel: zoom | Home: reset");
    float HelpW,HelpH; GetTextSize(CameraHelp,HelpW,HelpH,GEngine->GetMediumFont(),HelpScale);
    DrawRect(FLinearColor(.022f,.030f,.037f,.94f),Canvas->SizeX-HelpW-30,Canvas->SizeY-HelpH-28,HelpW+20,HelpH+16);
    DrawText(CameraHelp,FLinearColor(.78f,.88f,1.f),Canvas->SizeX-HelpW-20,Canvas->SizeY-HelpH-20,GEngine->GetMediumFont(),HelpScale);
    TArray<FBox2D> Cards;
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
        const float CardScale=FMath::Clamp(BaseScale,.8f,1.15f);
        float FontScale=1.15f*CardScale,TextW=0,LineH=0;
        for(const auto& Line:Lines)
        {
            float W,H; GetTextSize(Line,W,H,GEngine->GetMediumFont(),FontScale);
            TextW=FMath::Max(TextW,W); LineH=FMath::Max(LineH,H);
        }
        const float MaxTextW=FMath::Min(440.f*CardScale,Canvas->SizeX-48.f);
        if(TextW>MaxTextW) { const float Fit=MaxTextW/TextW; FontScale*=Fit; LineH*=Fit; TextW=MaxTextW; }
        const float Pad=12*CardScale,Gap=3*CardScale;
        const FVector2D Size(TextW+2*Pad,Lines.Num()*(LineH+Gap)-Gap+2*Pad);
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
        Cards.Add(FBox2D(Top,Top+Size));
        DrawRect(bHovered ? FLinearColor(1.f,.74f,.36f) : FLinearColor(.24f,.43f,.48f),Top.X-1,Top.Y-1,Size.X+2,Size.Y+2);
        DrawRect(FLinearColor(.022f,.030f,.037f,.97f),Top.X,Top.Y,Size.X,Size.Y);
        DrawRect(bHovered ? FLinearColor(1.f,.74f,.36f) : FLinearColor(.24f,.43f,.48f),Top.X,Top.Y,Size.X,3*CardScale);
        DrawLine(Top.X+Size.X*.5f,Top.Y+Size.Y,Position.X,Position.Y-18*Scale,FLinearColor(.8f,.7f,.5f,.8f));
        for(int32 I=0;I<Lines.Num();++I)
            DrawText(Lines[I],I==0 ? FLinearColor(1.f,.8f,.45f) : FLinearColor(.93f,.95f,.96f),
                Top.X+Pad,Top.Y+Pad+I*(LineH+Gap),GEngine->GetMediumFont(),FontScale);
    }

    DrawUpcomingNodeFloaters(*Navigation,BaseScale,DebugY,Cards);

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
