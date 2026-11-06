#include "BoardNavigationController.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "BoardBiomeTravel.h"
#include "BoardNavigationSettings.h"
#include "BoardRumorWidget.h"
#include "CanvasItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"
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
        return NSLOCTEXT("BoardNavigation", "Rumor", "Rumor");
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

void AssignNodeTypes(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings, int32 Seed)
{
    const int32 TravelWeight = FMath::Clamp(Settings.TravelNodeWeight, 0, 100);
    const int32 RumorWeight = FMath::Clamp(Settings.RumorNodeWeight, 0, 100);
    const int32 EncounterWeight = Settings.bEnableGraveyardEncounter
        ? FMath::Clamp(Settings.EncounterNodeWeight, 0, 100)
        : 0;
    const int32 TotalWeight = TravelWeight + RumorWeight + EncounterWeight;
    FRandomStream Random(Seed);

    if (TotalWeight > 0)
    {
        for (FBoardNavigationNode& Node : Graph.Nodes)
        {
            if (Node.NodeID == Graph.Start || Node.bIsFinish)
            {
                continue;
            }

            const int32 Roll = Random.RandHelper(TotalWeight);
            if (Roll >= TravelWeight)
            {
                Node.NodeType = Roll < TravelWeight + RumorWeight
                    ? EBoardNodeType::Rumor
                    : EBoardNodeType::Graveyard;
            }
        }
    }

    for (const FBoardNodeTypeOverride& Override : Settings.NodeTypeOverrides)
    {
        if (Override.BoardSeed != Seed)
        {
            continue;
        }
        if (!Graph.Nodes.IsValidIndex(Override.NodeID) || Override.NodeID == Graph.Start || Override.NodeID == Graph.Finish)
        {
            UE_LOG(LogBoardNavigation, Warning, TEXT("Seed %d has no editable encounter node %d."), Seed, Override.NodeID);
            continue;
        }
        if (Override.NodeType == EBoardNodeType::Graveyard && !Settings.bEnableGraveyardEncounter)
        {
            continue;
        }

        Graph.Nodes[Override.NodeID].NodeType = Override.NodeType;
    }
}
}

ABoardNavigationGameMode::ABoardNavigationGameMode()
{
    static ConstructorHelpers::FClassFinder<APawn> BoardPawn(TEXT("/Game/TopDown/Blueprints/BP_TopDownCharacter"));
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
        else if (GetDefault<UBoardNavigationSettings>()->bRandomizeSeedOnNewRun)
        {
            FRandomStream Random;
            Random.GenerateNewSeed();
            int32 Seed = static_cast<int32>(Random.GetUnsignedInt() & MAX_int32);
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

    bDebug = GetDefault<UBoardNavigationSettings>()->bDrawConnections;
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
}

void ABoardNavigationController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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
    }
    StartAtCurrentNode();
}

void ABoardNavigationController::OnUnPossess()
{
    StopTravelAnimation();
    ActiveLink = nullptr;
    DismissRumor();
    Super::OnUnPossess();
}

void ABoardNavigationController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ABoardNavigationController::ClickArrow);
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
    bRefreshPending = false;
    DismissRumor();
    StopTravelAnimation();
    ActiveLink = nullptr;
    Graph = {};
    CurrentNode = INDEX_NONE;
    MovesCompleted = 0;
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
    const UBoardNavigationSettings& Settings = *GetDefault<UBoardNavigationSettings>();
    if (!Graph.Build(Snapshot, Settings))
    {
        UE_LOG(LogBoardNavigation, Error, TEXT("Seed %d could not produce a valid forward road graph."), Snapshot.Seed);
        Graph = {};
        return;
    }

    AssignNodeTypes(Graph, Settings, Snapshot.Seed);
    BoardSeed = Snapshot.Seed;
    UE_LOG(LogBoardNavigation, Display, TEXT("Seed %d: %d nodes, routes %d–%d moves (mean %.1f)."),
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
    if (bStarting)
    {
        CurrentNode = Graph.Start;
        const UBoardNavigationSettings& Settings = *GetDefault<UBoardNavigationSettings>();
        Resources = {FMath::Max(0, Settings.StartingBani), FMath::Max(0, Settings.StartingFood)};
        UBoardBiomeTravel* Travel = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
        if (const FBoardReturnState* Return = Travel->GetBoardReturn())
        {
            if (BoardSeed == Return->Seed && Graph.Nodes.IsValidIndex(Return->NodeID))
            {
                CurrentNode = Return->NodeID;
                MovesCompleted = Return->MovesCompleted;
                Resources = Return->Resources;
                BoardPawn->SetActorRotation(Return->PawnRotation);
            }
            else
            {
                UE_LOG(LogBoardNavigation, Error, TEXT("Could not restore node %d on board seed %d."), Return->NodeID, BoardSeed);
            }
            Travel->CompleteBoardReturn();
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
        OnNavigationReady.Broadcast(Node, BoardSeed);
    }
}

FBoardTravelTurn ABoardNavigationController::GetTravelTurn() const
{
    const UBoardNavigationSettings& Settings = *GetDefault<UBoardNavigationSettings>();
    const int32 TurnsPerDay = FMath::Max(1, Settings.TurnsPerDay);
    const int32 StartingDays = FMath::Max(1, Settings.StartingDays);
    FBoardTravelTurn Turn;
    Turn.MovesCompleted = MovesCompleted;
    if (MovesCompleted > 0)
    {
        Turn.TravelDay = (MovesCompleted - 1) / TurnsPerDay + 1;
        Turn.TurnOfDay = (MovesCompleted - 1) % TurnsPerDay + 1;
    }
    Turn.DaysRemaining = FMath::Max(0, StartingDays - MovesCompleted / TurnsPerDay);
    Turn.TurnsRemaining = Turn.DaysRemaining > 0 ? TurnsPerDay - MovesCompleted % TurnsPerDay : 0;
    return Turn;
}

void ABoardNavigationController::AdjustBoardResources(int32 BaniDelta, int32 FoodDelta)
{
    if (!IsNavigationReady() || bRunRestartPending || bBiomeTravelPending)
    {
        return;
    }

    const int32 NewBani = static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Resources.Bani) + BaniDelta, 0, MAX_int32));
    const int32 NewFood = static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Resources.Food) + FoodDelta, 0, MAX_int32));
    if (Resources.Bani != NewBani || Resources.Food != NewFood)
    {
        Resources = {NewBani, NewFood};
        OnBoardResourcesChanged.Broadcast(Resources);
    }
}

