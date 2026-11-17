#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunSubsystem.h"
#include "BoardRunPresentation.h"
#include "BoardEnvironmentTags.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardCrossroadsRolesTests,"RomanianPCG.Run.Folklore.CrossroadsNodeRoles",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardCrossroadsRolesTests::RunTest(const FString&)
{
    auto* Settings=NewObject<UBoardNavigationSettings>(); Settings->bArcadePacing=Settings->bArcadeWeather=false;
    // Unknown roles (including a future Merchant) fail the explicit allowlist.
    for(auto Type:{EBoardNodeType::Travel,EBoardNodeType::Graveyard,EBoardNodeType::Rumor,static_cast<EBoardNodeType>(255)})
    for(auto Terrain:{EBoardTerrain::Forest,EBoardTerrain::Rest})
    for(int32 Chance:{0,100})
    {
        FBoardNavigationGraph G; G.Start=0; G.Finish=4; G.Links.SetNum(5);
        for(int32 I=0;I<5;++I) G.Nodes.Add({I,FVector::ZeroVector,I,I==4});
        G.Links[0].Add({1,{}}); G.Links[1].Add({2,{}}); G.Links[1].Add({3,{}});
        G.Links[2].Add({4,{}}); G.Links[3].Add({4,{}});
        G.Nodes[1].NodeType=Type; G.Nodes[1].Terrain=Terrain;
        FBoardRunRules::AssignEnvironmentalMetadata(G);
        // Even conflicting authored tags must not make a safe role eligible.
        G.Nodes[1].EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest);
        G.Nodes[1].EnvironmentalTags.AddTag(BoardEnvironmentTags::BurialGround);
        Settings->TravelFolkloreChancePercent=Chance;
        FBoardRunRules::AssignFolklore(G,*Settings,11);
        const bool Eligible=Terrain!=EBoardTerrain::Rest && (Type==EBoardNodeType::Travel || Type==EBoardNodeType::Graveyard);
        const bool Present=Eligible && (Type==EBoardNodeType::Graveyard || Chance==100);
        const auto& N=G.Nodes[1]; const auto& P=N.FolklorePresence;
        TestTrue(TEXT("Every node label retains truthful junction geometry"),N.bAtCrossroads);
        TestEqual(TEXT("Encounter guaranteed / Travel configurable / safe roles excluded"),P.bStrigoi && P.bIele && P.bMuma,Present);
        if(!Present) TestFalse(TEXT("No partial folklore presence on excluded/zero-chance nodes"),P.bStrigoi || P.bIele || P.bMuma);
        FBoardRunState State; FBoardRunRules::Initialize(State,*Settings,11,0);
        State.NodeID=1; State.ArrivedNodeIDs.Add(1); State.Resources.Food=10;
        auto Forged=P; Forged.bStrigoi=Forged.bIele=Forged.bMuma=true; State.FolkloreAssignments={Forged};
        FBoardMovementRecord D; D.Origin=0; D.Destination=1; D.Phase=EBoardTimePhase::Evening; D.Weather=EBoardWeather::HeavyFog;
        FBoardRunRules::ResolveFolklore(State,*Settings,N,D);
        TestEqual(TEXT("Resolver independently rejects excluded roles even with stale presence"),State.FolkloreHistory.Num(),Eligible?1:0);
        if(!Eligible)
        {
            TestEqual(TEXT("Safe roles retain Food"),State.Resources.Food,10);
            TestEqual(TEXT("Safe roles retain position"),State.NodeID,1);
            TestEqual(TEXT("Safe roles never schedule delay"),State.PendingFolkloreTime,0);
            const auto Card=FBoardRunPresentation::NodeDebugCard(N,{},State);
            TestTrue(TEXT("Safe crossroads card reports no eligible folklore"),Card.Contains(TEXT("Crossroads")) && Card.Contains(TEXT("Folklore: None")));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardCrossroadsRetreatTests,"RomanianPCG.Run.Folklore.CrossroadsSameEveningReturn",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardCrossroadsRetreatTests::RunTest(const FString&)
{
    for(auto Type:{EBoardNodeType::Travel,EBoardNodeType::Graveyard})
    {
        auto* Settings=NewObject<UBoardNavigationSettings>(); Settings->bArcadePacing=Settings->bArcadeWeather=false; Settings->MinimumJourneyDays=1;
        Settings->EarlyTerrainWeights=Settings->LateTerrainWeights={0,100,0,0,0,0};
        Settings->TravelNodeWeight=Settings->LateTravelNodeWeight=100;
        Settings->RumorNodeWeight=Settings->LateRumorNodeWeight=Settings->EncounterNodeWeight=Settings->LateEncounterNodeWeight=0;
        Settings->TravelFolkloreChancePercent=100; Settings->TravelFoodGain=0;
        FBoardNodeTypeOverride O; O.BoardSeed=11; O.NodeID=2; O.NodeType=Type; Settings->NodeTypeOverrides={O};
        FBoardNavigationGraph G; G.Start=0; G.Finish=8; G.Links.SetNum(9);
        for(int32 I=0;I<9;++I) G.Nodes.Add({I,FVector::ZeroVector,800-I,I==8});
        G.Links[0].Add({1,{}}); G.Links[1].Add({2,{}}); G.Links[2].Add({3,{}}); G.Links[2].Add({4,{}});
        G.Links[3].Add({5,{}}); G.Links[4].Add({5,{}}); G.Links[5].Add({6,{}}); G.Links[6].Add({7,{}}); G.Links[7].Add({8,{}});
        auto* GI=NewObject<UGameInstance>(); auto* Run=NewObject<UBoardRunSubsystem>(GI);
        if(!TestTrue(TEXT("Fixture certified"),Run->BeginRun(11,G,*Settings))) return false;
        TestFalse(TEXT("Predecessor has no Iele presence"),G.Nodes[1].FolklorePresence.bIele);
        TestTrue(TEXT("Actual junction contains seeded Iele"),G.Nodes[2].bAtCrossroads && G.Nodes[2].FolklorePresence.bIele);
        auto& R=const_cast<FBoardRunState&>(Run->GetState());
        R.NodeID=1; R.ArrivedNodeIDs.AddUnique(1); R.ElapsedTimeUnits=9; R.CurrentDeadline=R.InitialDeadline=1000;
        R.Resources.Food=1000; R.DailyWeather.Init(EBoardWeather::Clear,100);
        // Isolate Iele from the higher-priority Strigoi rule on an Encounter.
        R.FolkloreAssignments[2].bStrigoi=false;
        const auto First=Run->CommitMove(G.Nodes[2]); Run->Arrive(G.Nodes[2],999,999);
        TestEqual(TEXT("Retreat returns to committed previous gameplay node"),R.NodeID,1);
        TestEqual(TEXT("Retreat adds no extra time"),R.ElapsedTimeUnits,9+First.TimeCost);
        TestEqual(TEXT("Retreat adds no extra Food debit"),R.Resources.Food,1000-First.FoodCost);
        TestEqual(TEXT("Iele resolved exactly once"),R.FolkloreHistory.Num(),1);
        TestTrue(TEXT("Route assessment preserves paid re-entry"),Run->AssessRemaining().bEvaluationSucceeded);
        TestEqual(TEXT("Return departure is still Evening"),FBoardRunRules::GetTurn(R).Phase,EBoardTimePhase::Evening);
        const auto Card=FBoardRunPresentation::NodeDebugCard(G.Nodes[2],Run->GetMoveQuote(G.Nodes[2].Terrain),R);
        TestTrue(TEXT("Return card is inactive even during Evening"),Card.Contains(TEXT("Crossroads")) && Card.Contains(TEXT("Already resolved; no repeat effect.")) && !Card.Contains(TEXT("sends you back")));
        const auto Retry=Run->CommitMove(G.Nodes[2]); Run->Arrive(G.Nodes[2],999,999);
        TestEqual(TEXT("Second pass reaches crossroads without another retreat"),R.NodeID,2);
        TestEqual(TEXT("Second pass does not reactivate Iele"),R.FolkloreHistory.Num(),1);
        TestEqual(TEXT("Two real paid journeys only"),R.MovementHistory.Num(),2);
        TestEqual(TEXT("Re-entry pays exactly its own travel time"),R.ElapsedTimeUnits,9+First.TimeCost+Retry.TimeCost);
    }
    return true;
}
#endif
