#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardRunSubsystem.h"
#include "BoardRunPresentation.h"
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardEnvironmentTags.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

namespace
{
constexpr auto BoardP0TestFlags=EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
FString P0StateSnapshot(const FBoardRunState& R)
{
    FString S; FBoardRunState::StaticStruct()->ExportText(S,&R,nullptr,nullptr,PPF_None,nullptr); return S;
}
EBoardItem Missing(const FBoardRunState& R)
{
    for(int32 I=1;I<=7;++I) if(!R.OwnedItems.Contains(static_cast<EBoardItem>(I))) return static_cast<EBoardItem>(I);
    return EBoardItem::None;
}
FBoardNavigationGraph Chain()
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=8; G.Links.SetNum(9);
    for(int32 I=0;I<9;++I) { G.Nodes.Add({I,FVector::ZeroVector,I,I==8}); if(I<8) G.Links[I].Add({I+1,{}}); }
    return G;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FP0Inventory,"RomanianPCG.Run.P0.SeededInventoryAndPurchases",BoardP0TestFlags)
bool FP0Inventory::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; TSet<int32> Seen; TSet<FString> Loadouts;
    for(int32 Seed=-256;Seed<256;++Seed)
    {
        FBoardRunState A,B; FBoardRunRules::Initialize(A,*S,Seed,0); FBoardRunRules::Initialize(B,*S,Seed,0);
        TestEqual(TEXT("One starting item"),A.OwnedItems.Num(),1);
        TestTrue(TEXT("Same seed same ordered inventory"),A.OwnedItems==B.OwnedItems);
        TestEqual(TEXT("Normal capacity four"),FBoardRunRules::OwnedItemCapacity(A),4);
        TestTrue(TEXT("No equipped items or debug flag on New Run"),A.EquippedItems.Slot1==EBoardItem::None && A.EquippedItems.Slot2==EBoardItem::None && !A.bDebugInventoryActive);
        TSet<int32> Unique; FString Key;
        for(auto Item:A.OwnedItems) { Unique.Add(int32(Item)); Seen.Add(int32(Item)); Key+=FString::FromInt(int32(Item)); }
        TestEqual(TEXT("No duplicate starter units"),Unique.Num(),1); Loadouts.Add(Key);
        A.NodeID=A.VillagerShopNodeID=A.ActiveLocalInnNodeID=1; A.Resources.Bani=100;
        A.EquippedItems.Slot1=A.OwnedItems[0];
        const auto Item=Missing(A); const int32 Price=FBoardRunRules::ItemPrice(Item);
        TestTrue(TEXT("Second owned item purchased"),FBoardRunRules::TryPurchaseItem(A,Item));
        TestEqual(TEXT("Exact Bani debit"),A.Resources.Bani,100-Price);
        TestEqual(TEXT("Exactly two INCLUDING equipped"),A.OwnedItems.Num(),2);
        TestFalse(TEXT("Duplicate click does not charge"),FBoardRunRules::TryPurchaseItem(A,Item));
        TestTrue(TEXT("Third owned item fits"),FBoardRunRules::TryPurchaseItem(A,Missing(A)));
        TestTrue(TEXT("Fourth owned item fits"),FBoardRunRules::TryPurchaseItem(A,Missing(A)));
        TestEqual(TEXT("Four units include equipped items"),A.OwnedItems.Num(),4);
        const auto Full=P0StateSnapshot(A);
        TestFalse(TEXT("Fifth item does not charge"),FBoardRunRules::TryPurchaseItem(A,Missing(A)));
        TestEqual(TEXT("Failures are atomic"),P0StateSnapshot(A),Full);
        A.EquippedItems={};
        TestFalse(TEXT("Unequipping cannot free capacity"),FBoardRunRules::TryPurchaseItem(A,Missing(A)));
        A=B; A.NodeID=A.VillagerShopNodeID=A.ActiveLocalInnNodeID=1; A.Resources.Bani=0;
        const auto Poor=P0StateSnapshot(A);
        TestFalse(TEXT("Insufficient Bani refused"),FBoardRunRules::TryPurchaseItem(A,Missing(A)));
        TestEqual(TEXT("No partial purchase"),P0StateSnapshot(A),Poor);
        A.Resources.Bani=100; A.VillagerShopNodeID=INDEX_NONE;
        const auto Closed=P0StateSnapshot(A);
        TestFalse(TEXT("No remote shopping"),FBoardRunRules::TryPurchaseItem(A,Missing(A)));
        TestEqual(TEXT("Closed shop failure atomic"),P0StateSnapshot(A),Closed);
    }
    TestEqual(TEXT("All seven types appear across seeds"),Seen.Num(),7);
    TestTrue(TEXT("Seeded starts vary across seven item types"),Loadouts.Num()>5);
    for(int32 Price:{0,3}) for(bool Pay:{false,true}) for(bool Inn:{false,true})
    {
        FBoardRunState R; FBoardRunRules::Initialize(R,*S,7,0); R.CurrentDeadline=R.InitialDeadline=1000;
        FBoardNavigationNode N; N.NodeID=1; N.NodeType=EBoardNodeType::Rumor; N.Terrain=EBoardTerrain::Rest; N.RumorFoodPrice=Price; N.bLocalInn=Inn;
        FBoardRunRules::ProjectMove(R,*S,N);
        if(Price>0)
        {
            TestEqual(TEXT("No shop before advice decision"),R.VillagerShopNodeID,INDEX_NONE);
            TestTrue(TEXT("Paid or declined advice resolves"),FBoardRunRules::ResolveRumor(R,Pay));
        }
        TestEqual(TEXT("Only local inns open equipment trading"),R.VillagerShopNodeID,Inn ? 1 : INDEX_NONE);
        TestEqual(TEXT("Purchase follows inn access"),FBoardRunRules::TryPurchaseItem(R,Missing(R)),Inn);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FP0Debug,"RomanianPCG.Run.P0.OwnershipDebugAndReset",BoardP0TestFlags)