TArray<FBoardNavigationNode> ABoardNavigationController::GetAvailableDestinations() const
{
    TArray<FBoardNavigationNode> Destinations;
    if (!bBiomeTravelPending && !bRunRestartPending && !IsRumorOpen() && GetPawn()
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
    if (bNotifying || bBiomeTravelPending || bRunRestartPending || IsRumorOpen()
        || !GetPawn() || IsTravelling() || !Graph.Links.IsValidIndex(CurrentNode))
    {
        return false;
    }
    const FBoardRoadLink* Link = Graph.Links[CurrentNode].FindByPredicate(
        [NodeID](const FBoardRoadLink& Candidate) { return Candidate.Destination == NodeID; });
    if (!Link)
    {
        return false;
    }
    DistanceTravelled = 0.0;
    ActiveLink = Link;
    StartTravelAnimation();
    const FBoardNavigationNode Node = Graph.Nodes[NodeID];
    TGuardValue<bool> Notifying(bNotifying, true);
    OnNodeSelected.Broadcast(Node);
    return true;
}

void ABoardNavigationController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (bRefreshPending)
    {
        RefreshBoard();
    }
    if (IsTravelling())
    {
        TickTravel(DeltaSeconds);
    }
    if (bDebug)
    {
        DrawConnections();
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
    DistanceTravelled = FMath::Min(Length, DistanceTravelled + DeltaSeconds * FMath::Max(1.0f, Settings.TravelSpeed));
    const FVector Position = Path.At(DistanceTravelled);
    const FVector Tangent = Path.At(DistanceTravelled + 20.0) - Path.At(DistanceTravelled - 20.0);
    const FRotator Desired(0.0, Tangent.Rotation().Yaw, 0.0);
    BoardPawn->SetActorLocationAndRotation(Position + FVector(0, 0, PawnHeight),
        FMath::RInterpTo(BoardPawn->GetActorRotation(), Desired, DeltaSeconds, Settings.RotationInterpSpeed));

    if (DistanceTravelled >= Length)
    {
        CurrentNode = ActiveLink->Destination;
        ActiveLink = nullptr;
        StopTravelAnimation();
        ++MovesCompleted;
        const FBoardNavigationNode Arrived = Graph.Nodes[CurrentNode];
        const FBoardTravelTurn Turn = GetTravelTurn();
        bRunRestartPending = !Arrived.bIsFinish && Turn.DaysRemaining == 0;
        TGuardValue<bool> Notifying(bNotifying, true);
        OnPawnArrived.Broadcast(Arrived);
        OnTurnConsumed.Broadcast(Arrived, Turn);
        if (Arrived.bIsFinish)
        {
            OnFinishReached.Broadcast(Arrived);
        }
        else if (bRunRestartPending)
        {
            OnRunTimeExpired.Broadcast(Arrived, Turn);
            FTimerHandle RestartTimer;
            GetWorldTimerManager().SetTimer(RestartTimer, this, &ABoardNavigationController::RestartBoardRun, 1.5f);
        }
        else if (!bRefreshPending && IsValid(BoardPawn) && GetPawn() == BoardPawn)
        {
            if (Arrived.NodeType == EBoardNodeType::Graveyard)
            {
                UBoardBiomeTravel* Travel = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
                bBiomeTravelPending = Travel->EnterGraveyard(*GetWorld(),
                    {BoardSeed, CurrentNode, MovesCompleted, BoardPawn->GetActorRotation(), Resources});
            }
            else if (Arrived.NodeType == EBoardNodeType::Rumor)
            {
                ShowRumor(Arrived);
            }
        }
    }
}

void ABoardNavigationController::StartTravelAnimation()
{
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
    if (UAnimMontage* Montage = TravelMontage.Get())
    {
        if (UAnimInstance* Anim = GetPawnAnimInstance(GetPawn()))
        {
            Anim->Montage_Stop(WalkBlendTime, Montage);
        }
    }
    TravelMontage.Reset();
}

void ABoardNavigationController::RestartBoardRun()
{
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

void ABoardNavigationController::DismissRumor()
{
    if (UBoardRumorWidget* Widget = RumorWidget)
    {
        RumorWidget = nullptr;
        Widget->RemoveFromParent();
        SetBoardInputMode();
    }
}

void ABoardNavigationController::ClickArrow()
{
    SelectDestination(GetHoveredNode());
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
    return ProjectWorldLocationToScreen(Node.WorldPosition + FVector(0, 0, Height), Position);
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
            if (FMath::Abs(Offset.X) <= 16 * Scale && Offset.Y >= -22 * Scale && Offset.Y <= 20 * Scale && Distance < Best)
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
    bDebug = !bDebug;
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

void ABoardNavigationHUD::DrawHUD()
{
    Super::DrawHUD();
    const ABoardNavigationController* Navigation = Cast<ABoardNavigationController>(PlayerOwner);
    if (!Canvas || !Navigation)
    {
        return;
    }

    const float BaseScale = Navigation->GetArrowScale();
    float DebugY = 24;
    if (Navigation->IsNavigationReady())
    {
        const FBoardTravelTurn Turn = Navigation->GetTravelTurn();
        const FBoardResources Resources = Navigation->GetBoardResources();
        const FString Budget = FText::Format(
            NSLOCTEXT("BoardNavigation", "TimeBudget", "Days left {0}    Turns left {1}"),
            FText::AsNumber(Turn.DaysRemaining), FText::AsNumber(Turn.TurnsRemaining)).ToString();
        const FString Supplies = FText::Format(
            NSLOCTEXT("BoardNavigation", "Supplies", "Bani {0}    Food {1}"),
            FText::AsNumber(Resources.Bani), FText::AsNumber(Resources.Food)).ToString();

        UFont* Font = GEngine->GetMediumFont();
        const float TextScale = 2.0f * BaseScale;
        const float Padding = 12.0f * BaseScale;
        const float RowGap = 5.0f * BaseScale;
        constexpr float PanelX = 24.0f;
        constexpr float PanelY = 24.0f;
        float BudgetWidth, BudgetHeight, SuppliesWidth, SuppliesHeight;
        GetTextSize(Budget, BudgetWidth, BudgetHeight, Font, TextScale);
        GetTextSize(Supplies, SuppliesWidth, SuppliesHeight, Font, TextScale);
        const float PanelHeight = BudgetHeight + SuppliesHeight + RowGap + 2 * Padding;
        DrawRect(FLinearColor(0.022f, 0.030f, 0.037f, 0.92f), PanelX, PanelY,
            FMath::Max(BudgetWidth, SuppliesWidth) + 2 * Padding, PanelHeight);

        const float TextX = PanelX + Padding;
        const float TextY = PanelY + Padding;
        DrawText(Budget, FLinearColor::White, TextX, TextY, Font, TextScale);
        DrawText(Supplies, FLinearColor(1.0f, 0.91f, 0.73f), TextX,
            TextY + BudgetHeight + RowGap, Font, TextScale);
        DebugY = PanelY + PanelHeight + Padding;
        if (Navigation->bRunRestartPending)
        {
            DrawText(NSLOCTEXT("BoardNavigation", "TimeExpired", "Time is up. Restarting…").ToString(),
                FLinearColor(1.0f, 0.72f, 0.34f), PanelX, DebugY, Font, TextScale);
            DebugY += BudgetHeight + RowGap;
        }
    }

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

        FCanvasTextItem Label(Position - FVector2D(0, 32 * Scale), GetBoardNodeLabel(Node),
            GEngine->GetMediumFont(), FLinearColor::White);
        Label.Scale = FVector2D(Scale, Scale);
        Label.bCentreX = true;
        Label.bCentreY = true;
        Label.bOutlined = true;
        Label.OutlineColor = FLinearColor::Black;
        Canvas->DrawItem(Label);
    }

    if (Navigation->bDebug && Navigation->IsNavigationReady())
    {
        const FBoardNavigationGraph& Graph = Navigation->Graph;
        const FString Status = FString::Printf(TEXT("Seed %d | Turn %d | Node %d | Route moves %d to %d (mean %.1f)"),
            Navigation->GetBoardSeed(), Navigation->MovesCompleted, Navigation->CurrentNode,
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
