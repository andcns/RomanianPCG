#include "BoardRumorWidget.h"
#include "BoardParchmentStyle.h"
#include "BoardSfxBank.h"

#include "BoardNavigationController.h"
#include "BoardRunPresentation.h"
#include "BoardRunSubsystem.h"
#include "BoardRunRules.h"
#include "Engine/GameInstance.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Blueprint/WidgetTree.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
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
    if(Controller && Controller->IsTutorialInnInfoRequired())
        return FText::Format(LOCTEXT("TutorialInnAdvice","This is a LOCAL INN. Inns sell route information and equipment. First buy the innkeeper's information for {0} Bani. Your tutorial allowance covers the required purchases."),FText::AsNumber(RumorNode.RumorFoodPrice));
    if(Controller && Controller->IsTutorialInnItemRequired() && !IsChoicePending())
        return LOCTEXT("TutorialInnGear","Good! Now open Trade and buy any equipment item you do not already own. Each item has a Bani price. If your five-slot backpack is full, select an owned item to replace. You cannot leave until the purchase succeeds.");
    if(RumorNode.RumorFoodPrice>0)
    {
        if(IsChoicePending())
            return FText::Format(LOCTEXT("TravelTipChoice","The innkeeper knows the roads ahead.\n\nPay {0} Bani for a few local pointers, or leave (+2 hours)."),FText::AsNumber(RumorNode.RumorFoodPrice));
        if(!RumorResult.bInformationGained)
            return LOCTEXT("TravelTipDeclined","You left without the innkeeper's advice. +2 hours, no Bani spent.");
        return FText::Format(LOCTEXT("TravelTipBought","Innkeeper: {0}\n\nPaid {1} Bani."),
            FText::FromString(FBoardRunPresentation::PaidVillagerText(State,RumorNode.NodeID)),FText::AsNumber(RumorResult.BaniSpent));
    }
    if(!RumorResult.bInformationGained) return LOCTEXT("NoFreeAdvice","No advice was learned.");
    return FText::Format(LOCTEXT("ShortFreeTip","{0}: {1}"),
        FText::FromString(RumorNode.bLocalInn ? TEXT("Innkeeper") : TEXT("Villager")),
        FText::FromString(FBoardRunPresentation::VillagerTutorialText(State,RumorNode.NodeID)));

}

bool UBoardRumorWidget::CanPay() const
{ const auto* C=GetOwningPlayer<ABoardNavigationController>(); return C && IsChoicePending() && C->CanPayRumor(); }
void UBoardRumorWidget::PayFood()
{ if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ResolveRumor(true); }
void UBoardRumorWidget::Decline()
{ if(auto* C=GetOwningPlayer<ABoardNavigationController>()) C->ResolveRumor(false); }

bool UBoardRumorWidget::HasFoodOffer() const
{
    const auto* C=GetOwningPlayer<ABoardNavigationController>();
    return C && !RumorNode.bLocalInn && !IsChoicePending()
        && C->GetRunStateView().VillagerFoodOfferNodeID==RumorNode.NodeID;
}
bool UBoardRumorWidget::CanAcceptFoodOffer() const
{
    const auto* C=GetOwningPlayer<ABoardNavigationController>();
    return HasFoodOffer() && C->GetRunStateView().Resources.Food>=C->GetRunStateView().VillagerFoodOfferAmount;
}
FText UBoardRumorWidget::FoodOfferText() const
{
    const auto* C=GetOwningPlayer<ABoardNavigationController>();
    if(!C) return FText::GetEmpty();
    const auto& S=C->GetRunStateView();
    return FText::FromString(FString::Printf(TEXT("Could you spare %d Food? I can give you %d Bani for it."),
        S.VillagerFoodOfferAmount,S.VillagerBaniReward));
}
void UBoardRumorWidget::ResolveFoodOffer(bool bAccept)
{
    if (HasFoodOffer())
    {
        auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
        UBoardSfxBank::Play(this, bAccept && CanAcceptFoodOffer() ? TEXT("UIAccept") : TEXT("UIReject"));
        Run->ResolveVillagerFoodOffer(bAccept);
    }
}
void UBoardRumorWidget::CloseRumor()
{
    if(HasFoodOffer()) ResolveFoodOffer(false);
    if (ABoardNavigationController* BoardController = GetOwningPlayer<ABoardNavigationController>())
    {
        BoardController->DismissRumor();
    }
}

