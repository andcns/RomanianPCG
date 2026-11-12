#pragma once

#include "BoardNavigationTypes.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/WorldSubsystem.h"
#include "BoardVisualTransition.generated.h"

// Asset-free reusable black iris. It has no input or gameplay responsibilities.
UCLASS()
class UBoardIrisWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetOpenFraction(float Value);
    void SetDestinationPhase(EBoardTimePhase Phase);
    // Direct Slate content lets the same iris survive map travel in the game viewport.
    static TSharedRef<SWidget> MakeOverlay(TAttribute<float> Open, TAttribute<FText> Message);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    float OpenFraction = 1.f;
    FText DestinationTime;
    TSharedPtr<SWidget> Iris;
};

// World ownership prevents a pending lighting update from surviving map travel.
UCLASS()
class UBoardVisualTransition : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Presentation")
    void Request(const FBoardTravelTurn& Conditions, bool bBoard);
    void CancelForTravel();
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return Super::IsTickable() && Stage != EStage::Idle; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UBoardVisualTransition, STATGROUP_Tickables); }
    virtual void Deinitialize() override;
    UFUNCTION(BlueprintPure, Category="Presentation")
    bool IsTransitionActive() const { return Stage != EStage::Idle; }
    UFUNCTION(BlueprintPure, Category="Presentation")
    float GetOpenFraction() const { return OpenFraction; }
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override
    { return Type == EWorldType::Game || Type == EWorldType::PIE; }
private:
    enum class EStage : uint8 { Idle, Settling, Closing, Covered, Holding, Opening };
    void ApplyPending();
    void PausePlayer();
    void ResumePlayer();
    EStage Stage = EStage::Idle;
    FBoardTravelTurn Pending;
    FString AppliedKey, PendingKey;
    bool bHasApplied = false, bPendingBoard = false;
    float OpenFraction = 1.f;
    double LastTickTime = 0, HoldUntil = 0, CloseAfter = 0;
    TWeakObjectPtr<APlayerController> PausedPlayer;
    UPROPERTY(Transient)
    TObjectPtr<UBoardIrisWidget> Widget;
};
