#pragma once

#include "CoreMinimal.h"
#include "BoardNavigationTypes.h"
#include "GraveyardBellSequence.h"
#include "GameFramework/GameModeBase.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "BoardBiomeTravel.generated.h"

class SWidget;
class UGameViewportClient;

struct FBoardReturnState
{
    int32 Seed;
    int32 NodeID;
    FRotator PawnRotation;
};

UCLASS()
class UBoardBiomeTravel : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:
    bool EnterGraveyard(UWorld& World, const FBoardReturnState& State);
    // Development-only entry point: keep the board return state, but select a specific visual layout.
    bool DebugEnterGraveyardLayout(UWorld& World, const FBoardReturnState& State, int32 Layout);
    void ReturnToBoard(UWorld& World);
    const FBoardReturnState* GetBoardReturn() const;
    void CompleteBoardReturn();
    int32 GetGraveyardSeed() const { return GraveyardSeed; }
    bool IsInGraveyard() const { return BoardState.IsSet() && !bReturning; }

    UFUNCTION(BlueprintPure, Category="Graveyard|Transition")
    bool IsTravelTransitionActive() const { return Stage != EStage::Idle; }
    UFUNCTION(BlueprintPure, Category="Graveyard|Transition")
    float GetTransitionOpenFraction() const { return OpenFraction; }
    UFUNCTION(BlueprintPure, Category="Graveyard|Transition")
    FText GetTransitionMessage() const { return TransitionMessage; }
    UFUNCTION(BlueprintPure, Category="Graveyard|Transition")
    bool IsDestinationReady() const { return bDestinationReady; }
    void DestinationReady(UWorld& World);
    virtual UWorld* GetWorld() const override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return !IsTemplate() && IsTravelTransitionActive(); }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UBoardBiomeTravel, STATGROUP_Tickables); }
    virtual void Deinitialize() override;

private:
    enum class EStage : uint8 { Idle, Settling, Closing, Covered, Loading, Holding, Opening };
    void BeginTransition(UWorld& World, FName Map, const FString& Options, const FText& Message);
    void HoldPlayer(UWorld& World);
    void ReleasePlayer();
    void RemoveOverlay();
    TOptional<FBoardReturnState> BoardState;
    int32 GraveyardSeed = 0;
    bool bReturning = false;
    EStage Stage = EStage::Idle;
    FName DestinationMap;
    FString DestinationOptions;
    FText TransitionMessage;
    TSharedPtr<SWidget> Overlay;
    TWeakObjectPtr<class UGameViewportClient> Viewport;
    TWeakObjectPtr<APlayerController> PausedPlayer;
    float OpenFraction = 1.f;
    double LastTickTime = 0, CloseAfter = 0, HoldUntil = 0;
    bool bDestinationReady = false;
};

UCLASS()
class AGraveyardTravelGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AGraveyardTravelGameMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

    UFUNCTION(BlueprintPure, Category="Graveyard")
    bool CanExitGraveyard() const { return !bBellPuzzleReady || BellSequence.bSolved; }
    void TryInteractWithLadder();
    void InteractWithBellPuzzle();
    void StrikeBellDirection(uint8 Direction);
    void LeaveBellMode();
    bool IsBellMode() const { return bBellMode; }
    FString GetBellPrompt() const;
    bool IsChurchMessageOpen() const { return bChurchMessageOpen; }
    FString GetChurchMessage() const;
    bool HasTutorialWalked() const { return bTutorialWalked; }
    bool HasTutorialLooked() const { return bTutorialLooked; }
    bool HasTutorialSprinted() const { return bTutorialSprinted; }

