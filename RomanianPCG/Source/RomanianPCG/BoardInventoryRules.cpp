#include "BoardRunRules.h"
#include "BoardNavigationSettings.h"
#include "Math/RandomStream.h"

void FBoardRunRules::GenerateStartingInventory(FBoardRunState& State)
{
    State.OwnedItems.Reset(); State.EquippedItems={}; State.bDebugInventoryActive=false;
    TArray<EBoardItem> Pool={EBoardItem::Boots,EBoardItem::Staff,EBoardItem::Lantern,
        EBoardItem::Garlic,EBoardItem::Pelin,EBoardItem::IronCross,EBoardItem::Martisor};
    FRandomStream Random(DeriveSeed(State.Seed,0x4954454du,0));
    for(int32 I=0;I<3;++I)
    {
        const int32 Pick=Random.RandRange(I,Pool.Num()-1);
        Pool.Swap(I,Pick); State.OwnedItems.Add(Pool[I]);
    }
}
int32 FBoardRunRules::OwnedItemCapacity(const FBoardRunState& State)
{
#if !UE_BUILD_SHIPPING
    if(State.bDebugInventoryActive) return 7;
#endif
    return BackpackCapacity;
}
int32 FBoardRunRules::ItemPrice(EBoardItem Item)
{
    // Fixed authored stock at every villager. Bani prices, no resale or duplicate units.
    switch(Item)
    {
    case EBoardItem::Boots: return 3;
    case EBoardItem::Staff: return 3;
    case EBoardItem::Lantern: return 3;
    case EBoardItem::Garlic: return 2;
    case EBoardItem::Pelin: return 2;
    case EBoardItem::IronCross: return 2;
    case EBoardItem::Martisor: return 2;
    default: return 0;
    }
}
FString FBoardRunRules::PurchaseBlockReason(const FBoardRunState& State,EBoardItem Item)
{
    if(State.Status!=EBoardRunStatus::InProgress || State.VillagerShopNodeID==INDEX_NONE
        || State.VillagerShopNodeID!=State.NodeID || State.PendingRumorNodeID!=INDEX_NONE
        || State.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending) return TEXT("Finish a villager conversation to shop.");
    if(ItemPrice(Item)<=0) return TEXT("Item unavailable.");
    if(State.OwnedItems.Contains(Item)) return TEXT("Already owned.");
    if(State.OwnedItems.Num()>=OwnedItemCapacity(State)) return TEXT("Backpack full (equipped items count).");
    if(State.Resources.Bani<ItemPrice(Item)) return TEXT("Not enough Bani.");
    return {};
}
bool FBoardRunRules::TryPurchaseItem(FBoardRunState& State,EBoardItem Item)
{
    if(!PurchaseBlockReason(State,Item).IsEmpty()) return false;
    const int32 Price=ItemPrice(Item);
    State.Resources.Bani-=Price; State.OwnedItems.Add(Item);
    FBoardRunEvent E; E.Type=EBoardRunEventType::ItemPurchased; E.NodeID=State.NodeID;
    E.SourceEventID=FString::Printf(TEXT("shop/%d/%d"),State.NodeID,int32(Item));
    E.Amount=int32(Item); E.BaniDelta=-Price; E.ElapsedTimeUnits=State.ElapsedTimeUnits;
    E.FoodAfter=State.Resources.Food; RecordEvent(State,MoveTemp(E));
    return true;
}
