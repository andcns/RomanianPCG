#include "BoardTutorialWidget.h"
#include "BoardNavigationController.h"
#include "BoardParchmentStyle.h"
#include "BoardTextSettings.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

// Painted as the final Slate overlay child, above inventory, journal and HUD.
class STutorialPointerLayer final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(STutorialPointerLayer) {}
        SLATE_ATTRIBUTE(int32, FocusPage)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs) { Page=InArgs._FocusPage; }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.f,1.f); }
    virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& Geometry,
        const FSlateRect& Culling,FSlateWindowElementList& Elements,int32 Layer,
        const FWidgetStyle& Style,bool bEnabled) const override
    {
        const int32 P=Page.Get();
        if(P<1 || P>5) return Layer;
        const FVector2D V=Geometry.GetLocalSize();
        FVector2D Top, Size;
        if(P==1) { Top=FVector2D(24,24); Size=FVector2D(480,145); }
        else if(P==2) { Top=FVector2D(V.X*.5f-160.f,24); Size=FVector2D(320,185); }
        else if(P==3) { Top=FVector2D(V.X-504.f,24); Size=FVector2D(480,145); }
        else if(P==4) { Top=FVector2D(20,V.Y-233.f); Size=FVector2D(215,215); }
        else { Top=FVector2D(V.X-263.f,V.Y-263.f); Size=FVector2D(245,245); }
        const FVector2D Target=Top+Size*.5f;
        const FVector2D Origin=Target+FVector2D(P==3 || P==5 ? -140.f : 140.f,
            P==4 || P==5 ? -140.f : 140.f);
        const FVector2D Dir=(Target-Origin).GetSafeNormal();
        const FVector2D Side(-Dir.Y,Dir.X);
        const FLinearColor Red(1.f,.10f,.08f,1.f);
        TArray<FVector2D> Shaft={Origin,Target};
        TArray<FVector2D> HeadA={Target-Dir*25.f+Side*10.f,Target};
        TArray<FVector2D> HeadB={Target-Dir*25.f-Side*10.f,Target};
        FSlateDrawElement::MakeLines(Elements,Layer+1,Geometry.ToPaintGeometry(),Shaft,ESlateDrawEffect::None,Red,true,3.f);
        FSlateDrawElement::MakeLines(Elements,Layer+1,Geometry.ToPaintGeometry(),HeadA,ESlateDrawEffect::None,Red,true,3.f);
        FSlateDrawElement::MakeLines(Elements,Layer+1,Geometry.ToPaintGeometry(),HeadB,ESlateDrawEffect::None,Red,true,3.f);
        return Layer+1;
    }
private:
    TAttribute<int32> Page;
};

void UBoardTutorialWidget::Present(const FString& Heading, const FString& Body, TFunction<void()> Next, int32 Page)
{
    TitleText=Heading;
    BodyText=Body;
    OnContinue=MoveTemp(Next);
    FocusPage=Page;
    if(Page==4)
        if(auto* C=GetOwningPlayer<class ABoardNavigationController>()) C->ResetBackpackExercise();
    if(TitleLabel.IsValid()) TitleLabel->SetText(FText::FromString(TitleText));
    if(BodyLabel.IsValid()) BodyLabel->SetText(FText::FromString(BodyText));
}

void UBoardTutorialWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    TitleLabel.Reset();
    BodyLabel.Reset();
}

