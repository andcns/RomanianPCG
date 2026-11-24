#if WITH_DEV_AUTOMATION_TESTS
#include "BoardRunRules.h"
#include "BoardRunPresentation.h"
#include "BoardNavigationSettings.h"
#include "Misc/AutomationTest.h"

namespace BoardShopReplacementTests
{
constexpr auto ShopTestFlags=EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
FString ShopSnapshot(const FBoardRunState& State)
{ FString Text;FBoardRunState::StaticStruct()->ExportText(Text,&State,nullptr,nullptr,PPF_None,nullptr);return Text; }
FBoardRunState StockFixture()
{
    FBoardRunState State;State.Status=EBoardRunStatus::InProgress;State.NodeID=State.VillagerShopNodeID=State.ActiveLocalInnNodeID=1;
    State.Resources={20,100};State.InitialDeadline=State.CurrentDeadline=100;
    State.OwnedItems={EBoardItem::Boots,EBoardItem::Staff,EBoardItem::Garlic,EBoardItem::Pelin};
    State.EquippedItems={EBoardItem::Boots,EBoardItem::Staff};State.DailyWeather={EBoardWeather::HeavyFog};
    return State;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAllLoadouts,"RomanianPCG.Run.Shop.ReplacementLoadouts",ShopTestFlags)
bool FAllLoadouts::RunTest(const FString&)
{
    int32 Exchanges=0;
    for(int32 Mask=1;Mask<128;++Mask)
    {
        auto Base=StockFixture();Base.OwnedItems.Reset();
        for(int32 I=0;I<7;++I) if(Mask&(1<<I)) Base.OwnedItems.Add(static_cast<EBoardItem>(I+1));
        if(Base.OwnedItems.Num()!=3 && Base.OwnedItems.Num()!=4) continue;
        Base.EquippedItems={Base.OwnedItems[0],Base.OwnedItems[1]};
        for(int32 Index=0;Index<Base.OwnedItems.Num();++Index) for(int32 I=1;I<=7;++I)
        {
            const auto NewItem=static_cast<EBoardItem>(I),OldItem=Base.OwnedItems[Index];
            if(Base.OwnedItems.Contains(NewItem)) continue;
            auto State=Base;const int32 Price=FBoardRunRules::ItemPrice(NewItem);
            if(!TestTrue(TEXT("Owned replacement succeeds for every legal three/four-item loadout"),FBoardRunRules::TryPurchaseItem(State,NewItem,OldItem))) return false;
            TestEqual(TEXT("Capacity unchanged including equipped"),State.OwnedItems.Num(),Base.OwnedItems.Num());
            TestEqual(TEXT("Original backpack position reused"),State.OwnedItems[Index],NewItem);
            TestFalse(TEXT("Surrendered item no longer owned"),State.OwnedItems.Contains(OldItem));
            TestEqual(TEXT("Full listed price, no resale credit"),State.Resources.Bani,Base.Resources.Bani-Price);
            TestEqual(TEXT("Food unchanged"),State.Resources.Food,Base.Resources.Food);
            TestEqual(TEXT("No time charged"),State.ElapsedTimeUnits,Base.ElapsedTimeUnits);
            TestEqual(TEXT("No move charged"),State.MovesCompleted,Base.MovesCompleted);
            TestEqual(TEXT("Slot one follows replacement only when equipped"),State.EquippedItems.Slot1,Index==0 ? NewItem : Base.EquippedItems.Slot1);
            TestEqual(TEXT("Slot two follows replacement only when equipped"),State.EquippedItems.Slot2,Index==1 ? NewItem : Base.EquippedItems.Slot2);
            TestEqual(TEXT("Exactly one purchase event"),State.EventHistory.Num(),1);
            TestEqual(TEXT("History records surrendered item"),State.EventHistory[0].ReplacedItem,OldItem);
            TestEqual(TEXT("History records exact payment"),State.EventHistory[0].BaniDelta,-Price);
            const auto After=ShopSnapshot(State);
            TestFalse(TEXT("Double click rejected without charging again"),FBoardRunRules::TryPurchaseItem(State,NewItem,OldItem));
            TestEqual(TEXT("Repeat failure atomic"),ShopSnapshot(State),After);
            ++Exchanges;
        }
    }
    TestEqual(TEXT("All legal owned choices covered"),Exchanges,840);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFailures,"RomanianPCG.Run.Shop.AtomicReplacementFailures",ShopTestFlags)
bool FFailures::RunTest(const FString&)
{
    auto Base=StockFixture();Base.OwnedItems.Add(EBoardItem::Martisor);
    auto Refuse=[this](FBoardRunState State,EBoardItem Buy,EBoardItem Give)
    {
        const auto Before=ShopSnapshot(State);
        TestFalse(TEXT("Invalid exchange refused"),FBoardRunRules::TryPurchaseItem(State,Buy,Give));
        TestEqual(TEXT("No money, item, equipment or event mutation on failure"),ShopSnapshot(State),Before);
    };
    Refuse(Base,EBoardItem::Lantern,EBoardItem::None);
    Refuse(Base,EBoardItem::Staff,EBoardItem::Boots);
    Refuse(Base,EBoardItem::Boots,EBoardItem::Boots);
    Refuse(Base,EBoardItem::None,EBoardItem::Boots);
    Refuse(Base,static_cast<EBoardItem>(99),EBoardItem::Boots);
    Refuse(Base,EBoardItem::Lantern,static_cast<EBoardItem>(99));
    auto Poor=Base;Poor.Resources.Bani=2;Refuse(Poor,EBoardItem::Lantern,EBoardItem::Boots);
    auto NotInn=Base;NotInn.ActiveLocalInnNodeID=INDEX_NONE;Refuse(NotInn,EBoardItem::Lantern,EBoardItem::Boots);
    auto Closed=Base;Closed.VillagerShopNodeID=INDEX_NONE;Refuse(Closed,EBoardItem::Lantern,EBoardItem::Boots);
    auto Remote=Base;Remote.VillagerShopNodeID=2;Refuse(Remote,EBoardItem::Lantern,EBoardItem::Boots);
    auto Pending=Base;Pending.PendingRumorNodeID=1;Refuse(Pending,EBoardItem::Lantern,EBoardItem::Boots);
    auto Recovery=Base;Recovery.RecoveryOffer.Status=EBoardRecoveryOfferStatus::Pending;Refuse(Recovery,EBoardItem::Lantern,EBoardItem::Boots);
    auto Expired=Base;Expired.Status=EBoardRunStatus::Expired;Refuse(Expired,EBoardItem::Lantern,EBoardItem::Boots);
    auto Over=Base;Over.OwnedItems.Add(EBoardItem::IronCross);Refuse(Over,EBoardItem::Lantern,EBoardItem::Boots);
    auto Exact=Base;Exact.Resources.Bani=3;
    TestTrue(TEXT("Exact balance accepted"),FBoardRunRules::TryPurchaseItem(Exact,EBoardItem::Lantern,EBoardItem::Boots));
    TestEqual(TEXT("Balance reaches zero exactly"),Exact.Resources.Bani,0);
    // The old item can be bought later after it has actually left ownership.
    Exact.Resources.Bani=3;
    TestTrue(TEXT("Formerly surrendered item can be repurchased"),FBoardRunRules::TryPurchaseItem(Exact,EBoardItem::Boots,EBoardItem::Garlic));
    TestEqual(TEXT("Repurchase still owns five"),Exact.OwnedItems.Num(),5);
    TestEqual(TEXT("Unequipped surrender leaves existing slots"),Exact.EquippedItems.Slot1,EBoardItem::Lantern);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEffects,"RomanianPCG.Run.Shop.ReplacementEquipmentAndHistory",ShopTestFlags)
bool FEffects::RunTest(const FString&)
{
    auto State=StockFixture();auto* Settings=NewObject<UBoardNavigationSettings>();
    const auto Before=FBoardRunRules::QuoteMove(State,*Settings,EBoardTerrain::Forest);
    TestTrue(TEXT("Replace equipped Staff with Lantern"),FBoardRunRules::TryPurchaseItem(State,EBoardItem::Lantern,EBoardItem::Staff));
    const auto After=FBoardRunRules::QuoteMove(State,*Settings,EBoardTerrain::Forest);
    TestTrue(TEXT("Derived equipment drops Staff and adds Lantern immediately"),!State.GetTravelEquipment().bStaff && State.GetTravelEquipment().bLantern);
    TestEqual(TEXT("Authoritative heavy-fog quote updates immediately"),After.BaseTimeCost,FMath::Max(1,Before.BaseTimeCost-1));
    const auto Report=FBoardRunPresentation::JourneyReport(State);
    TestTrue(TEXT("Journey report explains surrender and Bani"),Report.Contains(TEXT("Replaced")) && Report.Contains(TEXT("Lantern")) && Report.Contains(TEXT("3 Bani")) && Report.Contains(TEXT("no resale refund")));
    auto Buy=StockFixture();Buy.OwnedItems.Pop();
    TestTrue(TEXT("Existing free-space purchase still works without replacement"),FBoardRunRules::TryPurchaseItem(Buy,EBoardItem::Lantern));
    TestEqual(TEXT("Normal purchase doesn't auto-equip into empty slots"),Buy.EquippedItems.Slot2,EBoardItem::Staff);
    TestEqual(TEXT("Old purchase history defaults to no surrendered item"),Buy.EventHistory.Last().ReplacedItem,EBoardItem::None);
    return true;
}
}
#endif
