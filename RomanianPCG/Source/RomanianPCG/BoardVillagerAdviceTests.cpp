#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunSubsystem.h"
#include "BoardRunPresentation.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

namespace
{
FBoardNavigationGraph PaidAdviceTestGraph()
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=8; G.Links.SetNum(9);
    for(int32 I=0;I<9;++I)
    {
        G.Nodes.Add({I,FVector::ZeroVector,800-I,I==8});
        G.Nodes[I].Terrain=I==8 ? EBoardTerrain::Rest : EBoardTerrain::FarmFields;
        if(I<8) G.Links[I].Add({I+1,{}});
    }
    G.Nodes[0].NodeType=EBoardNodeType::Rumor; G.Nodes[0].RumorFoodPrice=3;
    G.Nodes[5].Terrain=EBoardTerrain::Marshland;
    return G;
}
FBoardRunState PaidAdviceTestState(const UBoardNavigationSettings& S)
{
    FBoardRunState R; FBoardRunRules::Initialize(R,S,11,0);
    R.ElapsedTimeUnits=4; R.CurrentDeadline=R.InitialDeadline=1000; R.Resources.Food=100;
    R.DailyWeather.Init(EBoardWeather::Rain,100); R.DailyWeather[0]=EBoardWeather::Clear;
    R.PendingRumorNodeID=0; R.PendingRumorFoodPrice=3;
    FBoardRunRules::ResolveRumor(R,true); return R;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPaidVillagerForecastTest,"RomanianPCG.Run.VillagerAdvice.ForecastAndHorizon",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPaidVillagerForecastTest::RunTest(const FString&)
{
    auto* Settings=NewObject<UBoardNavigationSettings>(); Settings->bArcadePacing=Settings->bArcadeWeather=false; auto G=PaidAdviceTestGraph();
    auto R=PaidAdviceTestState(*Settings); const auto Before=R;
    auto A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,R,0);
    TestEqual(TEXT("Specific reachable Marshland warning"),A.TargetNodeID,5);
    TestEqual(TEXT("Warning is five direct gameplay moves ahead"),A.RouteNodeIDs.Num(),5);
    TestEqual(TEXT("Forecast uses future departure day after real approach costs"),A.DepartureDay,2);
    TestEqual(TEXT("Future departure Rain from this run's forecast"),A.Weather,EBoardWeather::Rain);
    TestEqual(TEXT("Rain Marshland cost uses shared authored rules"),A.Quote.TimeCost,8);
    TestEqual(TEXT("Food is based on actual affordable future movement"),A.Quote.FoodCost,24);
    TestEqual(TEXT("Paid advice leaves food intact"),A.FoodAfterPayment,100);
    TestTrue(TEXT("Rain Marshland produces a short Boots preparation tip"),A.Text.Contains(TEXT("Marshland")) && A.Text.Contains(TEXT("Boots")) && A.Text.Contains(TEXT("rain might")));
    for(const TCHAR* Detail:{TEXT("Departure forecast:"),TEXT("From here:"),TEXT(" -> "),TEXT("hours"),TEXT("Food"),TEXT("Day ")})
        TestFalse(TEXT("Paid tip does not reveal an itinerary or exact quote"),A.Text.Contains(Detail));
    TestEqual(TEXT("Same seed/progress gives identical report"),FBoardRunRules::BuildVillagerAdvice(G,*Settings,R,0).Text,A.Text);
    TestTrue(TEXT("Projection does not spend Food/time or mutate weather/events"),R.Resources.Food==Before.Resources.Food && R.ElapsedTimeUnits==Before.ElapsedTimeUnits && R.DailyWeather==Before.DailyWeather && R.EventHistory.Num()==Before.EventHistory.Num() && R.PaidVillagerAdvice.IsEmpty());
    R.ElapsedTimeUnits=0;
    const auto Earlier=FBoardRunRules::BuildVillagerAdvice(G,*Settings,R,0);
    TestEqual(TEXT("Earlier progress selects the later rain-affected Farm leg instead of Clear Marshland"),Earlier.TargetNodeID,6);
    TestEqual(TEXT("Earlier report still uses the actual future weather"),Earlier.Weather,EBoardWeather::Rain);
    TestTrue(TEXT("Progress changes real report rather than repeating a generic tutorial"),Earlier.Text!=A.Text);
    R=Before; R.ElapsedTimeUnits=3; G.Nodes[2].NodeType=EBoardNodeType::Rumor; G.Nodes[2].RumorFoodPrice=3;
    A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,R,0);
    TestEqual(TEXT("Declining an intermediate paid interaction includes its two-hour delay"),A.DepartureDay,2);
    TestEqual(TEXT("Intermediate villager timing changes the departure weather correctly"),A.Weather,EBoardWeather::Rain);
    G=PaidAdviceTestGraph(); G.Nodes[5].Terrain=EBoardTerrain::FarmFields; G.Nodes[7].Terrain=EBoardTerrain::Marshland;
    A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,Before,0);
    TestTrue(TEXT("Never claims a costly location beyond the six-move horizon"),A.RouteNodeIDs.Num()<=6 && A.TargetNodeID!=7 && !A.Text.Contains(TEXT("Marshland")));
    Settings->PaidVillagerLookahead=1; G.Nodes[1].Terrain=EBoardTerrain::Marshland;
    R=Before; R.ElapsedTimeUnits=12; R.Resources.Food=20; R.PendingFolkloreTime=2;
    A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,R,0);
    TestEqual(TEXT("Positive Food shortfall charges zero movement Food"),A.Quote.FoodCost,0);
    TestEqual(TEXT("Hunger doubles base before the separate pending delay"),A.Quote.TimeCost,18);
    TestEqual(TEXT("Pending delay retained by pure projection"),R.PendingFolkloreTime,2);
    R.EquippedItems.Slot1=EBoardItem::Boots; R.EquippedItems.Slot2=EBoardItem::Staff;
    A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,R,0);
    TestEqual(TEXT("Two equipped travel items affect the projected actual cost"),A.Quote.TimeCost,7);
    TestEqual(TEXT("Equipment restores affordable movement"),A.Quote.FoodCost,15);
    TestTrue(TEXT("Already equipped protection is acknowledged"),A.Text.Contains(TEXT("keep those Boots handy")));
    auto Clear=R; Clear.DailyWeather.Init(EBoardWeather::Clear,100);
    const auto DryTip=FBoardRunRules::BuildVillagerAdvice(G,*Settings,Clear,0);
    TestTrue(TEXT("Dry Marshland recommends Staff rather than claiming Boots work without Rain"),DryTip.Text.Contains(TEXT("Shepherd's Staff")) && !DryTip.Text.Contains(TEXT("Boots")));
    auto Fog=R; Fog.DailyWeather.Init(EBoardWeather::HeavyFog,100);
    const auto FogTip=FBoardRunRules::BuildVillagerAdvice(G,*Settings,Fog,0);
    TestTrue(TEXT("Fog travel recommends a Lantern"),FogTip.Text.Contains(TEXT("fog")) && FogTip.Text.Contains(TEXT("Lantern")));
    Settings->PaidVillagerLookahead=6;
    // A future Iele retreat is simulated once; the target must be reached through paid re-entry.
    G=PaidAdviceTestGraph(); G.Finish=4; G.Nodes.SetNum(5); G.Links.SetNum(5);
    for(auto& N:G.Nodes) N.bIsFinish=N.NodeID==4;
    G.Nodes[2].Terrain=EBoardTerrain::Marshland; G.Nodes[3].Terrain=G.Nodes[4].Terrain=EBoardTerrain::Rest;
    G.Links[1].Add({3,{}}); G.Links[2]={{4,{}}}; G.Links[4].Reset();
    FBoardRunRules::AssignEnvironmentalMetadata(G);
    R=Before; R.ElapsedTimeUnits=9; R.Resources.Food=1000;
    FBoardFolklorePresence P; P.NodeID=1; P.bIele=true; R.FolkloreAssignments={P};
    A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,R,0);
    TestTrue(TEXT("Conditional forecast includes a real zero-cost retreat and paid re-entry"),A.bIncludesRetreat && A.RouteNodeIDs==TArray<int32>({1,1,2}) && A.DepartureDay==2 && A.Weather==EBoardWeather::Rain);
    // A fork's target must remain on its actual path; no mixing route timing or nodes.
    G=PaidAdviceTestGraph(); G.Links[0].Add({5,{}});
    A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,Before,0);
    int32 Origin=0;
    for(int32 ID:A.RouteNodeIDs)
    {
        TestTrue(TEXT("Every reported step follows a real direct edge"),G.Links[Origin].ContainsByPredicate([&](const auto& L){return L.Destination==ID;}));
        Origin=ID;
    }
    for(auto& N:G.Nodes) N.Terrain=EBoardTerrain::Rest;
    A=FBoardRunRules::BuildVillagerAdvice(G,*Settings,Before,0);
    TestTrue(TEXT("No fabricated warning if only Rest/Finish are ahead"),A.TargetNodeID==INDEX_NONE && A.Text.Contains(TEXT("Nothing too troublesome")) && !A.Text.Contains(TEXT("Rain")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPaidVillagerPurchaseTest,"RomanianPCG.Run.VillagerAdvice.PurchaseAndFreeLessons",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPaidVillagerPurchaseTest::RunTest(const FString&)
{
    auto* Settings=NewObject<UBoardNavigationSettings>(); Settings->bArcadePacing=Settings->bArcadeWeather=false; Settings->MinimumJourneyDays=1; Settings->StartingFood=1000;
    Settings->EarlyTerrainWeights=Settings->LateTerrainWeights={0,100,0,0,0,0};
    Settings->TravelNodeWeight=Settings->LateTravelNodeWeight=100;
    Settings->RumorNodeWeight=Settings->LateRumorNodeWeight=Settings->EncounterNodeWeight=Settings->LateEncounterNodeWeight=0;
    Settings->TravelFoodGain=0; Settings->TravelFolkloreChancePercent=0;
    for(int32 ID:{1,2,3})
    {
        FBoardNodeTypeOverride O; O.BoardSeed=11; O.NodeID=ID; O.NodeType=EBoardNodeType::Rumor; O.RumorFoodPrice=ID==1?3:0;
        Settings->NodeTypeOverrides.Add(O);
    }
    auto* GI=NewObject<UGameInstance>(); auto* Run=NewObject<UBoardRunSubsystem>(GI);
    FString FirstReport;
    for(int32 Trial=0;Trial<2;++Trial)
    {
        auto G=PaidAdviceTestGraph(); G.Links[2].Add({4,{}}); // Node 1 is one stop before the split.
        TestTrue(TEXT("Fresh run certified"),Run->BeginRun(11,G,*Settings));
        TestTrue(TEXT("Replay resets stored local reports"),Run->GetState().PaidVillagerAdvice.IsEmpty());
        Run->CommitMove(G.Nodes[1]); Run->CancelCommittedMove();
        TestTrue(TEXT("Preview/cancel cannot generate or buy a report"),Run->GetState().PaidVillagerAdvice.IsEmpty() && Run->GetState().KnownRumorNodeIDs.IsEmpty());
        Run->CommitMove(G.Nodes[1]); Run->Arrive(G.Nodes[1],999,999);
        TestTrue(TEXT("Pending offer has no free report"),Run->GetState().PaidVillagerAdvice.IsEmpty());
        Run->AdjustResources(0,2-Run->GetState().Resources.Food);
        Run->AdjustResources(-Run->GetState().Resources.Bani,0);
        TestFalse(TEXT("Insufficient Bani cannot buy report"),Run->ResolveRumor(true));
        TestTrue(TEXT("Failed payment produces no report"),Run->GetState().PaidVillagerAdvice.IsEmpty());
        Run->AdjustResources(3,100);
        const auto Before=Run->GetState();
        TestTrue(TEXT("Authored price purchases local report"),Run->ResolveRumor(true));
        const auto& R=Run->GetState();
        TestEqual(TEXT("Paid advice leaves food unchanged"),R.Resources.Food,Before.Resources.Food);
        TestEqual(TEXT("Authored Bani price charged"),R.Resources.Bani,Before.Resources.Bani-3);
        TestEqual(TEXT("Buying spends no conversation time"),R.ElapsedTimeUnits,Before.ElapsedTimeUnits);
        TestEqual(TEXT("Projection emits no live simulation transactions"),R.EventHistory.Num(),Before.EventHistory.Num()+1);
        TestEqual(TEXT("Exactly one stored report"),R.PaidVillagerAdvice.Num(),1);
        const auto Bought=R.PaidVillagerAdvice[0];
        TestTrue(TEXT("Record captures actual seed/progress/after-payment Food"),Bought.Seed==11 && Bought.NodeID==1 && Bought.PurchaseElapsedTime==R.ElapsedTimeUnits && Bought.FoodAfterPayment==R.Resources.Food);
        TestFalse(TEXT("Duplicate purchase rejected"),Run->ResolveRumor(true));
        TestTrue(TEXT("Paid advice is readable local guidance, including multi-road inn comparisons"),!Bought.Text.IsEmpty() && Bought.Text.Len()<900 && !Bought.Text.Contains(TEXT(" -> ")));
        TestTrue(TEXT("Paid advice does not expose hidden folklore"),!Bought.Text.Contains(TEXT("Strigoi")) && !Bought.Text.Contains(TEXT("Iele")) && !Bought.Text.Contains(TEXT("Muma")));
        if(Trial==0) FirstReport=Bought.Text;
        else TestEqual(TEXT("Same seed and purchase state replay the same advice"),Bought.Text,FirstReport);
        Run->CloseVillagerShop(); // Skip optional trade before continuing.
        Run->CommitMove(G.Nodes[2]); Run->Arrive(G.Nodes[2],999,999);
        TestEqual(TEXT("Paid report does not advance first free lesson"),FBoardRunPresentation::VillagerTutorialTitle(R,2),FString(TEXT("Grandma's garlic")));
        const auto GarlicTip=FBoardRunPresentation::VillagerTutorialText(R,2);
        TestTrue(TEXT("Free Garlic tip is short and names the actual Strigoi Food penalty"),GarlicTip.Len()<240 && GarlicTip.Contains(TEXT("garlic")) && GarlicTip.Contains(TEXT("restless dead")) && GarlicTip.Contains(TEXT("dusk")));
        Run->CloseVillagerShop();
        Run->CommitMove(G.Nodes[3]); Run->Arrive(G.Nodes[3],999,999);
        TestEqual(TEXT("Second free lesson stays Pelin"),FBoardRunPresentation::VillagerTutorialTitle(R,3),FString(TEXT("The old crossroads")));
        TestEqual(TEXT("Report does not change with later board progress"),FBoardRunPresentation::PaidVillagerText(R,1),Bought.Text);
        Run->RestoreFolklore(G);
        TestEqual(TEXT("Board metadata restore cannot replace stored report"),FBoardRunPresentation::PaidVillagerText(R,1),Bought.Text);
        const auto Journey=FBoardRunPresentation::JourneyReport(R);
        TestTrue(TEXT("Journey contains purchased facts and free tutorials separately"),Journey.Contains(Bought.Text) && Journey.Contains(TEXT("Grandma's garlic")) && Journey.Contains(TEXT("The old crossroads")));
    }
    // Leaving cannot reveal or save the paid report.
    auto G=PaidAdviceTestGraph(); G.Links[2].Add({4,{}}); Run->BeginRun(11,G,*Settings); Run->CommitMove(G.Nodes[1]); Run->Arrive(G.Nodes[1],999,999);
    const auto Before=Run->GetState(); TestTrue(TEXT("Leaving remains legal"),Run->ResolveRumor(false));
    TestTrue(TEXT("Decline costs one time unit and no exchange Food, and stores no report"),Run->GetState().ElapsedTimeUnits==Before.ElapsedTimeUnits+1 && Run->GetState().Resources.Food==Before.Resources.Food && Run->GetState().PaidVillagerAdvice.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInnComparisons,"RomanianPCG.Run.LocalInn.RouteComparison",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInnComparisons::RunTest(const FString&)
{
    auto* Settings=NewObject<UBoardNavigationSettings>();
    FBoardNavigationGraph G; G.Start=0; G.Finish=6; G.Nodes.SetNum(7); G.Links.SetNum(7);
    for(int32 I=0;I<7;++I) {G.Nodes[I].NodeID=I;G.Nodes[I].Terrain=EBoardTerrain::FarmFields;}
    G.Nodes[1].NodeType=EBoardNodeType::Rumor; G.Nodes[1].bLocalInn=true;
    G.Nodes[4].Terrain=EBoardTerrain::Marshland;
    G.Nodes[2].WorldPosition=FVector(100,0,0);
    G.Nodes[3].WorldPosition=FVector(100,100,0); // North branch from fork.
    G.Nodes[4].WorldPosition=FVector(200,0,0); // East branch from fork.
    G.Nodes[6].WorldPosition=FVector(100,300,0); // Finish defines North from the fork.
    G.Nodes[6].bIsFinish=true;G.Nodes[6].Terrain=EBoardTerrain::Rest;
    for(const auto& Pair:TArray<FIntPoint>{{0,1},{1,2},{2,3},{2,4},{3,5},{4,5},{5,6}})
        G.Links[Pair.X].Add({Pair.Y,{}});
    FBoardRunState State;FBoardRunRules::Initialize(State,*Settings,42,1);
    State.CurrentDeadline=State.InitialDeadline=500;State.Resources.Food=200;
    for(const auto Difficulty:{EBoardDifficulty::Easy,EBoardDifficulty::Medium,EBoardDifficulty::Hard})
    {
        State.Difficulty=Difficulty;
        const auto Advice=FBoardRunRules::BuildVillagerAdvice(G,*Settings,State,1);
        TestTrue(TEXT("Inn compares both roads and names their terrain"),Advice.Text.Contains(TEXT("Farm Fields")) && Advice.Text.Contains(TEXT("Marshland")) && Advice.Text.Contains(TEXT("North")) && Advice.Text.Contains(TEXT("East")));
        TestFalse(TEXT("Inn does not expose hidden folklore names"),Advice.Text.Contains(TEXT("Strigoi")) || Advice.Text.Contains(TEXT("Iele")));
        TestFalse(TEXT("Inn no longer appends an estimate disclaimer"),Advice.Text.Contains(TEXT("These are estimates")) || Advice.Text.Contains(TEXT("weather may change")));
        TestTrue(TEXT("Marshland branch uses a compact weather warning"),Advice.JournalText.Contains(TEXT("rain slows marsh crossings")));
        TestTrue(TEXT("Each road has a brief directional terrain/weather note"),Advice.JournalText.Contains(TEXT("rainy afternoons need extra time and food"))
            && Advice.JournalText.Contains(TEXT("North")) && Advice.JournalText.Contains(TEXT("East"))
            && Advice.JournalText.Len()<180);
        TestFalse(TEXT("Terrain warnings disclose no folklore"),Advice.JournalText.Contains(TEXT("Strigoi")) || Advice.JournalText.Contains(TEXT("Iele")));
    }
    return true;
}
#endif
