#include "BoardTutorialWidget.h"
#include "BoardNavigationController.h"
#include "BoardParchmentStyle.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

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
                const int32 Wanted=(FocusPage==1 || FocusPage==4 || FocusPage==6) ? 1
                    : (FocusPage==3 || FocusPage==5) ? 2 : 0;
                return Wanted==Placement ? EVisibility::Visible : EVisibility::Collapsed;
            })
            [SNew(SBoardPixelPanel).BorderImage(&BoardParchmentStyle::PixelPanelFill())
             .BorderBackgroundColor(FLinearColor::White).Padding(FMargin(28,24))
             [SNew(SVerticalBox)
              +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
              [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(TitleText);})
               .Font(BoardParchmentStyle::TitleFont(30)).ColorAndOpacity(BoardParchmentStyle::Ink())]
              +SVerticalBox::Slot().FillHeight(1.f)
              [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(BodyText);})
               .AutoWrapText(true).Font(BoardParchmentStyle::Font(23))
               .ColorAndOpacity(BoardParchmentStyle::Ink())]
              +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,8)
              [SNew(STextBlock).Text_Lambda([this]()
               {
                   if(FocusPage==1 || FocusPage==4) return FText::FromString(TEXT("← Look at the panel on the left"));
                   if(FocusPage==3 || FocusPage==5) return FText::FromString(TEXT("Look at the panel on the right →"));
                   if(FocusPage==2) return FText::FromString(TEXT("↑ Check the weather wheel"));
                   return FText::GetEmpty();
               }).Font(BoardParchmentStyle::Font(17,true)).ColorAndOpacity(BoardParchmentStyle::MutedInk())]
              +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
              [SNew(SBox).WidthOverride(200).HeightOverride(58)
               [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button())
                .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(24,14))
                .IsEnabled_Lambda([this]()
                {
                    const auto* C=GetOwningPlayer<class ABoardNavigationController>();
                    return FocusPage!=4 || (C && C->IsBackpackExerciseDone());
                })
                .OnClicked_Lambda([this]()
                {
                    auto Callback=MoveTemp(OnContinue);
                    if(Callback) Callback();
                    return FReply::Handled();
                })
                [SNew(STextBlock).Text_Lambda([this]()
                 {
                     return FText::FromString(TEXT("Continue"));
                 }).Font(BoardParchmentStyle::Font(20,true))
                  .ColorAndOpacity(FLinearColor(.98f,.93f,.77f))]]]]];
    };
    // No global dark veil: the referenced HUD panels remain legible while the
    // lesson floats opposite them. The backpack remains clickable underneath.
    return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,120)[Popup(0)]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0,0,70,0)[Popup(1)]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(70,0,0,0)[Popup(2)];
}
