#include "BoardPauseMenu.h"
#include "BoardNavigationController.h"
#include "Components/InputComponent.h"
#include "BoardAudioSettings.h"
#include "BoardNavigationSettings.h"
#include "BoardBiomeTravel.h"
#include "BoardParchmentStyle.h"
#include "BoardSfxBank.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

UBoardPauseMenu::UBoardPauseMenu(const FObjectInitializer& Initializer):Super(Initializer)
{
    SetIsFocusable(true);
}
void UBoardPauseMenu::Show(APlayerController* Player)
{
    if(!Player || !Player->IsLocalController() || UGameplayStatics::IsGamePaused(Player)) return;
    if(const UGameInstance* Game=Player->GetGameInstance())
        if(const UBoardBiomeTravel* Travel=Game->GetSubsystem<UBoardBiomeTravel>())
            if(Travel->IsTravelTransitionActive()) return;
    UBoardPauseMenu* Menu=CreateWidget<UBoardPauseMenu>(Player);
    if(!Menu) return;
    Menu->AddToViewport(200);
    UGameplayStatics::SetGamePaused(Player,true);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(Menu->ResumeFocus);
    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Player->SetInputMode(Input);
    Player->bShowMouseCursor=true;
    Menu->SetKeyboardFocus();
}
TSharedRef<SWidget> UBoardPauseMenu::RebuildWidget()
{
    ButtonStyle=BoardParchmentStyle::Button();
    const FSlateColor BrightButtonText(FLinearColor(.98f,.94f,.82f));
    ButtonStyle.SetNormalForeground(BrightButtonText);
    ButtonStyle.SetHoveredForeground(BrightButtonText);
    ButtonStyle.SetPressedForeground(BrightButtonText);
    const auto Button=[this](const FText& Label,TFunction<void()> Action)->TSharedRef<SButton>
    {
        return SNew(SButton).ButtonStyle(&ButtonStyle).HAlign(HAlign_Center).VAlign(VAlign_Center)
            .OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));})
            .OnClicked_Lambda([this,Action](){UBoardSfxBank::Play(this,TEXT("UIAccept"));Action();return FReply::Handled();})
            [SNew(STextBlock).Text(Label).Font(BoardParchmentStyle::Font(25,true))
            .ColorAndOpacity(FSlateColor::UseForeground())];
    };
    const auto Row=[](TSharedRef<SWidget> Widget)->TSharedRef<SWidget>
    {return SNew(SBox).WidthOverride(360).HeightOverride(60)[Widget];};
    const auto SliderRow=[this](const TCHAR* Name,EBoardAudioCategory Category)->TSharedRef<SWidget>
    {
        UBoardAudioSettings* Audio=GetGameInstance()->GetSubsystem<UBoardAudioSettings>();
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,6)
            [SNew(STextBlock).Text_Lambda([Audio,Name,Category]()
                {return FText::FromString(FString::Printf(TEXT("%s  %d%%"),Name,FMath::RoundToInt(Audio->GetVolume(Category)*100.f)));})
             .Font(BoardParchmentStyle::Font(21)).ColorAndOpacity(BoardParchmentStyle::Ink())]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,16)
            [SNew(SSlider).Value_Lambda([Audio,Category](){return Audio->GetVolume(Category);})
             .SliderBarColor(FLinearColor(.48f,.32f,.19f))
             .SliderHandleColor(FLinearColor(.22f,.14f,.08f))
             .OnValueChanged_Lambda([Audio,Category](float Value){Audio->SetVolume(Category,Value);})];
    };
    const auto PanSensitivityRow=[]()->TSharedRef<SWidget>
    {
        UBoardNavigationSettings* Settings=GetMutableDefault<UBoardNavigationSettings>();
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,6)
            [SNew(STextBlock).Text_Lambda([Settings](){return FText::FromString(FString::Printf(
                TEXT("Camera pan sensitivity  %d%%"),FMath::RoundToInt(Settings->CameraPanSensitivity*100.f)));})
                .Font(BoardParchmentStyle::Font(21)).ColorAndOpacity(BoardParchmentStyle::Ink())]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,16)
            [SNew(SSlider).Value_Lambda([Settings](){return (Settings->CameraPanSensitivity-.5f)/1.5f;})
                .SliderBarColor(FLinearColor(.48f,.32f,.19f))
                .SliderHandleColor(FLinearColor(.22f,.14f,.08f))
                .OnValueChanged_Lambda([Settings](float Value)
                {
                    Settings->CameraPanSensitivity=.5f+1.5f*FMath::Clamp(Value,0.f,1.f);
                    Settings->SaveConfig();
                })];
    };
    ResumeFocus=Button(FText::FromString(TEXT("Resume Journey")),[this](){ClosePause();});
    const FSlateBrush* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.012f,0.018f,0.016f,.78f))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
         [SNew(SBox).WidthOverride(600).HeightOverride(650)
          [SNew(SBoardPixelPanel).BorderImage(&BoardParchmentStyle::PixelPanelFill())
           .BorderBackgroundColor(FLinearColor::White).Padding(FMargin(55,55))
           [SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,28)
            [SNew(STextBlock).Text_Lambda([this](){return bSettings?FText::FromString(TEXT("Settings")):FText::FromString(TEXT("Journey Paused"));})
             .Font(BoardParchmentStyle::TitleFont(37)).ColorAndOpacity(BoardParchmentStyle::Ink())]
            +SVerticalBox::Slot().FillHeight(1)
            [SNew(SWidgetSwitcher).WidgetIndex_Lambda([this](){return bSettings?1:0;})
             +SWidgetSwitcher::Slot()
             [SNew(SVerticalBox)
              +SVerticalBox::Slot().AutoHeight().Padding(0,6)[Row(ResumeFocus.ToSharedRef())]
              +SVerticalBox::Slot().AutoHeight().Padding(0,6)[Row(Button(FText::FromString(TEXT("Settings")),[this](){bSettings=true;}))]
              +SVerticalBox::Slot().AutoHeight().Padding(0,6)[Row(Button(FText::FromString(TEXT("Main Menu")),[this](){ReturnToMenu();}))]]
             +SWidgetSwitcher::Slot()
             [SNew(SVerticalBox)
              +SVerticalBox::Slot().AutoHeight()[SliderRow(TEXT("Sound Effects"),EBoardAudioCategory::Sfx)]
              +SVerticalBox::Slot().AutoHeight()[SliderRow(TEXT("Music"),EBoardAudioCategory::Music)]
              +SVerticalBox::Slot().AutoHeight()[SliderRow(TEXT("Ambience"),EBoardAudioCategory::Ambience)]
              +SVerticalBox::Slot().AutoHeight()[PanSensitivityRow()]
              +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)[Row(Button(FText::FromString(TEXT("Back")),[this](){bSettings=false;}))]]]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,16,0,0)
            [SNew(STextBlock).Text(FText::FromString(TEXT("ESC  -  Back / Resume")))
             .Font(BoardParchmentStyle::Font(17)).ColorAndOpacity(BoardParchmentStyle::Ink())]
           ]]]];
}
void UBoardPauseMenu::ClosePause()
{
    if(APlayerController* Player=GetOwningPlayer())
    {
        UGameplayStatics::SetGamePaused(Player,false);
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Player->SetInputMode(Mode);
        Player->bShowMouseCursor=Player->IsA(ABoardNavigationController::StaticClass());
    }
    RemoveFromParent();
}
void UBoardPauseMenu::ReturnToMenu()
{
    APlayerController* Player=GetOwningPlayer();
    if(!Player) return;
    UGameplayStatics::SetGamePaused(Player,false);
    if(UGameInstance* Game=Player->GetGameInstance())
        if(UBoardBiomeTravel* Travel=Game->GetSubsystem<UBoardBiomeTravel>())
            if(Travel->IsInGraveyard()) Travel->CompleteBoardReturn();
    RemoveFromParent();
    UGameplayStatics::OpenLevel(Player,TEXT("/Game/RomanianPCG/Maps/LVL_MainMenu"));
}
FReply UBoardPauseMenu::NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if(Event.GetKey()==EKeys::Escape)
    {
        if(bSettings) bSettings=false;
        else ClosePause();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry,Event);
}
void UBoardPauseMenu::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    ResumeFocus.Reset();
}
void AGraveyardPauseController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&AGraveyardPauseController::OpenPause);
    InputComponent->BindKey(EKeys::E,IE_Pressed,this,&AGraveyardPauseController::InteractWithGraveyard);
    InputComponent->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AGraveyardPauseController::ClimbGraveyardLadder);
    InputComponent->BindKey(EKeys::Up,IE_Pressed,this,&AGraveyardPauseController::BellForward);
    InputComponent->BindKey(EKeys::Down,IE_Pressed,this,&AGraveyardPauseController::BellBack);
    InputComponent->BindKey(EKeys::Left,IE_Pressed,this,&AGraveyardPauseController::BellLeft);
    InputComponent->BindKey(EKeys::Right,IE_Pressed,this,&AGraveyardPauseController::BellRight);
}
void AGraveyardPauseController::OpenPause()
{
    if(AGraveyardTravelGameMode* Grave=GetWorld() ? GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>() : nullptr)
        if(Grave->IsBellMode()) { Grave->LeaveBellMode(); return; }
    UBoardPauseMenu::Show(this);
}
void AGraveyardPauseController::InteractWithGraveyard()
{
    if(AGraveyardTravelGameMode* Grave=GetWorld() ? GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>() : nullptr)
    {
        Grave->InteractWithBellPuzzle();
    }
}
void AGraveyardPauseController::ClimbGraveyardLadder()
{
    if(auto* Grave=GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>())
        if(!Grave->IsBellMode()) Grave->TryInteractWithLadder();
}
void AGraveyardPauseController::BellForward(){if(auto* Grave=GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>()) Grave->StrikeBellDirection(0);}
void AGraveyardPauseController::BellBack(){if(auto* Grave=GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>()) Grave->StrikeBellDirection(1);}
void AGraveyardPauseController::BellLeft(){if(auto* Grave=GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>()) Grave->StrikeBellDirection(2);}
void AGraveyardPauseController::BellRight(){if(auto* Grave=GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>()) Grave->StrikeBellDirection(3);}