bool FP0Debug::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; S->MinimumJourneyDays=1;
    auto* GI=NewObject<UGameInstance>(); auto* Run=NewObject<UBoardRunSubsystem>(GI); auto G=Chain();
    if(!TestTrue(TEXT("Certified fixture"),Run->BeginRun(7,G,*S))) return false;
    const auto Start=Run->GetState(); const auto NotOwned=Missing(Start);
    TestFalse(TEXT("Cannot equip unowned item via API"),Run->EquipItem(0,NotOwned));
    TestTrue(TEXT("First owned item equips"),Run->EquipItem(0,Start.OwnedItems[0]));
    TestFalse(TEXT("Moving the same item to another slot uses a second swap"),Run->EquipItem(1,Start.OwnedItems[0]));
    TestTrue(TEXT("Same-slot no-op remains valid"),Run->EquipItem(0,Start.OwnedItems[0]));
    TestEqual(TEXT("Equipping preserves one owned unit"),Run->GetState().OwnedItems.Num(),1);
    const auto BeforeDebug=Run->GetState();
    TestTrue(TEXT("Explicit development unlock"),Run->DebugUnlockInventory());
    TestEqual(TEXT("Seven owned"),Run->GetState().OwnedItems.Num(),7);
    TestEqual(TEXT("Seven capacity"),Run->GetOwnedItemCapacity(),7);
    TestTrue(TEXT("Visible debug flag"),Run->GetState().bDebugInventoryActive);
    TestEqual(TEXT("Unlock doesn't charge or give Bani"),Run->GetState().Resources.Bani,BeforeDebug.Resources.Bani);
    TestEqual(TEXT("Unlock doesn't advance time"),Run->GetState().ElapsedTimeUnits,BeforeDebug.ElapsedTimeUnits);
    TestFalse(TEXT("Third slot still refused"),Run->EquipItem(2,EBoardItem::Boots));
    TestFalse(TEXT("Three legacy equipment flags refused"),Run->DebugSetTravelEquipment(true,true,true));
    TestTrue(TEXT("Two equipment flags work with owned items"),Run->DebugSetTravelEquipment(true,true,false));
    const auto Q=Run->CommitMove(G.Nodes[1]);
    TestTrue(TEXT("Commit succeeds"),Q.TimeCost>0);
    TestFalse(TEXT("Unlock blocked during commitment"),Run->DebugUnlockInventory());
    TestFalse(TEXT("Equip blocked during commitment"),Run->EquipItem(0,EBoardItem::Pelin));
    TestFalse(TEXT("Purchase blocked during commitment"),Run->PurchaseItem(EBoardItem::Pelin));
    Run->Arrive(G.Nodes[1],Q.TimeCost,Q.FoodCost);
    TestTrue(TEXT("New Run"),Run->BeginRun(7,G,*S));
    TestTrue(TEXT("New Run restores seeded inventory"),Run->GetState().OwnedItems==Start.OwnedItems);
    TestFalse(TEXT("Debug flag cleared"),Run->GetState().bDebugInventoryActive);
    TestEqual(TEXT("Capacity reset"),Run->GetOwnedItemCapacity(),4);
    TestEqual(TEXT("Bani reset"),Run->GetState().Resources.Bani,Start.Resources.Bani);
    TestEqual(TEXT("Equipment reset"),Run->GetEquippedItem(0),EBoardItem::None);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FP0Certificate,"RomanianPCG.Run.P0.FutureFolkloreCertificate",BoardP0TestFlags)
