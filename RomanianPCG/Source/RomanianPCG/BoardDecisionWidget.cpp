#include "BoardDecisionWidget.h"
#include "BoardParchmentStyle.h"
#include "BoardSfxBank.h"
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
    return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
        +SOverlay::Slot()[SNew(SBorder)
            .Visibility_Lambda([this](){return bJourney && bMinimized ? EVisibility::Collapsed : EVisibility::Visible;})
            .BorderImage(Brush).BorderBackgroundColor(FLinearColor(0,0,0,.75f))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox)
            .Visibility_Lambda([this](){return bJourney && bMinimized ? EVisibility::Collapsed : EVisibility::Visible;})
            .WidthOverride(bJourney ? 740.f : 620.f).MaxDesiredHeight(750.f)
         [SNew(SBorder).BorderImage(&BoardParchmentStyle::OrnatePanel()).BorderBackgroundColor(FLinearColor::White).Padding(34)
          [SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)
           [SNew(STextBlock).Text(FText::FromString(bJourney ? TEXT("Journey report") : TEXT("A Traveller's Offer")))
            .Font(BoardParchmentStyle::TitleFont(22)).ColorAndOpacity(BoardParchmentStyle::Ink())]
           +SVerticalBox::Slot().MaxHeight(480)
           [SNew(SScrollBox)+SScrollBox::Slot()
            [SNew(STextBlock).Text_Lambda([this](){return GetMessage();}).AutoWrapText(true)
             .Font(BoardParchmentStyle::Font(16)).ColorAndOpacity(BoardParchmentStyle::Ink())]]
           +SVerticalBox::Slot().AutoHeight().Padding(0,16,0,8)
           [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(16,12))
            .Visibility(bJourney ? EVisibility::Collapsed : EVisibility::Visible)
            .IsEnabled_Lambda([this](){return CanAccept();})
            .Text_Lambda([this](){const auto* C=GetOwningPlayer<ABoardNavigationController>(); return FText::FromString(FString::Printf(TEXT("Surrender %d Food - gain one day"),C ? C->GetRunState().RecoveryOffer.FoodPrice : 0));})
            .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ResolveRecovery(true); return FReply::Handled();})]
           +SVerticalBox::Slot().AutoHeight()
           [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(16,12))
            .Text(FText::FromString(bJourney ? TEXT("Minimize report") : TEXT("Decline - no cost")))
            .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));if(auto* C=GetOwningPlayer<ABoardNavigationController>()) {if(bJourney) bMinimized=true; else C->ResolveRecovery(false);} return FReply::Handled();})]
           +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
           [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(16,10))
            .Visibility(bJourney ? EVisibility::Visible : EVisibility::Collapsed)
            .Text(FText::FromString(TEXT("Replay journey")))
            .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ReplayFromJourneyReport(); return FReply::Handled();})]
           +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
           [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(16,10))
            .Visibility(bJourney ? EVisibility::Visible : EVisibility::Collapsed)
            .Text(FText::FromString(TEXT("Main menu")))
            .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ReturnToMainMenuFromReport(); return FReply::Handled();})]
          ]]]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(FMargin(0,0,145,0))
        [SNew(SBox).WidthOverride(280.f).HeightOverride(96.f)
         [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).HAlign(HAlign_Center).VAlign(VAlign_Center)
          .ContentPadding(FMargin(20,16))
          .Visibility_Lambda([this](){return bJourney && bMinimized ? EVisibility::Visible : EVisibility::Collapsed;})
          .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));bMinimized=false;return FReply::Handled();})
          [SNew(STextBlock).Text(FText::FromString(TEXT("VIEW REPORT")))
           .Font(BoardParchmentStyle::Font(24,true))
           .ColorAndOpacity(FLinearColor(.98f,.93f,.77f))]]];
}
