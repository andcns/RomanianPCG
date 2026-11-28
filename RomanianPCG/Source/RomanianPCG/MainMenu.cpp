#include "MainMenu.h"
#include "MoviePlayer.h"
#include "BoardParchmentStyle.h"
#include "BoardSfxBank.h"
#include "BoardRunSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Kismet/KismetSystemLibrary.h"
#include "BoardNavigationSettings.h"
#include "GameFramework/GameUserSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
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
    PrimaryStyle=BoardParchmentStyle::Button();
    PrimaryStyle.SetNormalForeground(Ink); PrimaryStyle.SetHoveredForeground(Ink); PrimaryStyle.SetPressedForeground(Ink);
    SecondaryStyle=PrimaryStyle;
    // Three 48x48 atlas cells are the authored idle, hover and pressed states.
    SecondaryNormalBrush=BoardParchmentStyle::Panel();
    SecondaryHoverBrush=SecondaryNormalBrush;
    SecondaryPressedBrush=SecondaryNormalBrush;
    SecondaryNormalBrush.SetUVRegion(FBox2f(FVector2f(1.f/3.f,0.f),FVector2f(2.f/3.f,1.f)));
    SecondaryHoverBrush.SetUVRegion(FBox2f(FVector2f(0.f,0.f),FVector2f(1.f/3.f,1.f)));
    SecondaryPressedBrush.SetUVRegion(FBox2f(FVector2f(2.f/3.f,0.f),FVector2f(1.f,1.f)));
    SecondaryStyle.SetNormal(SecondaryNormalBrush);
    SecondaryStyle.SetHovered(SecondaryHoverBrush);
    SecondaryStyle.SetPressed(SecondaryPressedBrush);
    SecondaryStyle.SetNormalForeground(BoardParchmentStyle::Ink());
    SecondaryStyle.SetHoveredForeground(BoardParchmentStyle::Ink());
    SecondaryStyle.SetPressedForeground(FLinearColor(.98f,.9f,.72f));
    PatternBrush.SetResourceObject(PatternTexture);
    PatternBrush.ImageSize=FVector2D(1024,1024);
    PatternBrush.DrawAs=ESlateBrushDrawType::Image;

    const auto Button=[this](TAttribute<FText> Label, FSimpleDelegate Action, bool bPrimary=false,
        TAttribute<bool> Enabled=true) -> TSharedRef<SButton>
    {
        return SNew(SButton).ButtonStyle(bPrimary ? &PrimaryStyle : &SecondaryStyle)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            .IsEnabled_Lambda([this,Enabled](){return CanChoose() && Enabled.Get();})
            .OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));})
            .OnClicked_Lambda([this,Action](){UBoardSfxBank::Play(this,TEXT("UIAccept"));Action.ExecuteIfBound();return FReply::Handled();})
            [SNew(STextBlock).Text(Label).Font(BoardParchmentStyle::Font(25,true))
             .ColorAndOpacity(FSlateColor::UseForeground())];
    };
    const auto Row=[](TSharedRef<SWidget> Content) -> TSharedRef<SWidget>
    { return SNew(SBox).WidthOverride(440).HeightOverride(64)[Content]; };
    const auto NewJourney=Button(NSLOCTEXT("MainMenu","NewJourney","New Journey"),FSimpleDelegate::CreateWeakLambda(this,[this]()
        {
            if(auto* C=GetOwningPlayer<AMainMenuController>())
            {
                if(!C->HasCompletedTutorial()) { bShowTutorialRequired=true; return; }
                bShowTutorialRequired=false;
                C->StartNewRun();
            }
        }),true);
    const auto TutorialAction=Button(NSLOCTEXT("MainMenu","Tutorial","Tutorial"),FSimpleDelegate::CreateWeakLambda(this,[this]()
        {if(auto* C=GetOwningPlayer<AMainMenuController>()) C->StartTutorial();}),false,
        TAttribute<bool>::CreateLambda([this](){const auto* C=GetOwningPlayer<AMainMenuController>();return C && C->IsTutorialAvailable();}));
    FirstAction=GetOwningPlayer<AMainMenuController>() && GetOwningPlayer<AMainMenuController>()->HasCompletedTutorial() ? NewJourney : TutorialAction;
    const auto Display=Button(TAttribute<FText>::CreateLambda([this](){return DisplayModeText();}),
        FSimpleDelegate::CreateUObject(this,&UMainMenuWidget::CycleDisplayMode));
    FirstSettingsAction=Display;
    const auto IntroReplay=Button(NSLOCTEXT("MainMenu","PlayStudioIntro","Play Studio Intro"),
        FSimpleDelegate::CreateWeakLambda(this,[this](){if(auto* C=GetOwningPlayer<AMainMenuController>()) C->PlayStudioIntro();}),true,
        TAttribute<bool>::CreateLambda([](){return IsMoviePlayerEnabled();}));
    FirstCreditsAction=IntroReplay;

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
             +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,24)
             [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","Title","A Random Road Home"))
              .Font(BoardParchmentStyle::TitleFont(48)).ColorAndOpacity(FLinearColor(.97f,.94f,.85f))]
             +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,36)
             [SNew(STextBlock).Text_Lambda([this](){return bSettingsOpen ? NSLOCTEXT("MainMenu","SettingsHeading","Settings") :
                bCreditsOpen ? NSLOCTEXT("MainMenu","CreditsHeading","Credits") :
                NSLOCTEXT("MainMenu","Subtitle","A journey through the Romanian countryside.");})
              .Font(BoardParchmentStyle::Font(23)).ColorAndOpacity(FLinearColor(.69f,.74f,.65f))]
             +SVerticalBox::Slot().AutoHeight()
             [SNew(SWidgetSwitcher).WidgetIndex_Lambda([this](){return bSettingsOpen ? 1 : bCreditsOpen ? 2 : 0;})
              +SWidgetSwitcher::Slot()
              [SNew(SVerticalBox)
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,6)[Row(NewJourney)]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(16,0,0,10)
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","TutorialRequired","COMPLETE TUTORIAL FIRST"))
                .Font(BoardParchmentStyle::Font(20,true)).ColorAndOpacity(FLinearColor(.94f,.65f,.40f))
                .Visibility_Lambda([this](){return bShowTutorialRequired ? EVisibility::Visible : EVisibility::Collapsed;})]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)
               [Row(TutorialAction)]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)
               [Row(Button(NSLOCTEXT("MainMenu","Settings","Settings"),FSimpleDelegate::CreateUObject(this,&UMainMenuWidget::OpenSettings)))]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)
               [Row(Button(NSLOCTEXT("MainMenu","Credits","Credits"),FSimpleDelegate::CreateUObject(this,&UMainMenuWidget::OpenCredits)))]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
               [Row(Button(NSLOCTEXT("MainMenu","Quit","Quit"),FSimpleDelegate::CreateWeakLambda(this,[this]()
                   {if(auto* C=GetOwningPlayer<AMainMenuController>()) C->QuitToDesktop();})))]
              ]
              +SWidgetSwitcher::Slot()
              [SNew(SVerticalBox)
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)[Row(Display)]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)
               [Row(Button(TAttribute<FText>::CreateLambda([this](){return QualityText();}),FSimpleDelegate::CreateUObject(this,&UMainMenuWidget::CycleQuality)))]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,18)
               [Row(Button(TAttribute<FText>::CreateLambda([this](){return FrameLimitText();}),FSimpleDelegate::CreateUObject(this,&UMainMenuWidget::CycleFrameLimit)))]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)
               [Row(Button(NSLOCTEXT("MainMenu","Apply","Apply"),FSimpleDelegate::CreateWeakLambda(this,[this](){CloseSettings(true);}),true))]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
               [Row(Button(NSLOCTEXT("MainMenu","Back","Back"),FSimpleDelegate::CreateWeakLambda(this,[this](){CloseSettings(false);}))) ]
              ]
              +SWidgetSwitcher::Slot()
              [SNew(SVerticalBox)
               +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,18)
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","Studio","CAMP N TALE STUDIOS"))
                .Font(BoardParchmentStyle::Font(30,true)).ColorAndOpacity(Paper)]
               +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","GameCredit","A Random Road Home"))
                .Font(BoardParchmentStyle::Font(23,true)).ColorAndOpacity(Paper)]
               +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","CreatorCredit","Created and directed by Andrei"))
                .Font(BoardParchmentStyle::Font(20)).ColorAndOpacity(Paper)]
               +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","AICredit","Development with AI-assisted coding and tooling"))
                .Font(BoardParchmentStyle::Font(20)).ColorAndOpacity(Paper)]
               +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","EngineCredit","Made with Unreal Engine 5.8"))
                .Font(BoardParchmentStyle::Font(20)).ColorAndOpacity(Paper)]
               +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,25)
               [SNew(STextBlock).Text(NSLOCTEXT("MainMenu","IntroSfxCredit","Intro sound effects: yodguard and freesound_community (Pixabay)"))
                .Font(BoardParchmentStyle::Font(19)).ColorAndOpacity(Paper)]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)
               [Row(IntroReplay)]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
               [Row(Button(NSLOCTEXT("MainMenu","CreditsBack","Back"),
                   FSimpleDelegate::CreateUObject(this,&UMainMenuWidget::CloseCredits)))]
              ]
             ]
            ]]
           +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(160,0,0,40)
           [SNew(STextBlock).Text_Lambda([this](){return bSettingsOpen ? NSLOCTEXT("MainMenu","SettingsKeys","Select an option to change it.  Esc: Back") :
                bCreditsOpen ? NSLOCTEXT("MainMenu","CreditsKeys","Enter: Select     Esc: Back") :
                NSLOCTEXT("MainMenu","Keys","Tab / Arrow keys: Choose     Enter: Select     Esc: Quit");})
            .Font(BoardParchmentStyle::Font(16)).ColorAndOpacity(FLinearColor(.48f,.56f,.47f))]
          ]]];
}

