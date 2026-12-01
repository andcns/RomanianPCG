#pragma once

#include "BoardNavigationGraph.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "BoardNavigationController.generated.h"

class UAudioComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UAnimMontage;
class UAnimSequence;
class UBoardRumorWidget;
class UBoardDecisionWidget;
class UBoardTurnResolutionWidget;
class UBoardInventoryWidget;
class UBoardTutorialWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBoardNavigationReady, FBoardNavigationNode, StartNode, int32, Seed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBoardNodeEvent, FBoardNavigationNode, Node);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBoardTurnConsumed, FBoardNavigationNode, Node, FBoardTravelTurn, Turn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBoardResourcesChanged, FBoardResources, Resources);

UCLASS()
class ABoardNavigationController : public APlayerController
{
    GENERATED_BODY()

public:
    ABoardNavigationController();
    void OpenPauseMenu();

    UPROPERTY(BlueprintAssignable, Category="Board Navigation")
    FBoardNavigationReady OnNavigationReady;

    UPROPERTY(BlueprintAssignable, Category="Board Navigation")
    FBoardNodeEvent OnNodeSelected;

    UPROPERTY(BlueprintAssignable, Category="Board Navigation")
    FBoardNodeEvent OnPawnArrived;

    UPROPERTY(BlueprintAssignable, Category="Board Navigation")
    FBoardTurnConsumed OnTurnConsumed;

    UPROPERTY(BlueprintAssignable, Category="Board Navigation")
    FBoardTurnConsumed OnRunTimeExpired;

    UPROPERTY(BlueprintAssignable, Category="Board Navigation|Resources")
    FBoardResourcesChanged OnBoardResourcesChanged;

    UPROPERTY(BlueprintAssignable, Category="Board Navigation")
    FBoardNodeEvent OnFinishReached;

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    bool IsNavigationReady() const { return Graph.Nodes.IsValidIndex(CurrentNode); }

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    bool IsTravelling() const { return ActiveLink != nullptr; }

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    int32 GetCurrentNodeID() const { return CurrentNode; }

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    int32 GetBoardSeed() const { return BoardSeed; }

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    FBoardTravelTurn GetTravelTurn() const;

    UFUNCTION(BlueprintPure, Category="Board Navigation|Resources")
    FBoardResources GetBoardResources() const;

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    FBoardRunState GetRunState() const;
    // Native presentation reads without copying histories, assignments and weather arrays.
    const FBoardRunState& GetRunStateView() const;

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    int32 GetDestinationCost(int32 NodeID) const;
    UFUNCTION(BlueprintPure, Category="Board Navigation|Food")
    FBoardMoveQuote GetDestinationMoveQuote(int32 NodeID) const;

    // Camera-only controls. They never move the pawn or commit gameplay.
    UFUNCTION(BlueprintCallable, Category="Board Camera")
    void PanBoardCamera(FVector2D Direction, float DeltaSeconds);
    UFUNCTION(BlueprintCallable, Category="Board Camera")
    void OrbitBoardCamera(FVector2D Degrees);
    UFUNCTION(BlueprintCallable, Category="Board Camera")
    void ZoomBoardCamera(float Steps);
    UFUNCTION(BlueprintCallable, Category="Board Camera")
    void ResetBoardCamera();
    UFUNCTION(BlueprintPure, Category="Board Camera")
    FVector2D GetBoardCameraOffset() const { return CameraPan; }
    UFUNCTION(BlueprintPure, Category="Board Camera")
    float GetBoardCameraZoom() const { return CameraZoom; }

    UFUNCTION(BlueprintCallable, Category="Board Navigation")
    void ReplayRun(int32 Seed);

    UFUNCTION(BlueprintCallable, Category="Board Navigation")
    void NewRun();

    UFUNCTION(BlueprintCallable, Category="Board Navigation|Resources")
    void AdjustBoardResources(int32 BaniDelta, int32 FoodDelta);

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    TArray<FBoardNavigationNode> GetNavigationNodes() const { return Graph.Nodes; }

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    TArray<FBoardNavigationNode> GetAvailableDestinations() const;

    UFUNCTION(BlueprintCallable, Category="Board Navigation")
    bool SelectDestination(int32 NodeID);

    UFUNCTION(BlueprintPure, Category="Board UI")
    bool IsTurnResolving() const { return ResolutionWidget != nullptr; }
    UFUNCTION(BlueprintPure, Category="Board UI")
    float GetTurnResolutionProgress() const { return ResolutionProgress; }
    UFUNCTION(BlueprintCallable, Category="Board UI")
    void FastForwardTurnResolution();

    UFUNCTION(BlueprintPure, Category="Board Navigation")
    TArray<int32> GetOutgoingNodeIDs(int32 NodeID) const;
    int32 GetGuidedTutorialDestination() const;

    UFUNCTION(BlueprintPure, Category="Board Navigation|Rumor")
    bool IsRumorOpen() const { return RumorWidget != nullptr; }

    UFUNCTION(BlueprintCallable, Category="Board Navigation|Rumor")
    void DismissRumor();

