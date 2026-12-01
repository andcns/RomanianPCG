#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "GameFramework/PlayerController.h"
#include "BoardPauseMenu.generated.h"

class SWidget;
class SButton;
class UBoardAudioSettings;

UCLASS()
class UBoardPauseMenu : public UUserWidget
{
    GENERATED_BODY()
public:
    UBoardPauseMenu(const FObjectInitializer& Initializer);
    static void Show(APlayerController* Player);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
private:
    void ClosePause();
    void ReturnToMenu();
    bool bSettings=false;
    FButtonStyle ButtonStyle;
    TSharedPtr<SWidget> ResumeFocus;
};

UCLASS()
class AGraveyardPauseController : public APlayerController
{
    GENERATED_BODY()
protected:
    virtual void SetupInputComponent() override;
private:
    void OpenPause();
    void InteractWithGraveyard();
    void ClimbGraveyardLadder();
    void BellForward();
    void BellBack();
    void BellLeft();
    void BellRight();
};