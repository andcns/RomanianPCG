#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardEnvironmentTags.h"
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

namespace
{
constexpr auto BoardTravelEquipmentTestsFlags=EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter;
FBoardNavigationGraph Fixture()
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=3; G.Links.SetNum(4);
    for(int32 I=0;I<4;++I)
    {
        G.Nodes.Add({I,FVector::ZeroVector,1000+I,I==3});
        if(I<3) G.Links[I].Add({I+1,{}});
    }
    return G;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardEquipmentMatrix,"RomanianPCG.Run.TravelEquipment.Matrix",BoardTravelEquipmentTestsFlags)
bool FBoardEquipmentMatrix::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    // Independent expected values from the authored row, for every condition/flag
    // combination and both sides of the adjusted food threshold.
    for(int32 T=0;T<6;++T) for(int32 W=0;W<3;++W)
    for(int32 P=0;P<4;++P) for(int32 Mask=0;Mask<8;++Mask)
    {
        if (Mask==7) continue; // Seven legal travel loadouts in two equipment slots.
        const auto Terrain=static_cast<EBoardTerrain>(T);
        const bool Boots=(Mask&1)!=0,Staff=(Mask&2)!=0,Lantern=(Mask&4)!=0;
        const auto& Row=*S->TerrainCosts.FindByPredicate([&](const auto& R){return R.Terrain==Terrain;});
        const int32 Authored=Row.At(static_cast<EBoardWeather>(W),P);
        const int32 Reduction=T==0 ? 0 :
            ((Boots && W==1 && (T==4 || T==5)) ? 1 : 0)
            + ((Staff && (T==1 || T==2 || T==4)) ? ((Boots && W==1 && T==4) ? 2 : 1) : 0)
            + ((Lantern && W==2) ? 1 : 0);
        const int32 Adjusted=T==0 ? 1 : FMath::Max(1,Authored-Reduction);
        for(int32 Food:{0,3*Adjusted-1,3*Adjusted,10000})
        {
            FBoardRunState R; FBoardRunRules::Initialize(R,*S,7,0);
            R.ElapsedTimeUnits=P*3; R.DailyWeather[0]=static_cast<EBoardWeather>(W);
            R.Resources.Food=Food;
            TArray<EBoardItem> Items;
            if(Boots) Items.Add(EBoardItem::Boots);
            if(Staff) Items.Add(EBoardItem::Staff);
            if(Lantern) Items.Add(EBoardItem::Lantern);
            R.EquippedItems.Slot1=Items.Num()>0 ? Items[0] : EBoardItem::None;
            R.EquippedItems.Slot2=Items.Num()>1 ? Items[1] : EBoardItem::None;
            const auto Q=FBoardRunRules::QuoteMove(R,*S,Terrain);
            TestEqual(TEXT("Authored condition price is preserved"),Q.AuthoredBaseTimeCost,Authored);
            TestEqual(TEXT("Requested reduction matches eligibility and synergy"),Q.EquipmentReduction,Reduction);
            TestEqual(TEXT("Base is adjusted before hunger"),Q.BaseTimeCost,Adjusted);
            TestEqual(TEXT("Time uses adjusted full-food threshold"),Q.TimeCost,T==0 ? 1 : Adjusted*(Food>=3*Adjusted ? 1 : 2));
            TestEqual(TEXT("Insufficient positive food spends zero"),Q.FoodCost,T==0 || Food<3*Adjusted ? 0 : 3*Adjusted);
            TestTrue(TEXT("Quote does not change equipment"),R.GetTravelEquipment().bBoots==Boots && R.GetTravelEquipment().bStaff==Staff && R.GetTravelEquipment().bLantern==Lantern);
        }
    }
    // Exercise the clamp even when authoring changes make a reduction exceed base.
    S->TerrainCosts[4].Rain.Morning=2;
    FBoardRunState R; FBoardRunRules::Initialize(R,*S,7,0);
    R.DailyWeather[0]=EBoardWeather::Rain; R.EquippedItems={EBoardItem::Boots,EBoardItem::Staff}; R.Resources.Food=3;
    const auto Clamped=FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::Marshland);
    TestEqual(TEXT("Three requested reductions clamp at one"),Clamped.BaseTimeCost,1);
    TestEqual(TEXT("Clamp affects food requirement"),Clamped.FoodCost,3);
    R.ElapsedTimeUnits=11; R.Resources.Food=17; // Marsh rain/evening adjusted 6 needs 18.
    const auto Midnight=FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::Marshland);
    TestEqual(TEXT("Hungry synergy quote uses twelve units"),Midnight.TimeCost,12);
    R.DailyWeather[1]=EBoardWeather::HeavyFog;
    FBoardNavigationNode N; N.NodeID=1; N.Terrain=EBoardTerrain::Marshland;
    FBoardRunRules::Arrive(R,*S,N,Midnight.TimeCost,Midnight.FoodCost);
    TestEqual(TEXT("Midnight does not reprice commitment"),R.ElapsedTimeUnits,23);
    TestEqual(TEXT("Insufficient positive food survives midnight"),R.Resources.Food,17);
    TestTrue(TEXT("Next quote observes deterministic next-day fog"),FBoardRunRules::GetTurn(R).Weather==EBoardWeather::HeavyFog);
    auto G=Fixture(); G.Nodes[1].Terrain=EBoardTerrain::FarmFields;
    G.Nodes[2].Terrain=EBoardTerrain::Hills; G.Nodes[3].Terrain=EBoardTerrain::Rest;
    FBoardRunRules::Initialize(R,*S,7,0); R.DailyWeather.Init(EBoardWeather::Clear,30); R.Resources.Food=1000;
    TArray<int32> Route; FString Error; int32 Cost;
    TestTrue(TEXT("No-equipment certification uses existing rules"),FBoardRunRules::FindCheapestRoute(G,*S,R,Route,Cost,Error));
    TestEqual(TEXT("No-equipment fields/hills/rest cost six"),Cost,6);
    R.EquippedItems.Slot1=EBoardItem::Staff;
    TestTrue(TEXT("Active equipment assessment uses shared quote path"),FBoardRunRules::FindCheapestRoute(G,*S,R,Route,Cost,Error));
    TestEqual(TEXT("Staff fields/hills/rest cost four"),Cost,4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardEnvironmentMetadata,"RomanianPCG.Run.TravelEquipment.EnvironmentMetadata",BoardTravelEquipmentTestsFlags)