bool FP0Certificate::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    for(auto& C:S->TerrainCosts) C.Clear=C.Rain=C.HeavyFog={1,1,1,1};
    for(int32 Weather=0;Weather<3;++Weather) for(int32 Phase=0;Phase<4;++Phase)
    for(int32 Food:{0,100}) for(int32 Equipment=0;Equipment<3;++Equipment) for(bool Overlap:{false,true})
    {
        FBoardNavigationGraph G; G.Start=0; G.Finish=3; G.Links.SetNum(4);
        for(int32 I=0;I<4;++I) {G.Nodes.Add({I,FVector::ZeroVector,I,I==3}); if(I<3) G.Links[I].Add({I+1,{}});}
        G.Nodes[1].bAtCrossroads=true; G.Nodes[1].FolklorePresence.NodeID=1; G.Nodes[1].FolklorePresence.bIele=true;
        if(Overlap) {G.Nodes[1].EnvironmentalTags.AddTag(BoardEnvironmentTags::BurialGround);G.Nodes[1].FolklorePresence.bStrigoi=true;G.Nodes[1].EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest);G.Nodes[1].FolklorePresence.bMuma=true;}
        G.Nodes[2].Terrain=EBoardTerrain::Forest; G.Nodes[2].EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest);
        G.Nodes[2].FolklorePresence.NodeID=2;G.Nodes[2].FolklorePresence.bMuma=true;
        FBoardRunState R;FBoardRunRules::Initialize(R,*S,7,0);R.CurrentDeadline=R.InitialDeadline=1000;
        R.ElapsedTimeUnits=Phase*3; R.DailyWeather.Init(static_cast<EBoardWeather>(Weather),100);R.Resources.Food=Food;
        for(const auto& N:G.Nodes) R.FolkloreAssignments.Add(N.FolklorePresence);
        if(Equipment==1) R.EquippedItems={EBoardItem::Garlic,EBoardItem::Pelin};
        if(Equipment==2) R.EquippedItems={EBoardItem::IronCross,EBoardItem::Pelin};
        if(Phase==3 && Food==100 && Equipment==1 && Overlap)
        {
            auto Tight=R; Tight.CurrentDeadline=Tight.InitialDeadline=11;
            const auto Assessment=FBoardRunRules::AssessRemaining(G,*S,Tight);
            TestTrue(TEXT("Reachable overlap blessing makes tight route viable"),Assessment.bEvaluationSucceeded && Assessment.CanFinishWithoutRecovery && Assessment.TimeSlack>=0);
            TestTrue(TEXT("Blessing assessment is read only"),Tight.CurrentDeadline==11 && Tight.EarnedTimeExtension==0);
        }
        const auto Original=P0StateSnapshot(R);TArray<int32> Route;int32 Cost;FString Error;
        if(!TestTrue(TEXT("Folklore-aware route exists"),FBoardRunRules::FindCheapestRoute(G,*S,R,Route,Cost,Error))) return false;
        TestEqual(TEXT("Projection is read only"),P0StateSnapshot(R),Original);
        auto Play=R;
        for(int32 ID:Route)
        {
            TestTrue(TEXT("Certificate follows actual pawn location after retreat"),G.Links[Play.NodeID].ContainsByPredicate([ID](const auto& L){return L.Destination==ID;}));
            const auto Q=FBoardRunRules::QuoteMove(Play,*S,G.Nodes[ID].Terrain);const auto T=FBoardRunRules::GetTurn(Play);
            FBoardMovementRecord D;D.Origin=Play.NodeID;D.Destination=ID;D.Phase=T.Phase;D.Weather=T.Weather;D.EquippedItemsSnapshot=Q.EquippedItemsSnapshot;
            FBoardRunRules::Arrive(Play,*S,G.Nodes[ID],Q.TimeCost,Q.FoodCost,true);
            FBoardRunRules::ResolveFolklore(Play,*S,G.Nodes[ID],D);
        }
        TestEqual(TEXT("Certificate reproduces runtime time including hunger and delay"),Play.ElapsedTimeUnits-R.ElapsedTimeUnits,Cost);
        TestEqual(TEXT("Certificate really finishes"),Play.Status,EBoardRunStatus::Succeeded);
        if(Phase==3 && Equipment==0 && !Overlap) TestTrue(TEXT("Iele certificate contains paid re-entry"),Route.Num()==4 && Route[0]==1 && Route[1]==1);
        if(Phase==3 && Equipment==0 && Overlap) TestEqual(TEXT("Strigoi suppresses Iele retreat"),Route.Num(),3);
        if(Phase==3 && Weather==2 && Food==100 && Equipment==0)
        {
            TestEqual(TEXT("Future Muma delay included after overlap/retreat"),Cost,Overlap ? 5 : 6);
            if(!Overlap)
            {
                auto Tight=R; Tight.CurrentDeadline=Tight.InitialDeadline=R.ElapsedTimeUnits+5;
                TArray<int32> TightRoute; int32 TightCost; FString TightError;
                TestFalse(TEXT("Certificate rejects route that only fits when future folklore is omitted"),FBoardRunRules::FindCheapestRoute(G,*S,Tight,TightRoute,TightCost,TightError));
            }
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FP0Feedback,"RomanianPCG.Run.P0.CombinedArrivalFeedback",BoardP0TestFlags)
bool FP0Feedback::RunTest(const FString&)
{
    FBoardRunState R;R.Resources.Food=8;
    FBoardMovementRecord M;M.Destination=1;M.FoodSpent=6;M.TimeCharged=4;M.ArrivalFood.FoodDelta=2;M.FolkloreFoodDelta=-1;M.HungerPenalty=2;M.FolkloreTimeCost=2;
    R.MovementHistory.Add(M);FBoardFolkloreResult F;F.NodeID=1;F.bStrigoiActive=true;F.FoodDelta=-1;R.FolkloreHistory.Add(F);
    const auto Text=FBoardRunPresentation::ArrivalFeedback(R);
    for(const auto* Fact:{TEXT("Food spent: 6"),TEXT("Arrival Food: +1"),TEXT("Food now: 8"),TEXT("Strigoi: -1 Food"),TEXT("Muma delay used: +4 hours"),TEXT("Hungry travel")}) TestTrue(TEXT("Combined consequences retained"),Text.Contains(Fact));
    TestFalse(TEXT("No inactive diagnostic dump"),Text.Contains(TEXT("seeded presence")));
    FBoardNavigationNode N;N.Terrain=EBoardTerrain::Marshland;N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Farm);N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest);
    const auto Card=FBoardRunPresentation::NodeDebugCard(N,{},R,false);
    TestTrue(TEXT("Travel terrain differs clearly from gameplay features"),Card.StartsWith(TEXT("Marshland")) && Card.Contains(TEXT("Feature: Farm, Forest edge")) && Card.Contains(TEXT("Estimated cost:")));
    return true;
}
#endif
