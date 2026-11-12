#include "BoardDecisionWidget.h"
#include "BoardNavigationController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

FText UBoardDecisionWidget::GetMessage() const
{
    const auto* C=GetOwningPlayer<ABoardNavigationController>();
    if(!C) return FText::GetEmpty();
    if(bJourney) return JourneyText;
    return FText::FromString(FString::Printf(TEXT("A travelling villager offers help with your journey.\n\nSurrender %d Food to gain one additional day (12 time units). No extra travel or conversation time is charged.\n\nYou may decline without paying or receiving anything."),C->GetRunState().RecoveryOffer.FoodPrice));
}
bool UBoardDecisionWidget::CanAccept() const
{
    const auto* C=GetOwningPlayer<ABoardNavigationController>(); return C && C->CanAcceptRecovery();
}
TSharedRef<SWidget> UBoardDecisionWidget::RebuildWidget()
{
    const auto* Brush=FCoreStyle::Get().GetBrush("WhiteBrush");
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(0,0,0,.75f))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(bJourney ? 680.f : 510.f).MaxDesiredHeight(650.f)
         [SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.025f,.035f,.045f)).Padding(24)
          [SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)
           [SNew(STextBlock).Text(FText::FromString(bJourney ? TEXT("Journey report") : TEXT("A Traveller's Offer")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",22)).ColorAndOpacity(FLinearColor::White)]
           +SVerticalBox::Slot().MaxHeight(480)
           [SNew(SScrollBox)+SScrollBox::Slot()
            [SNew(STextBlock).Text_Lambda([this](){return GetMessage();}).WrapTextAt(bJourney ? 610.f : 450.f)
             .Font(FCoreStyle::GetDefaultFontStyle("Regular",16)).ColorAndOpacity(FLinearColor::White)]]
           +SVerticalBox::Slot().AutoHeight().Padding(0,16,0,8)
           [SNew(SButton).ContentPadding(FMargin(16,12))
            .Visibility(bJourney ? EVisibility::Collapsed : EVisibility::Visible)
            .IsEnabled_Lambda([this](){return CanAccept();})
            .Text_Lambda([this](){const auto* C=GetOwningPlayer<ABoardNavigationController>(); return FText::FromString(FString::Printf(TEXT("Surrender %d Food - gain one day"),C ? C->GetRunState().RecoveryOffer.FoodPrice : 0));})
            .OnClicked_Lambda([this](){if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ResolveRecovery(true); return FReply::Handled();})]
           +SVerticalBox::Slot().AutoHeight()
           [SNew(SButton).ContentPadding(FMargin(16,12))
            .Text(FText::FromString(bJourney ? TEXT("Close report") : TEXT("Decline - no cost")))
            .OnClicked_Lambda([this](){if(auto* C=GetOwningPlayer<ABoardNavigationController>()) {if(bJourney) C->DismissJourneyReport(); else C->ResolveRecovery(false);} return FReply::Handled();})]
          ]]];
}
