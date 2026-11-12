#include "MainMenu.h"
#include "BoardRunSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Math/RandomStream.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

UMainMenuWidget::UMainMenuWidget(const FObjectInitializer& Initializer) : Super(Initializer)
{
    static ConstructorHelpers::FObjectFinder<UTexture2D> Pattern(TEXT("/Game/RomanianPCG/Materials/Textures/dayPattern"));
    PatternTexture=Pattern.Object;
    SetIsFocusable(true);
}

bool UMainMenuWidget::CanChoose() const
{
    const auto* Controller=GetOwningPlayer<AMainMenuController>();
    return Controller && !Controller->IsStartingRun();
}

TSharedRef<SWidget> UMainMenuWidget::RebuildWidget()
{
    const FLinearColor Ink(.024f,.038f,.034f), Paper(.91f,.84f,.67f), Accent(.68f,.45f,.22f);
    const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    PrimaryStyle=FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
    PrimaryStyle.SetNormal(FSlateColorBrush(Paper));
    PrimaryStyle.SetHovered(FSlateColorBrush(FLinearColor(1.f,.93f,.76f)));
    PrimaryStyle.SetPressed(FSlateColorBrush(Accent));
    PrimaryStyle.SetNormalForeground(Ink); PrimaryStyle.SetHoveredForeground(Ink); PrimaryStyle.SetPressedForeground(Ink);
    SecondaryStyle=PrimaryStyle;
    SecondaryStyle.SetNormal(FSlateColorBrush(FLinearColor(.075f,.105f,.09f)));
    SecondaryStyle.SetHovered(FSlateColorBrush(FLinearColor(.13f,.18f,.15f)));
    SecondaryStyle.SetNormalForeground(Paper); SecondaryStyle.SetHoveredForeground(Paper);
    PatternBrush.SetResourceObject(PatternTexture);
    PatternBrush.ImageSize=FVector2D(1024,1024);
    PatternBrush.DrawAs=ESlateBrushDrawType::Image;

    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBorder).BorderImage(White).BorderBackgroundColor(Ink)]
        +SOverlay::Slot()
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
         [SNew(SBox).WidthOverride(1920).HeightOverride(1080)
          [SNew(SOverlay)
           +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0,0,70,0)
           [SNew(SBox).WidthOverride(900).HeightOverride(900)
            [SNew(SImage).Image(&PatternBrush).ColorAndOpacity(FLinearColor(1,1,1,.22f))]]
           +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(160,0,0,0)
           [SNew(SBox).WidthOverride(820)
            [SNew(SVerticalBox)
             +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,22)
             [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","Setting","ROMANIAN COUNTRYSIDE"))
              .Font(FCoreStyle::GetDefaultFontStyle("Regular",18)).ColorAndOpacity(Paper)]
             +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,24)
             [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","Title","Romanian PCG"))
              .Font(FCoreStyle::GetDefaultFontStyle("Bold",76)).ColorAndOpacity(FLinearColor(.97f,.94f,.85f))]
             +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,46)
             [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","Subtitle","A journey through the Romanian countryside."))
              .Font(FCoreStyle::GetDefaultFontStyle("Regular",23)).ColorAndOpacity(FLinearColor(.69f,.74f,.65f))]
             +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,16)
             [SNew(SBox).WidthOverride(400).HeightOverride(70)
              [SAssignNew(FirstAction,SButton).ButtonStyle(&PrimaryStyle).HAlign(HAlign_Center).VAlign(VAlign_Center)
               .IsEnabled_Lambda([this](){return CanChoose();})
               .OnClicked_Lambda([this](){if(auto* C=GetOwningPlayer<AMainMenuController>()) C->StartNewRun();return FReply::Handled();})
               [SNew(STextBlock).Text_Lambda([this](){return CanChoose() ? NSLOCTEXT("MainMenu","NewRun","New Run") : NSLOCTEXT("MainMenu","Starting","Starting...");})
                .Font(FCoreStyle::GetDefaultFontStyle("Bold",25)).ColorAndOpacity(FSlateColor::UseForeground())]]]
             +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
             [SNew(SBox).WidthOverride(400).HeightOverride(70)
              [SNew(SButton).ButtonStyle(&SecondaryStyle).HAlign(HAlign_Center).VAlign(VAlign_Center)
               .IsEnabled_Lambda([this](){return CanChoose();})
               .OnClicked_Lambda([this](){if(auto* C=GetOwningPlayer<AMainMenuController>()) C->QuitToDesktop();return FReply::Handled();})
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","Quit","Quit"))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular",25)).ColorAndOpacity(FSlateColor::UseForeground())]]]
            ]]
           +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(160,0,0,54)
           [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","Keys","Enter: New Run     Esc: Quit"))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular",16)).ColorAndOpacity(FLinearColor(.48f,.56f,.47f))]
          ]]];
}

FReply UMainMenuWidget::NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if (auto* Controller=GetOwningPlayer<AMainMenuController>())
    {
        if (Event.GetKey()==EKeys::Escape) { Controller->QuitToDesktop();return FReply::Handled(); }
        if (Event.GetKey()==EKeys::Enter) { Controller->StartNewRun();return FReply::Handled(); }
    }
    return Super::NativeOnKeyDown(Geometry,Event);
}

void UMainMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren); FirstAction.Reset();
}

AMainMenuController::AMainMenuController()
{
    bShowMouseCursor=true; MenuWidgetClass=UMainMenuWidget::StaticClass();
}

void AMainMenuController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    Menu=CreateWidget<UMainMenuWidget>(this,MenuWidgetClass);
    if (!Menu) return;
    Menu->AddToViewport(100);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(Menu->GetInitialFocusWidget());
    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Input);
}

void AMainMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Menu) Menu->RemoveFromParent();
    Menu=nullptr; Super::EndPlay(Reason);
}

void AMainMenuController::StartNewRun()
{
    if (bStartingRun) return;
    bStartingRun=true;
    FRandomStream Random; Random.GenerateNewSeed();
    int32 Seed=static_cast<int32>(Random.GetUnsignedInt() & MAX_int32);
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (Run->IsInitialized() && Seed==Run->GetState().Seed) Seed^=1;
    // The board's existing RunSeed option initializes and certifies a fresh run.
    UGameplayStatics::OpenLevel(this,TEXT("/Game/TopDown/Lvl_TopDown"),true,FString::Printf(TEXT("RunSeed=%d"),Seed));
}

void AMainMenuController::QuitToDesktop()
{
    if (!bStartingRun) UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
}

AMainMenuGameMode::AMainMenuGameMode()
{
    DefaultPawnClass=nullptr; SpectatorClass=nullptr; HUDClass=nullptr;
    PlayerControllerClass=AMainMenuController::StaticClass();
}

void AMainMenuGameMode::HandleStartingNewPlayer_Implementation(APlayerController* Player)
{
    // This level displays UI only; the board owns gameplay spawning and generation.
}

void AMainMenuGameMode::InitializeHUDForPlayer_Implementation(APlayerController* Player)
{
    // The menu uses its own widget. The base path attempts to spawn the null HUDClass.
}