bool UBoardRumorWidget::IsShopAvailable() const
{
    const auto* C=GetOwningPlayer<ABoardNavigationController>();
    if(!C || IsChoicePending()) return false;
    const auto& S=C->GetRunStateView();
    return S.Status==EBoardRunStatus::InProgress && S.VillagerShopNodeID==RumorNode.NodeID && S.NodeID==RumorNode.NodeID;
}
FString UBoardRumorWidget::GetShopSummary() const
{
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    return FString::Printf(TEXT("Bani: %d | Backpack: %d / %d (includes equipped)"),Run->GetState().Resources.Bani,
        Run->GetState().OwnedItems.Num(),Run->GetOwnedItemCapacity());
}
FString UBoardRumorWidget::GetOfferLabel(EBoardItem Item) const
{
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    const FString Reason=Run->GetPurchaseBlockReason(Item,ItemToReplace);
    const FString Action=ItemToReplace==EBoardItem::None ? TEXT("Buy ") : TEXT("Replace ")+UEnum::GetDisplayValueAsText(ItemToReplace).ToString()+TEXT(" with ");
    return FString::Printf(TEXT("%s%s - %d Bani%s%s"),*Action,*UEnum::GetDisplayValueAsText(Item).ToString(),FBoardRunRules::ItemPrice(Item),
        Reason.IsEmpty() ? TEXT("") : TEXT(" | "),*Reason);
}
bool UBoardRumorWidget::BuyItem(EBoardItem Item)
{
    auto* C=GetOwningPlayer<ABoardNavigationController>();
    if(!C || !IsShopAvailable()) return false;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    const FString Reason=Run->GetPurchaseBlockReason(Item,ItemToReplace);
    if(!Reason.IsEmpty()) { ShopFeedback=Reason+TEXT(" No Bani charged."); return false; }
    const auto PreviousItem=ItemToReplace;
    const bool OK=C->PurchaseVillagerItem(Item,PreviousItem);
    if(OK)
    {
        ShopFeedback=PreviousItem==EBoardItem::None
            ? FString::Printf(TEXT("Bought %s for %d Bani."),*UEnum::GetDisplayValueAsText(Item).ToString(),FBoardRunRules::ItemPrice(Item))
            : FString::Printf(TEXT("Replaced %s with %s for %d Bani. No resale refund. Equipped replacements keep their slot."),
                *UEnum::GetDisplayValueAsText(PreviousItem).ToString(),*UEnum::GetDisplayValueAsText(Item).ToString(),FBoardRunRules::ItemPrice(Item));
        ItemToReplace=EBoardItem::None; // Every exchange requires a fresh explicit selection.
    }
    else ShopFeedback=TEXT("Purchase unavailable. No Bani charged; no item removed.");
    UBoardSfxBank::Play(this, OK ? TEXT("ItemPurchased") : TEXT("UIReject"));
    if (OK) UBoardSfxBank::Play(this, TEXT("BaniSpent"));
    return OK;
}

bool UBoardRumorWidget::BuyFood()
{
    if(!IsShopAvailable()) return false;
    auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    const bool OK=Run && Run->PurchaseInnFood();
    ShopFeedback=OK ? TEXT("Bought 6 Food for 3 Bani.") : TEXT("Cannot buy Food right now. No Bani charged.");
    UBoardSfxBank::Play(this,OK ? TEXT("BaniSpent") : TEXT("UIReject"));
    return OK;
}

void UBoardRumorWidget::ToggleShop()
{
    bShopOpen=!bShopOpen;
    if(!bShopOpen) ItemToReplace=EBoardItem::None;
}
bool UBoardRumorWidget::SelectItemToReplace(EBoardItem Item)
{
    if(!IsShopAvailable()) return false;
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if(Item!=EBoardItem::None && !Run->GetState().OwnedItems.Contains(Item)) return false;
    ItemToReplace=Item;
    ShopFeedback=Item==EBoardItem::None ? TEXT("Buying into a free space. No owned item selected for replacement.") :
        TEXT("Choose a shop item. Pay its full listed price; the selected old item is surrendered only if the purchase succeeds.");
    return true;
}
FString UBoardRumorWidget::ReplacementItemLabel(EBoardItem Item) const
{
    FString Label=UEnum::GetDisplayValueAsText(Item).ToString();
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if(Run->GetEquippedItem(0)==Item) Label+=TEXT(" [equipped in slot 1]");
    if(Run->GetEquippedItem(1)==Item) Label+=TEXT(" [equipped in slot 2]");
    return Label;
}
FString UBoardRumorWidget::GetReplacementSelectionLabel() const
{
    if(ItemToReplace!=EBoardItem::None) return TEXT("Replace: ")+ReplacementItemLabel(ItemToReplace);
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    return Run->GetState().OwnedItems.Num()>=Run->GetOwnedItemCapacity()
        ? TEXT("Backpack full - choose an owned item to replace") : TEXT("No replacement - buy into a free space");
}
TSharedRef<SWidget> UBoardRumorWidget::MakeReplacementMenu()
{
    const auto Choose=[this](EBoardItem Item)
    {
        UBoardSfxBank::Play(this,TEXT("UIAccept"));
        SelectItemToReplace(Item);
        if(ReplacementSelector) ReplacementSelector->SetIsOpen(false);
        return FReply::Handled();
    };
    TSharedRef<SVerticalBox> Choices=SNew(SVerticalBox);
    Choices->AddSlot().AutoHeight()
        [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).ContentPadding(FMargin(10,8)).Text(LOCTEXT("KeepOwnedItems","Do not replace an item"))
         .OnClicked_Lambda([Choose](){return Choose(EBoardItem::None);})];
    const auto* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    for(auto Item:Run->GetState().OwnedItems)
        Choices->AddSlot().AutoHeight()
            [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).ContentPadding(FMargin(10,8)).Text(FText::FromString(ReplacementItemLabel(Item)))
             .OnClicked_Lambda([Choose,Item](){return Choose(Item);})];
    return SNew(SBox).MinDesiredWidth(420)[Choices];
}
void UBoardRumorWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);ReplacementSelector.Reset();
}

