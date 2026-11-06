#include "BoardRumorWidget.h"

#include "BoardNavigationController.h"
#include "Blueprint/WidgetTree.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "BoardRumor"

void UBoardRumorWidget::CloseRumor()
{
    if (ABoardNavigationController* BoardController = GetOwningPlayer<ABoardNavigationController>())
    {
        BoardController->DismissRumor();
    }
}

TSharedRef<SWidget> UBoardRumorWidget::RebuildWidget()
{
    if (WidgetTree && WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
    return SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SBorder)
            .BorderImage(WhiteBrush)
            .BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f))
        ]
        + SOverlay::Slot()
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            SNew(SBox)
            .WidthOverride(430.0f)
            [
                SNew(SBorder)
                .BorderImage(WhiteBrush)
                .BorderBackgroundColor(FLinearColor(0.035f, 0.046f, 0.057f))
                .Padding(FMargin(24.0f, 20.0f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    [
                        SNew(STextBlock)
                        .Text(LOCTEXT("Title", "Rumor"))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
                        .ColorAndOpacity(FLinearColor::White)
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.0f, 12.0f, 0.0f, 20.0f)
                    [
                        SNew(STextBlock)
                        .Text(LOCTEXT("Placeholder", "A villager says the road climbs toward the old churchyard."))
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
                        .ColorAndOpacity(FLinearColor::White)
                        .WrapTextAt(380.0f)
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Right)
                    [
                        SNew(SButton)
                        .ContentPadding(FMargin(15.0f, 8.0f))
                        .Text(LOCTEXT("Continue", "Continue"))
                        .OnClicked_Lambda([this]()
                        {
                            CloseRumor();
                            return FReply::Handled();
                        })
                    ]
                ]
            ]
        ];
}

#undef LOCTEXT_NAMESPACE
