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
    void SetDestinationDay(int32 Day);
    void SetCaptionOnly() { bCaptionOnly = true; }
    void SetCaptionOpacity(float Value);
    // Direct Slate content lets the same iris survive map travel in the game viewport.
    static TSharedRef<SWidget> MakeOverlay(TAttribute<float> Open, TAttribute<FText> Message);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    float OpenFraction = 1.f;
    FText DestinationTime;
    TSharedPtr<SWidget> Iris;
    bool bCaptionOnly = false;
    float CaptionOpacity = 0.f;
};

// World ownership prevents a pending lighting update from surviving map travel.
UCLASS()
class UBoardVisualTransition : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    UBoardVisualTransition();
    virtual ~UBoardVisualTransition();
    UFUNCTION(BlueprintCallable, Category="Presentation")
    void Request(const FBoardTravelTurn& Conditions, bool bBoard);
    // Turn UI supplies the only clock, including fast-forward.
    void BeginCoordinatedTurn(const FBoardTravelTurn& Conditions);
    void SetCoordinatedProgress(float Progress);
    void CancelForTravel();
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return Super::IsTickable() && Stage != EStage::Idle; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UBoardVisualTransition, STATGROUP_Tickables); }
    virtual void Deinitialize() override;
    UFUNCTION(BlueprintPure, Category="Presentation")
    bool IsTransitionActive() const { return Stage != EStage::Idle; }
    UFUNCTION(BlueprintPure, Category="Presentation")
    float GetOpenFraction() const { return 1.f; } // Time changes never cover the screen.
    UFUNCTION(BlueprintPure, Category="Presentation")
    float GetBlendProgress() const { return BlendProgress; }
    UFUNCTION(BlueprintPure, Category="Presentation")
    float GetCaptionOpacity() const { return CaptionOpacity; }
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override
    { return Type == EWorldType::Game || Type == EWorldType::PIE; }
private:
    enum class EStage : uint8 { Idle, Settling, Blending };
    void ApplyPending();
    void PausePlayer();
    void ResumePlayer();
    EStage Stage = EStage::Idle;
    FBoardTravelTurn Pending;
    FString AppliedKey, PendingKey;
    bool bHasApplied = false, bPendingBoard = false;
    bool bCoordinated = false;
    float BlendProgress = 1.f, CaptionOpacity = 0.f;
    double BlendAfter = 0, BlendStarted = 0;
    TSharedPtr<struct FBoardLightingBlend> Blend;
    TWeakObjectPtr<APlayerController> PausedPlayer;
    UPROPERTY(Transient)
    TObjectPtr<UBoardIrisWidget> Widget;
};