bool FBoardEnvironmentMetadata::RunTest(const FString&)
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=7; G.Links.SetNum(8);
    for(int32 I=0;I<8;++I) G.Nodes.Add({I,FVector::ZeroVector,700-I,I==7});
    G.Links[0].Add({1,{}}); G.Links[1].Add({2,{}});
    G.Links[2].Add({3,{}}); G.Links[2].Add({4,{}});
    G.Links[3].Add({5,{}}); G.Links[4].Add({5,{}}); G.Links[5].Add({6,{}}); G.Links[6].Add({7,{}});
    G.Nodes[1].NodeType=EBoardNodeType::Graveyard;
    G.Nodes[1].Terrain=EBoardTerrain::Forest;
    G.Nodes[2].NodeType=EBoardNodeType::Graveyard;
    FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestTrue(TEXT("Gameplay predecessor of two-way junction eligible despite unrelated TileIDs"),G.Nodes[1].bBeforeCrossroads);
    TestFalse(TEXT("Junction encounter is not its own predecessor"),G.Nodes[2].bBeforeCrossroads);
    TestTrue(TEXT("Terrain and encounter tags coexist"),G.Nodes[1].EnvironmentalTags.HasTagExact(BoardEnvironmentTags::Forest) && G.Nodes[1].EnvironmentalTags.HasTagExact(BoardEnvironmentTags::BurialGround));
    TestFalse(TEXT("Does not skip intermediate navigation stops"),G.Nodes[0].bBeforeCrossroads);
    G.Nodes[1].NodeType=EBoardNodeType::Travel;
    FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestTrue(TEXT("Travel directly before junction is eligible"),G.Nodes[1].bBeforeCrossroads);
    G.Nodes[1].NodeType=EBoardNodeType::Rumor;
    FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestTrue(TEXT("Villager predecessor retains geometric metadata"),G.Nodes[1].bBeforeCrossroads);
    TestFalse(TEXT("Predecessor is not itself a crossroads"),G.Nodes[1].bAtCrossroads);
    TestTrue(TEXT("Actual junction is a crossroads"),G.Nodes[2].bAtCrossroads);
    TestFalse(TEXT("Reassignment removes old burial tag"),G.Nodes[1].EnvironmentalTags.HasTagExact(BoardEnvironmentTags::BurialGround));
    G.Nodes[1].NodeType=EBoardNodeType::Graveyard;
    G.Links[2].Add({6,{}}); FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestTrue(TEXT("Three-way split eligible"),G.Nodes[1].bBeforeCrossroads);
    G.Links[2].Add({7,{}}); FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestFalse(TEXT("Four-way split ineligible"),G.Nodes[1].bBeforeCrossroads);
    G.Links[2].Pop(); G.Links[2].Add({99,{}}); FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestFalse(TEXT("Invalid destination fails closed"),G.Nodes[1].bBeforeCrossroads);
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; G=Fixture();
    for(int32 Attempt=0;Attempt<=FBoardRunRules::BudgetAssignmentAttempts+1;++Attempt)
    {
        TestTrue(TEXT("All assignment fallbacks remain valid"),FBoardRunRules::AssignNodes(G,*S,7,Attempt));
        for(const auto& N:G.Nodes)
        {
            const FGameplayTag Expected[]={BoardEnvironmentTags::Rest,BoardEnvironmentTags::Farm,BoardEnvironmentTags::Hills,BoardEnvironmentTags::MountainPath,BoardEnvironmentTags::Marshland,BoardEnvironmentTags::Forest};
            TestTrue(TEXT("Tags derive from final fallback terrain"),N.EnvironmentalTags.HasTagExact(Expected[static_cast<int32>(N.Terrain)]));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardEquipmentCommit,"RomanianPCG.Run.TravelEquipment.CommitSnapshot",BoardTravelEquipmentTestsFlags)
bool FBoardEquipmentCommit::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; S->MinimumJourneyDays=1;
    auto* Instance=NewObject<UGameInstance>(); auto* Run=NewObject<UBoardRunSubsystem>(Instance);
    auto G=Fixture();
    if(!TestTrue(TEXT("No-equipment certificate prepares run"),Run->BeginRun(11,G,*S))) return false;
    const int32 CertifiedCost=Run->GetState().OptimalRouteCost;
    const int32 FoodBefore=Run->GetState().Resources.Food;
    TestFalse(TEXT("Legacy bridge rejects a third slot"),Run->DebugSetTravelEquipment(true,true,true));
    TestFalse(TEXT("Invalid slot rejected"),Run->EquipItem(2,EBoardItem::Boots));
    TestFalse(TEXT("Invalid item rejected"),Run->EquipItem(0,static_cast<EBoardItem>(255)));
    TestTrue(TEXT("Explicit development unlock supplies test items"),Run->DebugUnlockInventory());
    TestTrue(TEXT("First turn permits one equipment change"),Run->HasEquipmentSwapAvailable());
    TestTrue(TEXT("Equip Boots into first slot"),Run->EquipItem(0,EBoardItem::Boots));
    TestFalse(TEXT("Second different change in same turn rejected"),Run->EquipItem(1,EBoardItem::Staff));
    TestTrue(TEXT("Repeated same-slot selection is harmless"),Run->EquipItem(0,EBoardItem::Boots));
    TestFalse(TEXT("Moving already equipped Boots is another change"),Run->EquipItem(1,EBoardItem::Boots));
    TestFalse(TEXT("Turn swap allowance consumed"),Run->HasEquipmentSwapAvailable());
    TestTrue(TEXT("Rejected changes leave slots intact"),Run->GetEquippedItem(0)==EBoardItem::Boots && Run->GetEquippedItem(1)==EBoardItem::None);
    TestEqual(TEXT("Swaps do not spend Food"),Run->GetState().Resources.Food,FoodBefore);
    TestEqual(TEXT("Swaps do not advance time"),Run->GetState().ElapsedTimeUnits,0);
    const auto Forecast=Run->GetState().DailyWeather;
    TestTrue(TEXT("Developer override can still set test equipment"),Run->DebugSetTravelEquipment(true,true,false));
    TestEqual(TEXT("Debug flags do not reprice initial certificate"),Run->GetState().OptimalRouteCost,CertifiedCost);
    const auto Q=Run->CommitMove(G.Nodes[1]);
    if(!TestTrue(TEXT("Move committed"),Q.TimeCost>0)) return false;
    const auto Presented=*Run->GetCommittedArrival();
    TestFalse(TEXT("Equipment cannot change under committed snapshot"),Run->DebugSetTravelEquipment(false,false,false));
    TestTrue(TEXT("Preview contains frozen equipment"),Presented.GetTravelEquipment().bBoots);
    TestFalse(TEXT("UI equipment writes blocked under commitment"),Run->EquipItem(0,EBoardItem::Garlic));
    TestTrue(TEXT("Quote snapshots both exact item slots"),Q.EquippedItemsSnapshot.Slot1==EBoardItem::Boots && Q.EquippedItemsSnapshot.Slot2==EBoardItem::Staff);
    TestTrue(TEXT("Deterministic weather untouched"),Run->GetState().DailyWeather==Forecast);
    Run->Arrive(G.Nodes[1],999,999);
    const auto& M=Run->GetState().MovementHistory.Last();
    TestEqual(TEXT("Arrival uses committed adjusted cost"),M.TimeCharged,Q.TimeCost);
    TestEqual(TEXT("History records authored cost"),M.AuthoredBaseTime,Q.AuthoredBaseTimeCost);
    TestEqual(TEXT("History records reduction"),M.EquipmentReduction,Q.EquipmentReduction);
    TestTrue(TEXT("History records exact slots"),M.EquippedItemsSnapshot.Slot1==EBoardItem::Boots && M.EquippedItemsSnapshot.Slot2==EBoardItem::Staff);
    TestTrue(TEXT("History records equipment snapshot"),M.EquipmentSnapshot.bBoots && M.EquipmentSnapshot.bStaff && !M.EquipmentSnapshot.bLantern);
    TestTrue(TEXT("Arrival refreshes one equipment swap"),Run->HasEquipmentSwapAvailable());
    TestTrue(TEXT("Can replace first slot after arrival"),Run->EquipItem(0,EBoardItem::Garlic));
    TestFalse(TEXT("Cannot clear second slot after spending refreshed swap"),Run->EquipItem(1,EBoardItem::None));
    TestTrue(TEXT("No-op does not alter existing loadout"),Run->GetEquippedItem(0)==EBoardItem::Garlic && Run->GetEquippedItem(1)==EBoardItem::Staff);
    Run->Arrive(G.Nodes[1],999,999);
    TestEqual(TEXT("Arrival remains exactly once"),Run->GetState().MovementHistory.Num(),1);
    Run->CancelCommittedMove();
    TestTrue(TEXT("New run resets flags"),Run->BeginRun(11,G,*S));
    TestFalse(TEXT("No equipment leaks into replay"),Run->GetState().GetTravelEquipment().bBoots);
    return true;
}
#endif
