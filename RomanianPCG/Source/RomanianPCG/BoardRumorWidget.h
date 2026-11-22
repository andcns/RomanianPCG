#pragma once

#include "Blueprint/UserWidget.h"
#include "BoardNavigationTypes.h"
#include "BoardRumorWidget.generated.h"

UCLASS(Blueprintable)
class UBoardRumorWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetRumorNode(const FBoardNavigationNode& Node) { RumorNode = Node; }
    void SetRumorResult(const FBoardRumorResult& Result) { RumorResult = Result; }

    UFUNCTION(BlueprintPure, Category="Rumor")
    bool WasInformationGained() const { return RumorResult.bInformationGained; }
    UFUNCTION(BlueprintPure, Category="Rumor")
    FText GetRumorMessage() const;

    UFUNCTION(BlueprintPure, Category="Rumor|Shop")
    bool IsShopAvailable() const;
    UFUNCTION(BlueprintCallable, Category="Rumor|Shop")
    void ToggleShop();
    UFUNCTION(BlueprintCallable, Category="Rumor|Shop")
    bool SelectItemToReplace(EBoardItem Item);
    UFUNCTION(BlueprintPure, Category="Rumor|Shop")
    EBoardItem GetItemToReplace() const { return ItemToReplace; }
    UFUNCTION(BlueprintPure, Category="Rumor|Shop")
    FString GetReplacementSelectionLabel() const;
    UFUNCTION(BlueprintCallable, Category="Rumor|Shop")
    bool BuyItem(EBoardItem Item);
    bool BuyFood();
    UFUNCTION(BlueprintPure, Category="Rumor|Shop")
    FString GetShopSummary() const;
    UFUNCTION(BlueprintPure, Category="Rumor|Shop")
    FString GetOfferLabel(EBoardItem Item) const;
protected:
    bool bShopOpen=false;
    FString ShopFeedback;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    FBoardNavigationNode RumorNode;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    FBoardRumorResult RumorResult;

    UFUNCTION(BlueprintCallable, Category="Rumor")
    void CloseRumor();
    UFUNCTION(BlueprintPure, Category="Rumor")
    bool IsChoicePending() const { return !RumorResult.bResolved && RumorNode.RumorFoodPrice>0; }
    UFUNCTION(BlueprintPure, Category="Rumor")
    bool CanPay() const;
    UFUNCTION(BlueprintCallable, Category="Rumor")
    void PayFood();
    UFUNCTION(BlueprintCallable, Category="Rumor")
    void Decline();
    bool HasFoodOffer() const;
    bool CanAcceptFoodOffer() const;
    FText FoodOfferText() const;
    void ResolveFoodOffer(bool bAccept);

    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
private:
    FString ReplacementItemLabel(EBoardItem Item) const;
    TSharedRef<SWidget> MakeReplacementMenu();
    EBoardItem ItemToReplace=EBoardItem::None;
    TSharedPtr<class SComboButton> ReplacementSelector;
};
