#pragma once
#include "Blueprint/UserWidget.h"
#include "BoardNavigationTypes.h"
#include "Styling/SlateBrush.h"
#include "BoardInventoryWidget.generated.h"

class UBoardRunSubsystem;
class UTexture2D;
class SWidget;

// Native Slate presentation follows the existing board decision widgets.
UCLASS()
class UBoardInventoryWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UBoardInventoryWidget(const FObjectInitializer& Initializer);
    bool BlocksBoardPointer() const;
    void ResetBackpackTutorialActions() { bTutorialOpened=false; bTutorialEquipped=false; }
    bool HasFinishedBackpackTutorialActions() const { return bTutorialOpened && bTutorialEquipped; }
    void ResetJournalTutorialAction() { bTutorialJournalOpened=false; }
    bool HasOpenedJournalForTutorial() const { return bTutorialJournalOpened; }
    UFUNCTION(BlueprintCallable, Category="Board UI|Inventory")
    void ToggleInventory();
    UFUNCTION(BlueprintCallable, Category="Board UI|Inventory")
    void SelectItem(EBoardItem Item);
    UFUNCTION(BlueprintCallable, Category="Board UI|Inventory")
    bool EquipSelected(int32 SlotIndex);
    UFUNCTION(BlueprintCallable, Category="Board UI|Inventory")
    bool ClearSlot(int32 SlotIndex);
    UFUNCTION(BlueprintPure, Category="Board UI|Inventory")
    bool IsInventoryOpen() const { return bOpen; }
    UFUNCTION(BlueprintPure, Category="Board UI|Inventory")
    EBoardItem GetSelectedItem() const { return Selected; }
    UFUNCTION(BlueprintPure, Category="Board UI|Inventory")
    FString GetInventoryFeedback() const { return Feedback; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
private:
    UBoardRunSubsystem* Run() const;
    bool CanEdit() const;
    const FSlateBrush* Icon(EBoardItem Item) const;
    FText ItemLabel(EBoardItem Item) const;
    TSharedRef<SWidget> MakeSlot(int32 SlotIndex);
    UPROPERTY()
    TArray<TObjectPtr<UTexture2D>> Textures;
    TArray<FSlateBrush> Brushes;
    UPROPERTY() TObjectPtr<UTexture2D> BackpackTexture;
    FSlateBrush BackpackBrush;
    UPROPERTY() TObjectPtr<UTexture2D> JournalButtonTexture;
    UPROPERTY() TObjectPtr<UTexture2D> JournalPanelTexture;
    FSlateBrush JournalButtonBrush;
    FSlateBrush JournalPanelBrush;
    FString JournalNotes(int32 Column) const;
    TSharedRef<SWidget> MakeJournalPage(int32 Column) const;
    bool bJournalOpen=false;
    TSharedPtr<class SBox> JournalLeftContent;
    TSharedPtr<class SBox> JournalRightContent;
    TSharedPtr<SWidget> JournalDock;
    TSharedPtr<SWidget> JournalPanel;
    TSharedPtr<SWidget> Dock;
    TSharedPtr<SWidget> Panel;
    bool bOpen=false;
    bool bTutorialOpened=false;
    bool bTutorialEquipped=false;
    bool bTutorialJournalOpened=false;
    EBoardItem Selected=EBoardItem::None;
    FString Feedback=TEXT("Select an owned item, then choose slot 1 or 2. Equipped items count toward capacity.");
};