    UFUNCTION(BlueprintPure, Category="Board Navigation|Rumor")
    bool CanPayRumor() const;
    UFUNCTION(BlueprintCallable, Category="Board Navigation|Rumor")
    bool ResolveRumor(bool bPay);
    // Development console only. No player control or normal recovery event is added.
    UFUNCTION(Exec)
    void BoardGrantDay();
    // PIE/Development console shortcut for testing Graveyard puzzles from any idle board node.
    UFUNCTION(Exec)
    void BoardGraveyard();
    // Console: BoardGraveyardLayout 0..7 (development builds only).
    UFUNCTION(Exec)
    void BoardGraveyardLayout(int32 Layout);
    UFUNCTION(BlueprintPure, Category="Board UI")
    FString GetJourneyReport() const;
    UFUNCTION(BlueprintPure, Category="Board UI")
    FString GetDestinationDescription(int32 NodeID) const;
    UFUNCTION(BlueprintPure, Category="Board UI")
    TArray<FBoardNodeFloater> GetUpcomingNodeFloaters() const;
    UFUNCTION(BlueprintPure, Category="Board UI")
    bool IsRecoveryOpen() const;
    UFUNCTION(BlueprintPure, Category="Board UI")
    bool CanAcceptRecovery() const;
    UFUNCTION(BlueprintCallable, Category="Board UI")
    bool ResolveRecovery(bool bAccept);
    UFUNCTION(BlueprintCallable, Category="Board UI")
    void DismissJourneyReport();
    void ReplayFromJourneyReport();
    void ReturnToMainMenuFromReport();
    UFUNCTION(Exec)
    void BoardNavDebug();
    UFUNCTION(BlueprintCallable, Category="Board Navigation|Shop")
    bool PurchaseVillagerItem(EBoardItem Item, EBoardItem ItemToReplace = EBoardItem::None);
    UFUNCTION(BlueprintCallable, Category="Board Navigation|Debug")
    void DebugUnlockInventory();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void OnPossess(APawn* Pawn) override;
    virtual void OnUnPossess() override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual void SetupInputComponent() override;

private:
    friend class ABoardNavigationHUD;

public:
    // Presentation pause preserves the committed road, payment, and distance travelled.
    void SetTimeTransitionPaused(bool bPaused);
    UFUNCTION(BlueprintPure, Category="Board Navigation")
    bool IsTimeTransitionPaused() const { return bTimeTransitionPaused; }

private:

    UFUNCTION()
    void RefreshBoard();

    void StartAtCurrentNode();
    void RefreshBlockedRoadSigns();
    void ClearBlockedRoadSigns();
    void EnableBridgeDeckQueries();
    float BridgeAdjustedPawnZ(const FVector& RoadPosition, float DeltaSeconds) const;
    void SetBoardInputMode();
    void BeginTutorialIfNeeded();
public:
    bool IsBackpackExerciseDone() const;
    void ResetBackpackExercise();
    bool IsCameraExerciseDone() const { return bTutorialPanned && bTutorialZoomed; }
    bool IsJournalExerciseDone() const;
    bool IsTutorialInnInfoRequired() const;
    bool IsTutorialInnItemRequired() const;
private:
    void ShowTutorialIntro(int32 Page);
    void ShowJournalLesson();
    bool ShowNodeTutorial(const FBoardNavigationNode& Node);
    void FinishTutorialIfReady();
    void PresentRecoveryDecision();
    void ShowDecision(bool bJourney);
    void RemoveDecision();
    void SetFeedback(const FString& Text);
    void ShowRumor(const FBoardNavigationNode& Node);
    void ClickArrow();
    int32 GetHoveredNode() const;
    bool ProjectArrow(const FBoardNavigationNode& Node, FVector2D& Position) const;
    float GetArrowScale() const;
    void TickTravel(float DeltaSeconds);
    void StartTravelAnimation();
    void StopTravelAnimation();
    void RestartBoardRun();
    void ReplayCurrentRun();
    void ApplyRunConditions();
    void TickTurnResolution(float DeltaSeconds);
    void CancelTurnResolution();
    void DrawConnections() const;
    bool CanControlBoardCamera() const;
    void TickBoardCamera(float DeltaSeconds);
    void ZoomCameraIn() { ZoomBoardCamera(1.f); }
    void ZoomCameraOut() { ZoomBoardCamera(-1.f); }
    bool bCameraInitialized = false;
    bool bTutorialPanned = false;
    bool bTutorialZoomed = false;
    FVector2D CameraPan = FVector2D::ZeroVector;
    FVector2D CameraPanSmoothed = FVector2D::ZeroVector;
    FVector2D CameraOrbit = FVector2D::ZeroVector;
    float CameraZoom = 1.f;
    float CameraHomeLength = 1.f;
    FRotator CameraHomeRotation = FRotator::ZeroRotator;
    FVector CameraHomeOffset = FVector::ZeroVector;