TSharedRef<SWidget> UBoardRumorWidget::RebuildWidget()
{
    if (WidgetTree && WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    TSharedRef<SVerticalBox> Offers=SNew(SVerticalBox);
    for(int32 I=1;I<=7;++I)
    {
        const auto Item=static_cast<EBoardItem>(I);
        Offers->AddSlot().AutoHeight().Padding(0,2)
        [SNew(SBox).HeightOverride(58)
         [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).ContentPadding(FMargin(12,15))
          .OnClicked_Lambda([this,Item](){
              if(IsShopAvailable() && GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->GetPurchaseBlockReason(Item,ItemToReplace).IsEmpty())
              { UBoardSfxBank::Play(this,TEXT("UIAccept")); BuyItem(Item); }
              return FReply::Handled();
          })
          [SNew(STextBlock).Text_Lambda([this,Item](){return FText::FromString(GetOfferLabel(Item));}).WrapTextAt(500)
           .Font(BoardParchmentStyle::Font(15,true)).ColorAndOpacity(FLinearColor(.98f,.93f,.77f))]]];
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
            .WidthOverride(590.0f)
            .MaxDesiredHeight_Lambda([this]()
            {
                int32 ShopViewportWidth=0,ShopViewportHeight=0;
                if(const auto* Owner=GetOwningPlayer()) Owner->GetViewportSize(ShopViewportWidth,ShopViewportHeight);
                return FOptionalSize(ShopViewportHeight>0 ? FMath::Max(240.f,ShopViewportHeight-32.f) : 700.f);
            })
            [
                SNew(SBoardPixelPanel)
                .BorderImage(&BoardParchmentStyle::PixelPanelFill())
                .BorderBackgroundColor(FLinearColor::White)
                .Padding(FMargin(24.0f, 20.0f))
                [
                    SNew(SScrollBox)
                    +SScrollBox::Slot()
                    [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    [
                        SNew(STextBlock)
                        .Text_Lambda([this](){return FText::FromString(RumorNode.bLocalInn ? TEXT("Local Inn") : TEXT("Villager interaction"));})
                        .Font(BoardParchmentStyle::TitleFont(22))
                        .ColorAndOpacity(BoardParchmentStyle::Ink())
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.0f, 12.0f, 0.0f, 20.0f)
                    [
                        SNew(STextBlock)
                        .Text_Lambda([this](){return GetRumorMessage();})
                        .Font(BoardParchmentStyle::Font(16))
                        .ColorAndOpacity(BoardParchmentStyle::Ink())
                        .WrapTextAt(450.0f)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
                    [SNew(STextBlock).Visibility_Lambda([this](){return HasFoodOffer() ? EVisibility::Visible : EVisibility::Collapsed;})
                     .Text_Lambda([this](){return FoodOfferText();}).WrapTextAt(450)
                     .Font(BoardParchmentStyle::Font(16)).ColorAndOpacity(BoardParchmentStyle::Ink())]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                    [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText())
                     .Visibility_Lambda([this](){return HasFoodOffer() ? EVisibility::Visible : EVisibility::Collapsed;})
                     .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(36,18))
                     .IsEnabled_Lambda([this](){return CanAcceptFoodOffer();})
                     .Text(LOCTEXT("ShareFoodForBani","Share Food for Bani"))
                     .OnClicked_Lambda([this](){ResolveFoodOffer(true);return FReply::Handled();})]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                    [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText())
                     .Visibility_Lambda([this](){return HasFoodOffer() ? EVisibility::Visible : EVisibility::Collapsed;})
                     .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(36,18))
                     .Text(LOCTEXT("KeepFood","Keep your supplies"))
                     .OnClicked_Lambda([this](){ResolveFoodOffer(false);return FReply::Handled();})]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
                    [
                        SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));})
                        .ContentPadding(FMargin(30,16))
                        .Visibility_Lambda([this](){return IsChoicePending() ? EVisibility::Visible : EVisibility::Collapsed;})
                        .IsEnabled_Lambda([this](){return CanPay();})
                        .Text_Lambda([this](){return FText::Format(LOCTEXT("PayForAdvice","Pay {0} Bani"),FText::AsNumber(RumorNode.RumorFoodPrice));})
                        .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));PayFood(); return FReply::Handled();})
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
                    [
                        SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));})
                        .ContentPadding(FMargin(30,16))
                        .Visibility_Lambda([this](){return IsChoicePending() ? EVisibility::Visible : EVisibility::Collapsed;})
                        .IsEnabled_Lambda([this](){const auto* C=GetOwningPlayer<ABoardNavigationController>();return !C || !C->IsTutorialInnInfoRequired();})
                        .Text(LOCTEXT("LeaveConversation","Leave (+2 hours)"))
                        .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));Decline(); return FReply::Handled();})
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                    [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).ContentPadding(FMargin(95,18))
                     .Visibility_Lambda([this](){return IsShopAvailable() ? EVisibility::Visible : EVisibility::Collapsed;})
                     .Text_Lambda([this](){const auto* C=GetOwningPlayer<ABoardNavigationController>();return FText::FromString(bShopOpen ? TEXT("Close shop") : C && C->IsTutorialInnItemRequired() ? TEXT("Trade (tutorial: buy an item)") : TEXT("Trade (optional)"));})
                     .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));ToggleShop();return FReply::Handled();})]
                    + SVerticalBox::Slot().AutoHeight()
                    [SNew(SVerticalBox).Visibility_Lambda([this](){return bShopOpen && IsShopAvailable() ? EVisibility::Visible : EVisibility::Collapsed;})
                     +SVerticalBox::Slot().AutoHeight().Padding(0,4)
                     [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(GetShopSummary());}).ColorAndOpacity(FLinearColor(1,.8f,.4f))]
                     +SVerticalBox::Slot().AutoHeight().Padding(0,4)
                     [SNew(SBox).HeightOverride(58)
                      [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText())
                      .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(12,15))
                      .Text(LOCTEXT("BuyInnFood","Buy 6 Food - 3 Bani"))
                       .OnClicked_Lambda([this](){BuyFood();return FReply::Handled();})]]
                     +SVerticalBox::Slot().AutoHeight().Padding(0,4)
                     [SAssignNew(ReplacementSelector,SComboButton)
                      .OnGetMenuContent_UObject(this,&UBoardRumorWidget::MakeReplacementMenu)
                      .ButtonContent()[SNew(STextBlock).Text_Lambda([this](){return FText::FromString(GetReplacementSelectionLabel());}).WrapTextAt(500)]]
                     +SVerticalBox::Slot().AutoHeight().Padding(0,4)
                     [SNew(STextBlock).Text(LOCTEXT("ReplacementTerms","Pay the listed price; no resale refund. New gear takes the replaced item's equipped slot."))
                      .WrapTextAt(530).ColorAndOpacity(BoardParchmentStyle::Ink())]
                     +SVerticalBox::Slot().AutoHeight().MaxHeight(235)[SNew(SScrollBox)+SScrollBox::Slot()[Offers]]
                     +SVerticalBox::Slot().AutoHeight().Padding(0,4)
                     [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(ShopFeedback);}).WrapTextAt(530).ColorAndOpacity(BoardParchmentStyle::Ink())]]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Right)
                    [
                        SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).TextStyle(&BoardParchmentStyle::ButtonText()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));})
                        .ContentPadding(FMargin(30,16))
                        .Visibility_Lambda([this](){return IsChoicePending() ? EVisibility::Collapsed : EVisibility::Visible;})
                        .IsEnabled_Lambda([this](){const auto* C=GetOwningPlayer<ABoardNavigationController>();return !C || (!C->IsTutorialInnInfoRequired() && !C->IsTutorialInnItemRequired());})
                        .Text(LOCTEXT("Continue", "Continue"))
                        .OnClicked_Lambda([this]()
                        {
                            UBoardSfxBank::Play(this,TEXT("UIAccept"));
                            CloseRumor();
                            return FReply::Handled();
                        })
                    ]
                    ]
                ]
            ]
        ];
}

#undef LOCTEXT_NAMESPACE