void UMainMenuWidget::OpenCredits()
{
    if(!CanChoose()) return;
    bSettingsOpen=false;
    bCreditsOpen=true;
    if(FirstCreditsAction) FSlateApplication::Get().SetKeyboardFocus(FirstCreditsAction);
}

void UMainMenuWidget::CloseCredits()
{
    if(!bCreditsOpen || !CanChoose()) return;
    bCreditsOpen=false;
    if(FirstAction) FSlateApplication::Get().SetKeyboardFocus(FirstAction);
}

void UMainMenuWidget::OpenSettings()
{
    if(!CanChoose()) return;
    const auto* Settings=UGameUserSettings::GetGameUserSettings();
    if(!Settings) return;
    PendingDisplayMode=int32(Settings->GetFullscreenMode());
    PendingQuality=Settings->GetOverallScalabilityLevel();
    PendingFrameLimit=Settings->GetFrameRateLimit();
    bCreditsOpen=false;
    bSettingsOpen=true;
    if(FirstSettingsAction) FSlateApplication::Get().SetKeyboardFocus(FirstSettingsAction);
}

void UMainMenuWidget::CloseSettings(bool bApply)
{
    if(!bSettingsOpen || !CanChoose()) return;
    if(bApply)
    {
        if(auto* Settings=UGameUserSettings::GetGameUserSettings())
        {
            Settings->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(PendingDisplayMode));
            if(PendingQuality>=0) Settings->SetOverallScalabilityLevel(PendingQuality);
            Settings->SetFrameRateLimit(PendingFrameLimit);
            Settings->ApplySettings(false);
            Settings->ConfirmVideoMode();
            Settings->SaveSettings();
        }
    }
    bSettingsOpen=false;
    if(FirstAction) FSlateApplication::Get().SetKeyboardFocus(FirstAction);
}