    UPROPERTY(Transient)
    TObjectPtr<UBoardInventoryWidget> InventoryWidget;

    UPROPERTY(Transient)
    TObjectPtr<UBoardTutorialWidget> TutorialWidget;

    UPROPERTY(Transient)
    TObjectPtr<UBoardRumorWidget> RumorWidget;

    UPROPERTY(Transient)
    TObjectPtr<UBoardDecisionWidget> DecisionWidget;
    UPROPERTY(Transient)
    TObjectPtr<UBoardTurnResolutionWidget> ResolutionWidget;
    FBoardRunState PresentedArrival;
    float ResolutionProgress=0.f;
    bool bFastResolution=false;
    bool bFastTravel=false;
    float FastResolutionRate=0.f;
    bool bPlayedTimeSfx=false;
    bool bPlayedFoodSfx=false;
    bool bPlayedBaniSfx=false;
    bool bPlayedRoosterSfx=false;
    bool bPlayRoosterOnArrival=false;
    int32 ResolutionBaniDelta=0;
    int32 ResolutionFoodDelta=0;
    int32 AmbienceDay=INDEX_NONE;
    bool bAmbienceNight=false;
    TWeakObjectPtr<UAudioComponent> AmbiencePrimary;
    TWeakObjectPtr<UAudioComponent> AmbienceSecondary;
    TWeakObjectPtr<UAudioComponent> RainLoop;
    TWeakObjectPtr<UAudioComponent> ArrivalSfx;
    TWeakObjectPtr<UAudioComponent> InnAmbience;
    void UpdateAmbience();
    void StopAmbience();
    bool bJourneyDecision = false;
    bool bReportPresented = false;
    bool bOutcomeReactionStarted = false;
    bool bRefreshing = false;
    bool bRecoveryDecisionPending = false;
    FString FeedbackText;
    double FeedbackUntil = 0;

    UPROPERTY()
    TObjectPtr<UAnimSequence> WalkAnimation;

    // Cook-visible dependency for closure markers on blocked board roads.
    UPROPERTY()
    TObjectPtr<UStaticMesh> RoadClosureSignMesh;

    TWeakObjectPtr<UAnimMontage> TravelMontage;
    TWeakObjectPtr<UAudioComponent> TravelFootsteps;
    TWeakObjectPtr<AActor> Board;
    FScriptDelegate BoardGenerated;
    FBoardNavigationGraph Graph;
    FBoardRoadSnapshot RoadSnapshot;
    TArray<TWeakObjectPtr<AActor>> BlockedRoadSigns;
    mutable TArray<TWeakObjectPtr<UStaticMeshComponent>> BridgeDeckComponents;
    TSet<FIntPoint> MarkedBlockedRoadLinks;
    const FBoardRoadLink* ActiveLink = nullptr;
    double DistanceTravelled = 0.0;
    double PawnHeight = 0.0;
    int32 CurrentNode = INDEX_NONE;
    int32 BoardSeed = 0;
    int32 CommittedMoveCost = 0;
    int32 CommittedFoodCost = 0;
    int32 HoveredSfxNode=INDEX_NONE;
    bool bDebug = false;
    bool bNotifying = false;
    bool bRefreshPending = false;
    bool bRestoringBoardSeed = false;
    bool bBiomeTravelPending = false;
    bool bRunRestartPending = false;
    bool bTimeTransitionPaused = false;
};

UCLASS()
class ABoardNavigationHUD : public AHUD
{
    GENERATED_BODY()
public:
    ABoardNavigationHUD();

protected:
    UPROPERTY() TObjectPtr<UTexture2D> ParchmentPanels;
    UPROPERTY() TObjectPtr<UFont> HudDisplayFont;
    UPROPERTY() TObjectPtr<UTexture2D> WeatherSunIcon;
    UPROPERTY() TObjectPtr<UTexture2D> WeatherRainIcon;
    UPROPERTY() TObjectPtr<UTexture2D> WeatherFogIcon;
    UPROPERTY() TObjectPtr<UTexture2D> CompassIcon;
    EBoardWeather PreviousWeather=EBoardWeather::Clear;
    EBoardWeather TargetWeather=EBoardWeather::Clear;
    double WeatherChangeStarted=0.;
    bool bWeatherSeen=false;
    void DrawParchment(FVector2D Position,FVector2D Size,float Corner=24.f);
    void DrawWeatherWheel(EBoardWeather Weather,float Scale);
    void DrawCompass(float Scale);
    virtual void DrawHUD() override;
    // A HUD belongs to one world; the weak marker cannot retain a travelled-out map.
    TWeakObjectPtr<class ATriggerBox> GraveyardExit;
    float DrawRunPanels(const FBoardRunState& State, const FBoardTravelTurn& Turn, float Scale);
    void DrawUpcomingNodeFloaters(const ABoardNavigationController& Navigation, float Scale,
        float PanelsBottom, const TArray<FBox2D>& DetailedCards);
};

UCLASS()
class ABoardNavigationGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ABoardNavigationGameMode();
    virtual void StartPlay() override;
};
