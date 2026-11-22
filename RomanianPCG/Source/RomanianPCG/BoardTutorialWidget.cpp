#include "BoardTutorialWidget.h"
#include "BoardParchmentStyle.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

void UBoardTutorialWidget::Present(const FString& Heading, const FString& Body, TFunction<void()> Next)
{
    TitleText=Heading;
    BodyText=Body;
    OnContinue=MoveTemp(Next);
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
    return SNew(SOverlay)
        +SOverlay::Slot()
        [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.01f,.02f,.02f,.72f))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
          [SNew(SBox).WidthOverride(760).HeightOverride(390)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
              .BorderBackgroundColor(FLinearColor(.92f,.83f,.64f,1.f)).Padding(34)
              [SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,24)
                [SAssignNew(TitleLabel,STextBlock).Text(FText::FromString(TitleText))
                  .Font(BoardParchmentStyle::TitleFont(34)).ColorAndOpacity(BoardParchmentStyle::Ink())]
                +SVerticalBox::Slot().FillHeight(1.f)
                [SAssignNew(BodyLabel,STextBlock).Text(FText::FromString(BodyText))
                  .AutoWrapText(true).Font(BoardParchmentStyle::Font(24))
                  .ColorAndOpacity(BoardParchmentStyle::Ink())]
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
                [SNew(SBox).WidthOverride(180).HeightOverride(54)
                  [SNew(SButton).OnClicked_Lambda([this]() { auto Callback=MoveTemp(OnContinue); if(Callback) Callback(); return FReply::Handled(); })
                    [SNew(STextBlock).Text(FText::FromString(TEXT("Continue")))
                      .Font(BoardParchmentStyle::Font(23,true))]]]]]]];
}