void UMainMenuWidget::CycleDisplayMode()
{ if(bSettingsOpen && CanChoose()) PendingDisplayMode=(PendingDisplayMode+1)%3; }
void UMainMenuWidget::CycleQuality()
{ if(bSettingsOpen && CanChoose()) PendingQuality=(PendingQuality+1)%5; }
void UMainMenuWidget::CycleFrameLimit()
{
    if(!bSettingsOpen || !CanChoose()) return;
    PendingFrameLimit=PendingFrameLimit<=0 ? 30 : PendingFrameLimit<60 ? 60 : PendingFrameLimit<120 ? 120 : 0;
}
FText UMainMenuWidget::DisplayModeText() const
{
    const FText DisplayModeNames[]={NSLOCTEXT("MainMenu","Fullscreen","Fullscreen"),NSLOCTEXT("MainMenu","Borderless","Borderless"),NSLOCTEXT("MainMenu","Windowed","Windowed")};
    return FText::Format(NSLOCTEXT("MainMenu","DisplayValue","Display: {0}"),DisplayModeNames[FMath::Clamp(PendingDisplayMode,0,2)]);
}
FText UMainMenuWidget::QualityText() const
{
    const FText QualityNames[]={NSLOCTEXT("MainMenu","Low","Low"),NSLOCTEXT("MainMenu","Medium","Medium"),NSLOCTEXT("MainMenu","High","High"),NSLOCTEXT("MainMenu","Epic","Epic"),NSLOCTEXT("MainMenu","Cinematic","Cinematic")};
    return FText::Format(NSLOCTEXT("MainMenu","QualityValue","Quality: {0}"),PendingQuality<0 ? NSLOCTEXT("MainMenu","Custom","Custom") : QualityNames[FMath::Clamp(PendingQuality,0,4)]);
}
FText UMainMenuWidget::FrameLimitText() const
{ return FText::Format(NSLOCTEXT("MainMenu","FrameValue","Frame limit: {0}"),PendingFrameLimit<=0 ? NSLOCTEXT("MainMenu","Unlimited","Unlimited") : FText::AsNumber(FMath::RoundToInt(PendingFrameLimit))); }
FText UMainMenuWidget::GetSettingsSummary() const
{ return FText::Format(NSLOCTEXT("MainMenu","SettingsSummary","{0}; {1}; {2}"),DisplayModeText(),QualityText(),FrameLimitText()); }

