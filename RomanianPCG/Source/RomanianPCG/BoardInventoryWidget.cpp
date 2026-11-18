#include "BoardInventoryWidget.h"
#include "BoardSfxBank.h"
#include "BoardRunSubsystem.h"
#include "BoardNavigationController.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const TCHAR* Names[]={TEXT("Empty"),TEXT("Boots"),TEXT("Shepherd's Staff"),TEXT("Lantern"),TEXT("Garlic"),TEXT("Pelin (wormwood)"),TEXT("Iron Cross"),TEXT("Martisor")};
const TCHAR* Effects[]={TEXT(""),
    TEXT("Rain + Forest/Marsh: -1 base time."),
    TEXT("Farm/Hills/Marsh: -1 base time; Boots + Rain + Marsh: staff -2."),
    TEXT("Heavy Fog: -1 base time on non-Rest travel."),
    TEXT("Evening + seeded Strigoi + BurialGround: prevents -1 Food. With Pelin + active Iele: +1 Food, +1 deadline day once."),
    TEXT("Evening + seeded Iele + Crossroads: prevents retreat. Iele resolve once per node, including after returning. With Garlic + active Strigoi: blessing once."),
    TEXT("Forest + Heavy Fog + Afternoon/Evening + seeded Muma: prevents +2 time on next non-Rest move, after hunger."),
    TEXT("Farm + departure Morning: positive Food reward +1; protects reward from being blocked. With no reward, prevents -1 Food. Equip in either slot.")};
FText Text(const FString& S) { return FText::FromString(S); }
const FLinearColor Gold(1.f,.74f,.36f);
}

UBoardInventoryWidget::UBoardInventoryWidget(const FObjectInitializer& Initializer):Super(Initializer)
{
    // Hard references ensure these imported assets are included when cooked.
    const TCHAR* Paths[]={
        TEXT("/Game/RomanianPCG/Art/ThirdParty/pngwing/ICON_boots_temp"),
        TEXT("/Game/RomanianPCG/Art/ThirdParty/pngwing/ICON_sheperdsStaff_temp"),
        TEXT("/Game/RomanianPCG/Art/ThirdParty/pngwing/ICON_lantern_temp"),
        TEXT("/Game/RomanianPCG/Art/ThirdParty/pngwing/ICON_garlic_temp"),
        TEXT("/Game/RomanianPCG/Art/ThirdParty/pngwing/ICON_wormwood_temp"),
        TEXT("/Game/RomanianPCG/Art/ThirdParty/pngwing/ICON_ironCross_temp"),
        TEXT("/Game/RomanianPCG/Art/ThirdParty/pngwing/ICON_martisor_temp")};
    for (const auto* Path:Paths) { ConstructorHelpers::FObjectFinder<UTexture2D> Asset(Path); Textures.Add(Asset.Object); }
}
UBoardRunSubsystem* UBoardInventoryWidget::Run() const
{ return GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardRunSubsystem>() : nullptr; }
bool UBoardInventoryWidget::CanEdit() const
{
    const auto* C=GetOwningPlayer<ABoardNavigationController>();
    return Run() && Run()->CanEditEquipment() && C && C->IsNavigationReady() && !C->IsTravelling()
        && !C->IsRumorOpen() && !C->IsRecoveryOpen() && !C->IsTimeTransitionPaused();
}
void UBoardInventoryWidget::ToggleInventory()
{
    bOpen=!bOpen;
    UBoardSfxBank::Play(this, bOpen ? TEXT("BackpackOpen") : TEXT("BackpackClose"));
}
void UBoardInventoryWidget::SelectItem(EBoardItem Item)
{
    if (Item<=EBoardItem::None || Item>EBoardItem::Martisor || !Run() || !Run()->GetState().OwnedItems.Contains(Item)) return;
    Selected=Item;
    Feedback=FString::Printf(TEXT("Selected %s. Choose slot 1 or 2. %s"),Names[int32(Item)],Effects[int32(Item)]);
}
bool UBoardInventoryWidget::EquipSelected(int32 SlotIndex)
{
    const bool OK=CanEdit() && Selected!=EBoardItem::None && Run()->EquipItem(SlotIndex,Selected);
    Feedback=OK ? FString::Printf(TEXT("%s equipped in slot %d. Travel quotes updated immediately."),Names[int32(Selected)],SlotIndex+1)
        : TEXT("Equipment unchanged. Wait for the current movement or decision to finish.");

    if (OK && Selected>=EBoardItem::Garlic) Feedback+=FString(TEXT(" "))+Effects[int32(Selected)];
    UBoardSfxBank::Play(this, OK ? TEXT("ItemEquipped") : TEXT("UIReject"));
    return OK;
}
bool UBoardInventoryWidget::ClearSlot(int32 SlotIndex)
{
    const bool OK=CanEdit() && Run()->EquipItem(SlotIndex,EBoardItem::None);
    Feedback=OK ? FString::Printf(TEXT("Slot %d cleared. Travel quotes updated immediately."),SlotIndex+1)
        : TEXT("Equipment unchanged. Wait for the current movement or decision to finish.");
    return OK;
}
const FSlateBrush* UBoardInventoryWidget::Icon(EBoardItem Item) const
{ const int32 I=int32(Item)-1; return Brushes.IsValidIndex(I) ? &Brushes[I] : FCoreStyle::Get().GetBrush("NoBrush"); }
FText UBoardInventoryWidget::ItemLabel(EBoardItem Item) const
{
    FString S=Names[int32(Item)];
    if (Selected==Item) S+=TEXT("  [Selected]");
    if (Run() && Run()->GetEquippedItem(0)==Item) S+=TEXT("  [Slot 1]");
    if (Run() && Run()->GetEquippedItem(1)==Item) S+=TEXT("  [Slot 2]");
    return Text(S);
}
bool UBoardInventoryWidget::BlocksBoardPointer() const
{
    // Slate hover includes descendants and accounts for DPI/windowed PIE offsets.
    const auto Over=[](const TSharedPtr<SWidget>& W) { return W && W->IsHovered(); };
    return Over(Dock) || (bOpen && Over(Panel));
}
void UBoardInventoryWidget::ReleaseSlateResources(bool bReleaseChildren)
{ Super::ReleaseSlateResources(bReleaseChildren); Dock.Reset(); Panel.Reset(); }

