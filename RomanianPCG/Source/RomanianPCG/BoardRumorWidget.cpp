#include "BoardRumorWidget.h"

#include "BoardNavigationController.h"
#include "BoardRunPresentation.h"
#include "Blueprint/WidgetTree.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "BoardRumor"

FText UBoardRumorWidget::GetRumorMessage() const
{
    const auto* Controller=GetOwningPlayer<ABoardNavigationController>();
    const FBoardRunState State=Controller ? Controller->GetRunState() : FBoardRunState{};
    if(RumorNode.RumorFoodPrice>0)
    {
        if(IsChoicePending())
            return FText::Format(LOCTEXT("TravelTipChoice","A villager has a travel tip about a stop ahead.\n\nShare {0} Food to hear it, or leave (+2 hours)."),FText::AsNumber(RumorNode.RumorFoodPrice));
        if(!RumorResult.bInformationGained)
            return LOCTEXT("TravelTipDeclined","You left without advice. +2 hours, no Food exchanged.");
        return FText::Format(LOCTEXT("TravelTipBought","Villager: {0}\n\nShared {1} Food."),
            FText::FromString(FBoardRunPresentation::PaidVillagerText(State,RumorNode.NodeID)),FText::AsNumber(RumorResult.FoodSpent));
    }
    if(!RumorResult.bInformationGained) return LOCTEXT("NoFreeAdvice","No advice was learned.");
    return FText::Format(LOCTEXT("ShortFreeTip","Villager: {0}"),
        FText::FromString(FBoardRunPresentation::VillagerTutorialText(State,RumorNode.NodeID)));

}

bool UBoardRumorWidget::CanPay() const
{ const auto* C=GetOwningPlayer<ABoardNavigationController>(); return C && IsChoicePending() && C->CanPayRumor(); }
void UBoardRumorWidget::PayFood()
{ if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ResolveRumor(true); }
void UBoardRumorWidget::Decline()
{ if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ResolveRumor(false); }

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
            .WidthOverride(510.0f)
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
                        .Text(LOCTEXT("Title", "Villager interaction"))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
                        .ColorAndOpacity(FLinearColor::White)
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.0f, 12.0f, 0.0f, 20.0f)
                    [
                        SNew(STextBlock)
                        .Text_Lambda([this](){return GetRumorMessage();})
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
                        .ColorAndOpacity(FLinearColor::White)
                        .WrapTextAt(450.0f)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
                    [
                        SNew(SButton)
                        .ContentPadding(FMargin(14,10))
                        .Visibility_Lambda([this](){return IsChoicePending() ? EVisibility::Visible : EVisibility::Collapsed;})
                        .IsEnabled_Lambda([this](){return CanPay();})
                        .Text_Lambda([this](){return FText::Format(LOCTEXT("PayForAdvice","Share {0} Food"),FText::AsNumber(RumorNode.RumorFoodPrice));})
                        .OnClicked_Lambda([this](){PayFood(); return FReply::Handled();})
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
                    [
                        SNew(SButton)
                        .ContentPadding(FMargin(14,10))
                        .Visibility_Lambda([this](){return IsChoicePending() ? EVisibility::Visible : EVisibility::Collapsed;})
                        .Text(LOCTEXT("LeaveConversation","Leave (+2 hours)"))
                        .OnClicked_Lambda([this](){Decline(); return FReply::Handled();})
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Right)
                    [
                        SNew(SButton)
                        .ContentPadding(FMargin(14,10))
                        .Visibility_Lambda([this](){return IsChoicePending() ? EVisibility::Collapsed : EVisibility::Visible;})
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
