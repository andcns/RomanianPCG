#pragma once

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "Styling/SlateTypes.h"
#include "MainMenu.generated.h"

UCLASS()
class UMainMenuWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UMainMenuWidget(const FObjectInitializer& Initializer);
    TSharedPtr<SWidget> GetInitialFocusWidget() const { return FirstAction; }
    TSharedPtr<SWidget> GetCreditsFocusWidget() const { return FirstCreditsAction; }
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
    UFUNCTION(BlueprintCallable, Category="Main Menu|Credits")
    void OpenCredits();
    UFUNCTION(BlueprintCallable, Category="Main Menu|Credits")
    void CloseCredits();
    UFUNCTION(BlueprintCallable, Category="Main Menu|Settings")
    void OpenSettings();
    UFUNCTION(BlueprintCallable, Category="Main Menu|Settings")
    void CloseSettings(bool bApply);
    UFUNCTION(BlueprintCallable, Category="Main Menu|Settings")
    void CycleDisplayMode();
    UFUNCTION(BlueprintCallable, Category="Main Menu|Settings")
    void CycleQuality();
    UFUNCTION(BlueprintCallable, Category="Main Menu|Settings")
    void CycleFrameLimit();
    UFUNCTION(BlueprintPure, Category="Main Menu|Settings")
    bool IsSettingsOpen() const { return bSettingsOpen; }
    UFUNCTION(BlueprintPure, Category="Main Menu|Settings")
    FText GetSettingsSummary() const;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
    bool CanChoose() const;
    FText DisplayModeText() const;
    FText QualityText() const;
    FText FrameLimitText() const;
    // Draft settings are committed only by Apply; Back/Escape discards them.
    bool bSettingsOpen = false;
    bool bCreditsOpen = false;
    bool bShowTutorialRequired = false;
    int32 PendingDisplayMode = 0;
    int32 PendingQuality = 2;
    float PendingFrameLimit = 60.f;
    FButtonStyle PrimaryStyle, SecondaryStyle;
    FSlateBrush SecondaryNormalBrush, SecondaryHoverBrush, SecondaryPressedBrush;
    FSlateBrush PatternBrush;
    TSharedPtr<SWidget> FirstAction, FirstSettingsAction, FirstCreditsAction;
    UPROPERTY()
    TObjectPtr<class UTexture2D> PatternTexture;
};

UCLASS()
class AMainMenuController : public APlayerController
{
    GENERATED_BODY()
public:
    AMainMenuController();
    UFUNCTION(BlueprintCallable, Category="Main Menu")
    void StartNewRun();
    UFUNCTION(BlueprintCallable, Category="Main Menu")
    void StartTutorial();
    UFUNCTION(BlueprintPure, Category="Main Menu")
    bool IsTutorialAvailable() const;
    bool HasCompletedTutorial() const;
    UFUNCTION(BlueprintCallable, Category="Main Menu")
    void QuitToDesktop();
    UFUNCTION(BlueprintCallable, Category="Main Menu")
    void PlayStudioIntro();
    UFUNCTION(BlueprintPure, Category="Main Menu")
    bool IsStartingRun() const { return bStartingRun; }
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void StartJourney(int32 Seed);
    bool bStartingRun = false;
    UPROPERTY()
    TSubclassOf<UMainMenuWidget> MenuWidgetClass;
    UPROPERTY(Transient)
    TObjectPtr<UMainMenuWidget> Menu;
};

UCLASS()
class AMainMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AMainMenuGameMode();
protected:
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* Player) override;
    virtual void InitializeHUDForPlayer_Implementation(APlayerController* Player) override;
};