TSharedRef<SWidget> UBoardTutorialWidget::RebuildWidget()
{
    SetIsFocusable(true);
    const auto Popup=[this](int32 Placement)->TSharedRef<SWidget>
    {
        return SNew(SBox).WidthOverride(680).HeightOverride(360)
            .Visibility_Lambda([this,Placement]()
            {
                const int32 Wanted=FocusPage==1 ? 3 : FocusPage==3 ? 4 : FocusPage==5 ? 5
                    : FocusPage==4 ? 2 : FocusPage==6 ? 1 : 0;
                return Wanted==Placement ? EVisibility::Visible : EVisibility::Collapsed;
            })
            [SNew(SBoardPixelPanel).BorderImage(&BoardParchmentStyle::PixelPanelFill())
             .BorderBackgroundColor(FLinearColor::White).Padding(FMargin(28,24))
             [SNew(SVerticalBox)
              +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
              [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(TitleText);})
               .Font(BoardParchmentStyle::TitleFont(30)).ColorAndOpacity(BoardParchmentStyle::Ink())]
              +SVerticalBox::Slot().FillHeight(1.f)
              [SNew(SScrollBox).Orientation(Orient_Vertical)
               +SScrollBox::Slot()[SNew(STextBlock).Text_Lambda([this](){return FText::FromString(BodyText);})
               .AutoWrapText(true).Font(BoardParchmentStyle::Font(23))
               .ColorAndOpacity(BoardParchmentStyle::Ink())]]
              +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,8)
              [SNew(STextBlock).Text_Lambda([this]()
               {
                   const auto* Copy=GetDefault<UBoardTextSettings>();
                   if(FocusPage==7) return FText::FromString(Copy->CameraPrompt);
                   if(FocusPage==1) return FText::FromString(Copy->DeadlinePrompt);
                   if(FocusPage==3) return FText::FromString(Copy->ResourcesPrompt);
                   if(FocusPage==4) return FText::FromString(Copy->BackpackPrompt);
                   if(FocusPage==5) return FText::FromString(Copy->JournalPrompt);
                   if(FocusPage==2) return FText::FromString(Copy->WeatherPrompt);
                   return FText::GetEmpty();
               }).Font(BoardParchmentStyle::Font(17,true)).ColorAndOpacity(BoardParchmentStyle::MutedInk())]
              +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
              [SNew(SBox).WidthOverride(200).HeightOverride(58)
               [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button())
                .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(24,14))
                .IsEnabled_Lambda([this]()
                {
                    const auto* C=GetOwningPlayer<class ABoardNavigationController>();
                    return (FocusPage!=4 || (C && C->IsBackpackExerciseDone()))
                        && (FocusPage!=7 || (C && C->IsCameraExerciseDone()))
                        && (FocusPage!=5 || (C && C->IsJournalExerciseDone()));
                })
                .OnClicked_Lambda([this]()
                {
                    auto Callback=MoveTemp(OnContinue);
                    if(Callback) Callback();
                    return FReply::Handled();
                })
                [SNew(STextBlock).Text_Lambda([this]()
                 {
                     return FText::FromString(GetDefault<UBoardTextSettings>()->ContinueLabel);
                 }).Font(BoardParchmentStyle::Font(20,true))
                  .ColorAndOpacity(FLinearColor(.98f,.93f,.77f))]]]]];
    };
    // Slate tutorial highlights are drawn AFTER the cards, above the inventory,
    // journal and every HUD canvas element. They never intercept pointer input.
    const auto Frame=[this](int32 Page,float Width,float Height)->TSharedRef<SWidget>
    {
        const FLinearColor Red(1.f,.08f,.065f,1.f);
        const FSlateBrush* Brush=FCoreStyle::Get().GetBrush("WhiteBrush");
        return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
        .Visibility_Lambda([this,Page](){return FocusPage==Page ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
        [SNew(SOverlay)
         +SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Top)
         [SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Red).Padding(0)
          [SNew(SBox).HeightOverride(4)]]
         +SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom)
         [SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Red).Padding(0)
          [SNew(SBox).HeightOverride(4)]]
         +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
         [SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Red).Padding(0)
          [SNew(SBox).WidthOverride(4)]]
         +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill)
         [SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Red).Padding(0)
          [SNew(SBox).WidthOverride(4)]]];
    };
    // No global dark veil: the referenced HUD panels remain legible while the
    // lesson floats opposite them. The backpack remains clickable underneath.
    return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,120)[Popup(0)]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0,0,70,0)[Popup(1)]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(240,0,0,0)[Popup(2)]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(20,200,0,0)[Popup(3)]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0,200,20,0)[Popup(4)]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(225,0,0,0)[Popup(5)]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24,24,0,0)[Frame(1,480,145)]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0,24,0,0)[Frame(2,320,185)]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(24,24,24,0)[Frame(3,480,145)]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(20,0,0,18)[Frame(4,215,215)]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0,0,18,18)[Frame(5,245,245)]
        +SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
        [SNew(STutorialPointerLayer).FocusPage_Lambda([this](){return FocusPage;}).Visibility(EVisibility::HitTestInvisible)];
}
