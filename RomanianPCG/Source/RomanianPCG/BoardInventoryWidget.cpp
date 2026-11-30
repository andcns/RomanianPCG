#include "BoardInventoryWidget.h"
#include "BoardParchmentStyle.h"
#include "BoardTextSettings.h"
#include "BoardSfxBank.h"
#include "BoardRunSubsystem.h"
#include "BoardNavigationController.h"
#include "BoardRunPresentation.h"
#include "Engine/Font.h"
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

UFont* JournalHandwriting()
{
    static UFont* Font=LoadObject<UFont>(nullptr,
        TEXT("/Game/RomanianPCG/UI/Fonts/Tomatoes-O8L8_Font.Tomatoes-O8L8_Font"));
    if(Font && !Font->IsRooted()) Font->AddToRoot();
    return Font;
}

FSlateFontInfo JournalHeadingFont()
{
    UFont* Handwriting=JournalHandwriting();
    FSlateFontInfo Font=Handwriting ? FSlateFontInfo(Handwriting,22) : BoardParchmentStyle::TitleFont(21);
    // Tomatoes has no separate bold asset; a fine ink-coloured outline thickens its strokes.
    if(Handwriting)
    {
        Font.OutlineSettings.OutlineSize=1;
        Font.OutlineSettings.OutlineColor=FLinearColor(.09f,.14f,.35f);
    }
    return Font;
}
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
    ConstructorHelpers::FObjectFinder<UTexture2D> BackpackAsset(TEXT("/Game/RomanianPCG/UI/UI_Backpack"));
    BackpackTexture=BackpackAsset.Object;
    BackpackBrush.SetResourceObject(BackpackTexture);
    BackpackBrush.ImageSize=FVector2D(206.f,206.f);
    BackpackBrush.DrawAs=ESlateBrushDrawType::Image;
    static ConstructorHelpers::FObjectFinder<UTexture2D> JournalButton(TEXT("/Game/RomanianPCG/UI/UI_Journal_Btn"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> JournalPanelAsset(TEXT("/Game/RomanianPCG/UI/UI_Journal_Panel"));
    JournalButtonTexture=JournalButton.Object; JournalPanelTexture=JournalPanelAsset.Object;
    JournalButtonBrush.SetResourceObject(JournalButtonTexture);
    JournalButtonBrush.ImageSize=FVector2D(230.f,230.f);JournalButtonBrush.DrawAs=ESlateBrushDrawType::Image;
    JournalPanelBrush.SetResourceObject(JournalPanelTexture);
    JournalPanelBrush.ImageSize=FVector2D(480.f,650.f);JournalPanelBrush.DrawAs=ESlateBrushDrawType::Image;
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
    if(bOpen) bTutorialOpened=true;
    UBoardSfxBank::Play(this, bOpen ? TEXT("BackpackOpen") : TEXT("BackpackClose"));
}
void UBoardInventoryWidget::SelectItem(EBoardItem Item)
{
    if (Item<=EBoardItem::None || Item>EBoardItem::Martisor || !Run() || !Run()->GetState().OwnedItems.Contains(Item)) return;
    Selected=Item;
    Feedback=FString::Printf(TEXT("%s selected. Choose an equipment slot."),Names[int32(Item)]);
}
bool UBoardInventoryWidget::EquipSelected(int32 SlotIndex)
{
    const bool OK=CanEdit() && Selected!=EBoardItem::None && Run()->EquipItem(SlotIndex,Selected);
    Feedback=OK ? FString::Printf(TEXT("%s equipped in slot %d. Travel quotes updated immediately."),Names[int32(Selected)],SlotIndex+1)
        : (Run() && !Run()->HasEquipmentSwapAvailable() ? TEXT("One equipment swap per turn. Travel to another stop before swapping again.")
            : TEXT("Equipment unchanged. Wait for the current movement or decision to finish."));

    if(OK && bOpen) { bTutorialEquipped=true; bOpen=false; }
    // Detailed item effects remain available in item tooltips.
    UBoardSfxBank::Play(this, OK ? TEXT("ItemEquipped") : TEXT("UIReject"));
    return OK;
}
bool UBoardInventoryWidget::ClearSlot(int32 SlotIndex)
{
    const bool OK=CanEdit() && Run()->EquipItem(SlotIndex,EBoardItem::None);
    Feedback=OK ? FString::Printf(TEXT("Slot %d cleared. Travel quotes updated immediately."),SlotIndex+1)
        : (Run() && !Run()->HasEquipmentSwapAvailable() ? TEXT("One equipment swap per turn. Travel to another stop before swapping again.")
            : TEXT("Equipment unchanged. Wait for the current movement or decision to finish."));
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
    return Over(Dock) || (bOpen && Over(Panel)) || Over(JournalDock) || (bJournalOpen && Over(JournalPanel));
}
void UBoardInventoryWidget::ReleaseSlateResources(bool bReleaseChildren)
{ Super::ReleaseSlateResources(bReleaseChildren); Dock.Reset(); Panel.Reset(); JournalDock.Reset(); JournalPanel.Reset(); JournalLeftContent.Reset(); JournalRightContent.Reset(); }

FString UBoardInventoryWidget::JournalNotes(int32 Column) const
{
    const auto* R=Run();
    const auto* Copy=GetDefault<UBoardTextSettings>();
    if(!R || R->GetState().KnownRumorNodeIDs.IsEmpty())
        return Column==0 ? Copy->NoNotes : FString();
    const auto& State=R->GetState();
    FString Page;
    TSet<FString> SeenNotes;
    for(int32 NodeID:State.KnownRumorNodeIDs)
    {
        const bool bPaid=State.EventHistory.ContainsByPredicate([NodeID](const auto& E)
            {return E.NodeID==NodeID && E.Type==EBoardRunEventType::RumorPaid;});
        if(bPaid != (Column==0)) continue;
        FString Hint;
        if(bPaid)
        {
            const FBoardVillagerAdvice* Advice=State.PaidVillagerAdvice.FindByPredicate(
                [NodeID](const FBoardVillagerAdvice& A){return A.NodeID==NodeID;});
            Hint=Advice ? (Advice->JournalText.IsEmpty() ? Advice->Text : Advice->JournalText)
                : FBoardRunPresentation::PaidVillagerText(State,NodeID);
            if(Advice && Advice->TargetNodeID!=INDEX_NONE)
            {
                // Single short environmental notes, not forecasts or cost estimates.
                switch(Advice->Terrain)
                {
                case EBoardTerrain::Rest: Hint=TEXT("Rest stops use no travel food"); break;
                case EBoardTerrain::FarmFields:
                    Hint=Advice->Weather==EBoardWeather::Rain && Advice->Phase==EBoardTimePhase::Afternoon
                        ? TEXT("Rainy afternoons demand extra time and food")
                        : TEXT("Rain can make farm paths costlier");
                    break;
                case EBoardTerrain::Hills: Hint=TEXT("Rain or fog raises hill journey costs"); break;
                case EBoardTerrain::MountainPath: Hint=TEXT("Poor weather slows mountain paths"); break;
                case EBoardTerrain::Marshland: Hint=TEXT("Rain makes marsh crossings slower"); break;
                case EBoardTerrain::Forest: Hint=TEXT("Rain or fog raises forest costs"); break;
                default: Hint=TEXT("Rain or fog can raise journey costs"); break;
                }
            }
            else if(!Advice || Advice->JournalText.IsEmpty())
            {
                Hint=TEXT("Rain or fog can increase journey cost");
            }
        }
        else
        {
            const FString Title=FBoardRunPresentation::VillagerTutorialTitle(State,NodeID);
            if(Title.Contains(TEXT("garlic"),ESearchCase::IgnoreCase)) Hint=Copy->GarlicHint;
            else if(Title.Contains(TEXT("crossroads"),ESearchCase::IgnoreCase)) Hint=Copy->PelinHint;
            else if(Title.Contains(TEXT("fog"),ESearchCase::IgnoreCase)) Hint=Copy->IronCrossHint;
            else if(Title.Contains(TEXT("protections"),ESearchCase::IgnoreCase)) Hint=Copy->BlessingHint;
            else if(Title.Contains(TEXT("close"),ESearchCase::IgnoreCase)) Hint=Copy->EquipmentHint;
            else Hint=Copy->GeneralHint;
        }
        TArray<FString> IndividualNotes;
        Hint.ParseIntoArray(IndividualNotes,TEXT("\n\n"),true);
        if(IndividualNotes.IsEmpty()) IndividualNotes.Add(Hint);
        for(const FString& Note : IndividualNotes)
        {
            // The handwriting font cannot render punctuation or bullets consistently.
            FString Safe;
            for(const TCHAR Ch:Note)
            {
                const bool bLetter=(Ch>=TEXT('A') && Ch<=TEXT('Z')) || (Ch>=TEXT('a') && Ch<=TEXT('z'));
                if(bLetter || (Ch>=TEXT('0') && Ch<=TEXT('9'))) Safe.AppendChar(Ch);
                else if(!Safe.IsEmpty() && !Safe.EndsWith(TEXT(" "))) Safe.AppendChar(TEXT(' '));
            }
            Safe.TrimStartAndEndInline();
            // Two villagers can repeat the same clue. Record it only once per page.
            if(Safe.IsEmpty() || SeenNotes.Contains(Safe)) continue;
            SeenNotes.Add(Safe);
            if(!Page.IsEmpty()) Page+=TEXT("\n\n");
            Page+=Safe;
        }
    }
    return Page;
}

TSharedRef<SWidget> UBoardInventoryWidget::MakeJournalPage(int32 Column) const
{
    UFont* Handwriting=JournalHandwriting();
    const FSlateFontInfo Font=Handwriting ? FSlateFontInfo(Handwriting,19) : BoardParchmentStyle::Font(19);
    TArray<FString> Entries;
    JournalNotes(Column).ParseIntoArray(Entries,TEXT("\n\n"),true);
    TSharedRef<SVerticalBox> Page=SNew(SVerticalBox);
    const FSlateBrush* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    for(int32 I=0;I<Entries.Num();++I)
    {
        if(I>0)
        {
            Page->AddSlot().AutoHeight().Padding(0,14,0,14)
            [SNew(SBox).HeightOverride(1)
             [SNew(SBorder).BorderImage(White)
              .BorderBackgroundColor(FLinearColor(.10f,.19f,.39f,.45f))]];
        }
        Page->AddSlot().AutoHeight()
        [SNew(STextBlock).Text(FText::FromString(Entries[I]))
         .AutoWrapText(true).Font(Font).ColorAndOpacity(FLinearColor(.10f,.19f,.39f))];
    }
    return Page;
}

TSharedRef<SWidget> UBoardInventoryWidget::MakeSlot(int32 SlotIndex)
{
    // Only the equipped icon is visible; empty slots intentionally contain no label.
    // The ornate slot artwork reads narrower than its nominal brush bounds.
    // Give it additional horizontal room for a visually square frame.
    return SNew(SBox).WidthOverride(145).HeightOverride(125).HAlign(HAlign_Center)
    [SNew(SBox).WidthOverride(125).HeightOverride(125)
     [SNew(SButton).ButtonStyle(&BoardParchmentStyle::SlotButton()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(12)
     .HAlign(HAlign_Center).VAlign(VAlign_Center)
     .ToolTipText(Text(FString::Printf(TEXT("Equipment slot %d. Open backpack to edit."),SlotIndex+1)))
     .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));bOpen=true;bTutorialOpened=true;return FReply::Handled();})
     [SNew(SBox).WidthOverride(92).HeightOverride(92)
      [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
       [SNew(SImage).Image_Lambda([this,SlotIndex](){return Icon(Run() ? Run()->GetEquippedItem(SlotIndex) : EBoardItem::None);})]]]]];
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
    // Two columns of equal-sized square tiles. Bind by owned-item index so newly
    // purchased gear immediately fills the next available tile without rebuilding.
    TSharedRef<SVerticalBox> Rows=SNew(SVerticalBox);
    for(int32 Row=0;Row<4;++Row)
    {
        TSharedRef<SHorizontalBox> GridRow=SNew(SHorizontalBox);
        for(int32 Col=0;Col<2;++Col)
        {
            const int32 Index=Row*2+Col;
            GridRow->AddSlot().AutoWidth().Padding(4)
            [SNew(SBox).WidthOverride(170).HeightOverride(170)
             .Visibility_Lambda([this,Index](){return Index<4 || (Run() && Run()->GetState().bDebugInventoryActive && Run()->GetState().OwnedItems.IsValidIndex(Index)) ? EVisibility::Visible : EVisibility::Collapsed;})
             [SNew(SButton).ButtonStyle(&BoardParchmentStyle::SlotButton()).IsFocusable(false)
              .ButtonColorAndOpacity_Lambda([this,Index](){return Run() && Run()->GetState().OwnedItems.IsValidIndex(Index) ? FLinearColor::White : FLinearColor(.55f,.55f,.55f,.78f);})
              .ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(FMargin(10,8))
              .HAlign(HAlign_Center).VAlign(VAlign_Center)
              .OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));})
              .ToolTipText_Lambda([this,Index](){
                  const auto* R=Run();
                  if(!R || !R->GetState().OwnedItems.IsValidIndex(Index)) return FText::GetEmpty();
                  return Text(Effects[int32(R->GetState().OwnedItems[Index])]);
              })
              .OnClicked_Lambda([this,Index](){
                  if(const auto* R=Run();R && R->GetState().OwnedItems.IsValidIndex(Index))
                      SelectItem(R->GetState().OwnedItems[Index]);
                  UBoardSfxBank::Play(this,TEXT("UIAccept"));
                  return FReply::Handled();
              })
              [SNew(SVerticalBox)
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
               [SNew(SBox).WidthOverride(88).HeightOverride(88)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                 [SNew(SImage).Image_Lambda([this,Index](){
                     const auto* R=Run();
                     return R && R->GetState().OwnedItems.IsValidIndex(Index)
                         ? Icon(R->GetState().OwnedItems[Index]) : FCoreStyle::Get().GetBrush("NoBrush");
                 })]]]
               +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,6,0,0)
               [SNew(STextBlock).Text_Lambda([this,Index](){
                   const auto* R=Run();
                   return R && R->GetState().OwnedItems.IsValidIndex(Index)
                       ? Text(Names[int32(R->GetState().OwnedItems[Index])]) : FText::GetEmpty();
               }).Font(BoardParchmentStyle::Font(13,true))
                .ColorAndOpacity(BoardParchmentStyle::Ink()).Justification(ETextJustify::Center)
                .WrapTextAt(140)]]]];
        }
        Rows->AddSlot().AutoHeight()[GridRow];
    }
    TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
    for (int32 SlotIndex=0;SlotIndex<2;++SlotIndex)
    {
        Actions->AddSlot().FillWidth(1).Padding(2,0,2,0)
        [SNew(SBox).HeightOverride(54)
         [SNew(SButton).ButtonStyle(&BoardParchmentStyle::Button()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(FMargin(12,14))
          .HAlign(HAlign_Center).VAlign(VAlign_Center)
          .IsEnabled_Lambda([this,SlotIndex](){return CanEdit() && Selected!=EBoardItem::None && Run()->GetState().OwnedItems.Contains(Selected)
              && (Run()->HasEquipmentSwapAvailable() || Run()->GetEquippedItem(SlotIndex)==Selected);})
          .Text(Text(FString::Printf(TEXT("Equip slot %d"),SlotIndex+1)))
          .OnClicked_Lambda([this,SlotIndex](){UBoardSfxBank::Play(this,TEXT("UIAccept"));EquipSelected(SlotIndex);return FReply::Handled();})]];
    }
    return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(18)
    [SNew(SScaleBox).Stretch(EStretch::UserSpecified).UserSpecifiedScale(.85f)
     [SNew(SVerticalBox)
     +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
     [SAssignNew(Panel,SBox).WidthOverride(384).MinDesiredHeight(470).MaxDesiredHeight(620)
      .Visibility_Lambda([this](){return bOpen ? EVisibility::Visible : EVisibility::Collapsed;})
      [SNew(SBoardPixelPanel).BorderImage(&BoardParchmentStyle::PixelPanelFill()).BorderBackgroundColor(FLinearColor::White).Padding(12)
       [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Text_Lambda([](){return Text(GetDefault<UBoardTextSettings>()->BackpackHeading);})
         .Font(BoardParchmentStyle::TitleFont(20)).ColorAndOpacity(BoardParchmentStyle::Ink())]

        +SVerticalBox::Slot().FillHeight(1).MaxHeight(440)[SNew(SScrollBox)+SScrollBox::Slot()[SNew(SBox).HAlign(HAlign_Center)[Rows]]]
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,4)[SNew(STextBlock)
         .Text_Lambda([this](){return Text(Run() && Run()->HasEquipmentSwapAvailable()
             ? TEXT("Equipment swaps: 1 remaining this turn") : TEXT("Equipment swaps: 0 remaining - travel to refresh"));})
         .Justification(ETextJustify::Center).WrapTextAt(330).Font(BoardParchmentStyle::Font(13)).ColorAndOpacity(BoardParchmentStyle::Ink())]
        +SVerticalBox::Slot().AutoHeight().Padding(0,6)[Actions]
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Text_Lambda([this](){return Text(CanEdit() ? Feedback : TEXT("Read only during travel, transitions or pending decisions."));})
         .Justification(ETextJustify::Center).WrapTextAt(325).Font(BoardParchmentStyle::Font(13)).ColorAndOpacity(BoardParchmentStyle::Ink())]]]]
     +SVerticalBox::Slot().AutoHeight()
     [SAssignNew(Dock,SHorizontalBox)
      +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(210).HeightOverride(210)
       [SNew(SButton).ButtonStyle(&BoardParchmentStyle::IconButton()).OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));}).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ContentPadding(1)
        .OnClicked_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIAccept"));ToggleInventory();return FReply::Handled();})
        [SNew(SImage).Image(&BackpackBrush).ToolTipText(Text(TEXT("Open or close backpack")))]]]
      +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8,0,0,0)[MakeSlot(0)]
      +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8,0,0,0)[MakeSlot(1)]]]]
    +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(18)
    [SNew(SScaleBox).Stretch(EStretch::UserSpecified).UserSpecifiedScale(.85f)
     [SNew(SVerticalBox)
     +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
     [SAssignNew(JournalPanel,SBox).WidthOverride(720).HeightOverride(570)
      .Visibility_Lambda([this](){return bJournalOpen ? EVisibility::Visible : EVisibility::Collapsed;})
      [SNew(SBorder).BorderImage(&JournalPanelBrush).Padding(FMargin(86,72,68,64))
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1.f).Padding(0,0,24,0)
        [SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
         [SNew(STextBlock).Text_Lambda([](){return Text(GetDefault<UBoardTextSettings>()->JournalLeftTitle);})
          .Font(JournalHeadingFont()).ColorAndOpacity(FLinearColor(.09f,.14f,.35f))]
         +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,3,0,16)
         [SNew(SBox).WidthOverride(110).HeightOverride(2)
          [SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.09f,.14f,.35f))]]
         +SVerticalBox::Slot().FillHeight(1.f)
         [SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(JournalLeftContent,SBox)[MakeJournalPage(0)]]]]
        +SHorizontalBox::Slot().FillWidth(1.f).Padding(24,0,0,0)
        [SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
         [SNew(STextBlock).Text_Lambda([](){return Text(GetDefault<UBoardTextSettings>()->JournalRightTitle);})
          .Font(JournalHeadingFont()).ColorAndOpacity(FLinearColor(.09f,.14f,.35f))]
         +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,3,0,16)
         [SNew(SBox).WidthOverride(120).HeightOverride(2)
          [SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.09f,.14f,.35f))]]
         +SVerticalBox::Slot().FillHeight(1.f)
         [SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(JournalRightContent,SBox)[MakeJournalPage(1)]]]]]]]
     +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
     [SAssignNew(JournalDock,SBox).WidthOverride(245).HeightOverride(245)
      [SNew(SButton).ButtonStyle(&BoardParchmentStyle::IconButton()).ClickMethod(EButtonClickMethod::MouseDown)
       .ContentPadding(1).HAlign(HAlign_Center).VAlign(VAlign_Center).IsFocusable(false)
       .OnHovered_Lambda([this](){UBoardSfxBank::Play(this,TEXT("UIHover"));})
       .OnClicked_Lambda([this](){bJournalOpen=!bJournalOpen;if(bJournalOpen){bTutorialJournalOpened=true;if(JournalLeftContent.IsValid())JournalLeftContent->SetContent(MakeJournalPage(0));if(JournalRightContent.IsValid())JournalRightContent->SetContent(MakeJournalPage(1));}UBoardSfxBank::Play(this,TEXT("UIAccept"));return FReply::Handled();})
       [SNew(SImage).Image(&JournalButtonBrush).ToolTipText(Text(TEXT("Open or close travel journal")))]]]]];
}