FReply UMainMenuWidget::NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if (auto* Controller=GetOwningPlayer<AMainMenuController>())
    {
        if (Event.GetKey()==EKeys::Escape) { if(bSettingsOpen) CloseSettings(false);else if(bCreditsOpen) CloseCredits();else Controller->QuitToDesktop();return FReply::Handled(); }
        if (!bSettingsOpen && !bCreditsOpen && Event.GetKey()==EKeys::Enter) { Controller->StartNewRun();return FReply::Handled(); }
    }
    return Super::NativeOnKeyDown(Geometry,Event);
}

void UMainMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren); FirstAction.Reset();FirstSettingsAction.Reset();FirstCreditsAction.Reset();
}

AMainMenuController::AMainMenuController()
{
    bShowMouseCursor=true; MenuWidgetClass=UMainMenuWidget::StaticClass();
}

void AMainMenuController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->EnsureMusic(this,true);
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
    if(bStartingRun || !HasCompletedTutorial()) return;
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->SetTutorialActive(false);
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    StartJourney(Run->ChooseNewRunSeed());
}

bool AMainMenuController::IsTutorialAvailable() const
{ return GetDefault<UBoardNavigationSettings>()->TutorialSeed>=0; }

bool AMainMenuController::HasCompletedTutorial() const
{
    bool bCompleted = false;
    if (GConfig) GConfig->GetBool(TEXT("ARRH.Tutorial"), TEXT("Completed"), bCompleted, GGameUserSettingsIni);
    return bCompleted;
}

void AMainMenuController::StartTutorial()
{
    if(IsTutorialAvailable())
    {
        GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->SetTutorialActive(true);
        StartJourney(GetDefault<UBoardNavigationSettings>()->TutorialSeed);
    }
}

void AMainMenuController::StartJourney(int32 Seed)
{
    if(bStartingRun) return;
    bStartingRun=true;
    // Both choices initialize the same certified board through the existing RunSeed option.
    UGameplayStatics::OpenLevel(this,TEXT("/Game/TopDown/Lvl_TopDown"),true,FString::Printf(TEXT("RunSeed=%d"),Seed));
}

void AMainMenuController::PlayStudioIntro()
{
    if(bStartingRun || !IsLocalController() || !IsMoviePlayerEnabled()) return;
    IGameMoviePlayer* MoviePlayer=GetMoviePlayer();
    if(!MoviePlayer || !MoviePlayer->IsInitialized() || MoviePlayer->IsMovieCurrentlyPlaying())
    {
        UE_LOG(LogTemp,Warning,TEXT("Studio intro replay unavailable: MoviePlayer not initialized or busy"));
        return;
    }

    FLoadingScreenAttributes Movie;
    Movie.MoviePaths.Add(TEXT("CampNTaleIntro"));
    Movie.PlaybackType=MT_Normal;
    Movie.bAutoCompleteWhenLoadingCompletes=false;
    Movie.bMoviesAreSkippable=false;
    Movie.bAllowEngineTick=false;

    UBoardRunSubsystem* Run=GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardRunSubsystem>() : nullptr;
    if(Run) Run->PauseMusicForStudioIntro(true);
    MoviePlayer->SetupLoadingScreen(Movie);
    if(MoviePlayer->PlayMovie()) MoviePlayer->WaitForMovieToFinish();
    else UE_LOG(LogTemp,Warning,TEXT("Studio intro replay failed to start CampNTaleIntro"));
    if(Run) Run->PauseMusicForStudioIntro(false);

    if(Menu && FSlateApplication::IsInitialized())
        FSlateApplication::Get().SetKeyboardFocus(Menu->GetCreditsFocusWidget());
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