private:
    void PrepareEncounter();
    void PlayBiomeOneShot();
    void ResolveBellPeak(uint8 Direction);
    TWeakObjectPtr<class UAudioComponent> BiomeAmbience;
    TWeakObjectPtr<class UAudioComponent> BiomeRainLoop;
    FTimerHandle BiomeOneShotTimer;
    TWeakObjectPtr<class AGraveyardBellTowerBlockout> BellTower;
    TWeakObjectPtr<class ACameraActor> BellCamera;
    TWeakObjectPtr<class ACameraActor> GateRevealCamera;
    TWeakObjectPtr<class AStaticMeshActor> BellGate;
    TWeakObjectPtr<class AStaticMeshActor> BellGateRight;
    bool bGateOpening=false;
    float GateOpenElapsed=0.f;
    float GateLeafWidths[2]={175.f,175.f};
    float GateLeafBaseOffsets[2]={145.f,145.f};
    FVector GateLeafMeshCenters[2]={FVector::ZeroVector,FVector::ZeroVector};
    FTransform GateLeafTuning[2]={FTransform::Identity,FTransform::Identity};
    FTransform GateClosedTransforms[2]={FTransform::Identity,FTransform::Identity};
    FVector GateHingeLocations[2]={FVector::ZeroVector,FVector::ZeroVector};
    bool bGateUsesCapturedAssembly=false;
    FVector ExitGateLocation=FVector::ZeroVector;
    FRotator ExitGateRotation=FRotator::ZeroRotator;
    FRotator GateMeshRotation=FRotator::ZeroRotator;
    UPROPERTY() TObjectPtr<class USoundBase> BellHint;
    UPROPERTY() TObjectPtr<class USoundBase> WrongBellSound;
    UPROPERTY() TArray<TObjectPtr<class USoundBase>> BellNotes;
    FGraveyardBellSequence BellSequence;
    FVector CryptHintLocation=FVector::ZeroVector;
    FVector ChurchInteractionLocation=FVector::ZeroVector;
    bool bHasChurchInteraction=false;
    float ChurchInteractionRadius=400.f;
    bool bChurchMessageOpen=false;
    bool bBellPuzzleReady=false;
    bool bBellMode=false;
    FTimerHandle BellCompletionTimer;
    bool bClueHeard=false;
    FString BellFeedback;
    double BellFeedbackUntil=0.;
    bool bLadderClimbing=false;
    float LadderElapsed=0.f;
    enum class ELadderPhase : uint8 { Mount, Ascend, Dismount };
    ELadderPhase LadderPhase=ELadderPhase::Mount;
    bool bLadderDescending=false;
    float LadderPreviousCameraArmLength=0.f;
    bool bLadderPreviousCameraCollision=true;
    bool bLadderCameraAdjusted=false;
    bool bLadderPreviousOrientToMovement=false;
    FRotator LadderMeshRestRotation=FRotator::ZeroRotator;
    FVector LadderMeshRestLocation=FVector::ZeroVector;
    TSubclassOf<class UAnimInstance> LadderAnimClass;
    TWeakObjectPtr<class ACameraActor> LadderSideCamera;
    UPROPERTY(Transient) TObjectPtr<class UAnimSequence> LadderEnterAnimation;
    UPROPERTY(Transient) TObjectPtr<class UAnimSequence> LadderLoopAnimation;
    UPROPERTY(Transient) TObjectPtr<class UAnimSequence> LadderExitAnimation;
    FVector LadderStart=FVector::ZeroVector;
    FVector LadderClimbEnd=FVector::ZeroVector;
    FVector LadderEnd=FVector::ZeroVector;
    bool bEncounterGenerated=false;
    bool bTutorialControlsActive=false;
    bool bTutorialWalked=false;
    bool bTutorialLooked=false;
    bool bTutorialSprinted=false;
    FVector TutorialLastLocation=FVector::ZeroVector;
    FVector TutorialStartLocation=FVector::ZeroVector;
    FRotator TutorialStartRotation=FRotator::ZeroRotator;
    double EntranceReadyDeadline=0;

    UFUNCTION()
    void OnExitEntered(AActor* Trigger, AActor* OtherActor);
};