TSharedRef<SWidget> UBoardInventoryWidget::MakeSlot(int32 SlotIndex)
{
    return SNew(SBox).WidthOverride(100).HeightOverride(100)
    [SNew(SButton).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(5)
     .ToolTipText(Text(FString::Printf(TEXT("Equipped slot %d. Open inventory to replace or clear."),SlotIndex+1)))
     .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));bOpen=true;return FReply::Handled();})
     [SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
      [SNew(STextBlock).Text(Text(FString::Printf(TEXT("Slot %d"),SlotIndex+1))).ColorAndOpacity(Gold)]
      +SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center)
      [SNew(SBox).WidthOverride(60).HeightOverride(60)
       [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
        [SNew(SImage).Image_Lambda([this,SlotIndex](){return Icon(Run() ? Run()->GetEquippedItem(SlotIndex) : EBoardItem::None);})]]]
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
      [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",11))
       .Text_Lambda([this,SlotIndex](){const auto Item=Run() ? Run()->GetEquippedItem(SlotIndex) : EBoardItem::None;
           return Text(Item==EBoardItem::Staff ? TEXT("Staff") : Item==EBoardItem::Pelin ? TEXT("Pelin") : Names[int32(Item)]);})]]];
}

TSharedRef<SWidget> UBoardInventoryWidget::RebuildWidget()
{
    Brushes.SetNum(Textures.Num());
    for (int32 I=0;I<Textures.Num();++I)
    {
        auto& B=Brushes[I]; B.SetResourceObject(Textures[I]); B.DrawAs=ESlateBrushDrawType::Image;
        const auto* T=Textures[I].Get();
        B.ImageSize=T ? FVector2D(T->GetSizeX(),T->GetSizeY()) : FVector2D(48,48);
    }
    const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    TSharedRef<SVerticalBox> Rows=SNew(SVerticalBox);
    for (int32 I=1;I<=7;++I)
    {
        const auto Item=static_cast<EBoardItem>(I);
        Rows->AddSlot().AutoHeight().Padding(0,2)
        [SNew(SButton).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(FMargin(8,4))
         .Visibility_Lambda([this,Item](){return Run() && Run()->GetState().OwnedItems.Contains(Item) ? EVisibility::Visible : EVisibility::Collapsed;})
         .ButtonColorAndOpacity_Lambda([this,Item](){return Selected==Item ? FLinearColor(.36f,.24f,.09f) : FLinearColor(.065f,.085f,.1f);})
         .OnClicked_Lambda([this,Item](){UBoardSfxBank::Play(this,TEXT("UIAccept"));SelectItem(Item);return FReply::Handled();})
         [SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)
          [SNew(SBox).WidthOverride(48).HeightOverride(48)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SImage).Image(Icon(Item))]]]
          +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
          [SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([this,Item](){return ItemLabel(Item);})
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",15)).ColorAndOpacity(Gold)]
           +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Text(Effects[I])).WrapTextAt(560)
            .Font(FCoreStyle::GetDefaultFontStyle("Regular",13)).ColorAndOpacity(FLinearColor::White)]]]];
    }
    TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
    for (int32 SlotIndex=0;SlotIndex<2;++SlotIndex)
    {
        Actions->AddSlot().FillWidth(1).Padding(0,0,6,0)
        [SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight()[SNew(SButton).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(8)
          .IsEnabled_Lambda([this](){return CanEdit() && Selected!=EBoardItem::None && Run()->GetState().OwnedItems.Contains(Selected);})
          .Text(Text(FString::Printf(TEXT("Equip into slot %d"),SlotIndex+1)))
          .OnClicked_Lambda([this,SlotIndex](){UBoardSfxBank::Play(this,TEXT("UIAccept"));EquipSelected(SlotIndex);return FReply::Handled();})]
         +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[SNew(SButton).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown)
          .IsEnabled_Lambda([this](){return CanEdit();})
          .Text(Text(FString::Printf(TEXT("Unequip slot %d"),SlotIndex+1)))
          .OnClicked_Lambda([this,SlotIndex](){UBoardSfxBank::Play(this,TEXT("UIAccept"));ClearSlot(SlotIndex);return FReply::Handled();})]];
    }
    return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(18)
    [SNew(SVerticalBox)
     +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
     [SAssignNew(Panel,SBox).WidthOverride(700).MaxDesiredHeight(620)
      .Visibility_Lambda([this](){return bOpen ? EVisibility::Visible : EVisibility::Collapsed;})
      [SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.022f,.030f,.037f,.98f)).Padding(12)
       [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Text(TEXT("Backpack / Equipment")))
         .Font(FCoreStyle::GetDefaultFontStyle("Bold",20)).ColorAndOpacity(Gold)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,6)[SNew(STextBlock)
         .Text_Lambda([this](){return Text(Run() ? FString::Printf(TEXT("%s%d / %d owned (includes equipped) | 2 slots | Free idle swaps"),
             Run()->GetState().bDebugInventoryActive ? TEXT("DEBUG INVENTORY ACTIVE | ") : TEXT(""),Run()->GetState().OwnedItems.Num(),Run()->GetOwnedItemCapacity()) : TEXT(""));}).ColorAndOpacity(FLinearColor::White)]
        +SVerticalBox::Slot().FillHeight(1).MaxHeight(440)[SNew(SScrollBox)+SScrollBox::Slot()[Rows]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,6)[Actions]
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([this](){return Text(CanEdit() ? Feedback : TEXT("Read only during travel, transitions or pending decisions."));})
         .WrapTextAt(670).Font(FCoreStyle::GetDefaultFontStyle("Regular",13)).ColorAndOpacity(Gold)]]]]
     +SVerticalBox::Slot().AutoHeight()
     [SAssignNew(Dock,SHorizontalBox)
      +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(150).HeightOverride(126)
       [SNew(SButton).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(8)
        .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));ToggleInventory();return FReply::Handled();})
        [SNew(STextBlock).Text_Lambda([this](){return Text(bOpen ? TEXT("BACKPACK\nClose") : TEXT("BACKPACK\nOpen"));})
         .Justification(ETextJustify::Center).Font(FCoreStyle::GetDefaultFontStyle("Bold",14)).ColorAndOpacity(Gold)]]]
      +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8,0,0,0)[MakeSlot(0)]
      +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8,0,0,0)[MakeSlot(1)]]];
}
