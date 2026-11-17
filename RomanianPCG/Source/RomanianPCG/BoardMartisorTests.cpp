#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunSubsystem.h"
#include "BoardRunPresentation.h"
#include "BoardEnvironmentTags.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

namespace
{
FBoardRunState MartisorState(const UBoardNavigationSettings& S,int32 Phase,int32 Food)
{
    FBoardRunState R; FBoardRunRules::Initialize(R,S,7,0); R.ElapsedTimeUnits=Phase*3;
    R.CurrentDeadline=R.InitialDeadline=1000; R.DailyWeather.Init(EBoardWeather::Clear,100); R.Resources.Food=Food; return R;
}
FBoardNavigationGraph MartisorGraph()
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=8; G.Links.SetNum(9);
    for(int32 I=0;I<9;++I) { G.Nodes.Add({I,FVector::ZeroVector,I,I==8}); if(I<8) G.Links[I].Add({I+1,{}}); }
    return G;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMartisorMatrix,"RomanianPCG.Run.Martisor.AllNodeTypesAndPhases",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMartisorMatrix::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    for(auto Type:{EBoardNodeType::Travel,EBoardNodeType::Rumor,EBoardNodeType::Graveyard})
    for(int32 Phase=0;Phase<4;++Phase) for(int32 Weather=0;Weather<3;++Weather)
    for(int32 Reward:{0,1,2,6}) for(int32 Food:{0,5,100}) for(bool Equipped:{false,true})
    {
        auto R=MartisorState(*S,Phase,Food); R.DailyWeather.Init(static_cast<EBoardWeather>(Weather),100);
        if(Equipped) R.EquippedItems.Slot2=EBoardItem::Martisor;
        FBoardNavigationNode N; N.NodeID=1; N.NodeType=Type; N.Terrain=EBoardTerrain::FarmFields; N.FoodGain=Reward;
        N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Farm);
        const auto Q=FBoardRunRules::QuoteMove(R,*S,N.Terrain); const auto Before=R;
        const auto F=FBoardRunRules::QuoteArrivalFood(R,N,Q.TimeCost,Q.FoodCost);
        const int32 AfterTravel=FMath::Max(0,Food-Q.FoodCost);
        const int32 Expected=Phase!=0 ? Reward : Equipped ? (Reward>0 ? Reward+1 : 0) : Reward>0 ? 0 : -FMath::Min(1,AfterTravel);
        TestEqual(TEXT("All node roles and original reward sizes follow the Morning table"),F.FoodDelta,Expected);
        TestEqual(TEXT("Preview retains original authored reward"),F.OriginalReward,Reward);
        TestTrue(TEXT("Preview cannot mutate resources, clock, equipment, weather or visitation"),R.Resources.Food==Before.Resources.Food && R.ElapsedTimeUnits==Before.ElapsedTimeUnits && R.EquippedItems.Slot2==Before.EquippedItems.Slot2 && R.DailyWeather==Before.DailyWeather && R.ArrivedNodeIDs==Before.ArrivedNodeIDs);
        auto WithoutItem=R; WithoutItem.EquippedItems={}; const auto Bare=FBoardRunRules::QuoteMove(WithoutItem,*S,N.Terrain);
        TestTrue(TEXT("Martisor never changes the current travel quote"),Q.BaseTimeCost==Bare.BaseTimeCost && Q.TimeCost==Bare.TimeCost && Q.FoodCost==Bare.FoodCost);
        FBoardRunRules::Arrive(R,*S,N,Q.TimeCost,Q.FoodCost);
        TestEqual(TEXT("Actual arrival matches preview after the travel debit"),R.Resources.Food,AfterTravel+Expected);
        const auto Arrived=R; FBoardRunRules::Arrive(R,*S,N,Q.TimeCost,Q.FoodCost);
        TestTrue(TEXT("Duplicate arrival cannot repeat a reward or penalty"),R.Resources.Food==Arrived.Resources.Food && R.MovesCompleted==Arrived.MovesCompleted);
    }
    for(bool Tagged:{false,true}) for(bool Equipped:{false,true})
    {
        auto R=MartisorState(*S,0,100); if(Equipped) R.EquippedItems.Slot1=EBoardItem::Martisor;
        FBoardNavigationNode N; N.NodeID=1; N.Terrain=EBoardTerrain::Hills; N.FoodGain=2;
        if(Tagged) N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Farm);
        const auto Q=FBoardRunRules::QuoteMove(R,*S,N.Terrain); const auto F=FBoardRunRules::QuoteArrivalFood(R,N,Q.TimeCost,Q.FoodCost);
        TestEqual(TEXT("Authored Farm feature works on another terrain; non-Farm remains ordinary"),F.FoodDelta,Tagged ? Equipped?3:0 : 2);
    }
    auto R=MartisorState(*S,0,0); R.EquippedItems.Slot1=EBoardItem::Martisor;
    FBoardNavigationNode N; N.NodeID=1; N.Terrain=EBoardTerrain::FarmFields; N.FoodGain=MAX_int32;
    TestEqual(TEXT("Bonus addition cannot overflow Food"),FBoardRunRules::QuoteArrivalFood(R,N,2,0).FoodDelta,MAX_int32);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMartisorCommit,"RomanianPCG.Run.Martisor.CommittedArrivalAndCards",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMartisorCommit::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; S->MinimumJourneyDays=1; S->StartingFood=100;
    S->EarlyTerrainWeights=S->LateTerrainWeights={0,100,0,0,0,0}; S->TravelFoodGain=0;
    S->TravelNodeWeight=S->LateTravelNodeWeight=100;
    S->RumorNodeWeight=S->LateRumorNodeWeight=S->EncounterNodeWeight=S->LateEncounterNodeWeight=0;
    S->TravelFolkloreChancePercent=0;
    FBoardNodeTypeOverride O; O.BoardSeed=7; O.NodeID=1; O.FoodGain=2; S->NodeTypeOverrides={O};
    auto* GI=NewObject<UGameInstance>(); auto* Run=NewObject<UBoardRunSubsystem>(GI); auto G=MartisorGraph();
    if(!TestTrue(TEXT("Run certified using the new shared arrival rule"),Run->BeginRun(7,G,*S))) return false;
    auto& R=const_cast<FBoardRunState&>(Run->GetState()); R.ElapsedTimeUnits=2; R.CurrentDeadline=1000; R.DailyWeather.Init(EBoardWeather::Clear,100);
    const auto Q=Run->GetMoveQuote(G.Nodes[1].Terrain);
    auto Card=FBoardRunPresentation::NodeDebugCard(G.Nodes[1],Q,R,false);
    TestTrue(TEXT("Missing item card shows original, blocked and zero gain separately from travel cost"),Card.Contains(TEXT("Food reward: +2")) && Card.Contains(TEXT("reward blocked")) && Card.Contains(TEXT("Total Food gain: 0")) && Card.Contains(TEXT("Travel: 4 hours | 6 Food")));
    TestTrue(TEXT("Development fixture owns Martisor"),Run->DebugUnlockInventory());
    TestTrue(TEXT("Actual second slot equips Martisor"),Run->EquipItem(1,EBoardItem::Martisor));
    Card=FBoardRunPresentation::NodeDebugCard(G.Nodes[1],Run->GetMoveQuote(G.Nodes[1].Terrain),R,false);
    TestTrue(TEXT("Idle equipment refresh changes only the arrival preview"),Card.Contains(TEXT("Martisor bonus: +1")) && Card.Contains(TEXT("Total Food gain: +3")) && Card.Contains(TEXT("Travel: 4 hours | 6 Food")));
    Run->CommitMove(G.Nodes[1]); Run->CancelCommittedMove();
    TestTrue(TEXT("Cancel keeps resources, time and visit untouched"),R.Resources.Food==100 && R.ElapsedTimeUnits==2 && !R.ArrivedNodeIDs.Contains(1));
    Run->CommitMove(G.Nodes[1]);
    TestFalse(TEXT("Equipment cannot change a committed result"),Run->EquipItem(1,EBoardItem::None));
    // Caller-supplied metadata cannot replace the frozen run node or its original reward.
    auto Spoof=G.Nodes[1]; Spoof.FoodGain=999; Spoof.Terrain=EBoardTerrain::Hills;
    Run->Arrive(Spoof,999,999);
    TestEqual(TEXT("Morning departure remains active on Noon arrival"),R.Resources.Food,97);
    TestEqual(TEXT("Normal committed time preserved"),R.ElapsedTimeUnits,4);
    const auto M=R.MovementHistory.Last();
    TestTrue(TEXT("History separates movement spending, original reward and bonus"),M.FoodSpent==6 && M.FoodReward==3 && M.ArrivalFood.OriginalReward==2 && M.ArrivalFood.Bonus==1 && M.ArrivalFood.FoodDelta==3 && M.Phase==EBoardTimePhase::Morning);
    TestTrue(TEXT("Item is not consumed"),R.EquippedItems.Contains(EBoardItem::Martisor));
    const int32 Events=R.EventHistory.Num(); Run->Arrive(G.Nodes[1],999,999);
    TestTrue(TEXT("Duplicate callback has no Food or history effect"),R.Resources.Food==97 && R.MovementHistory.Num()==1 && R.EventHistory.Num()==Events);
    Run->RestoreFolklore(G);
    TestTrue(TEXT("Metadata restore preserves exactly-once Food history"),R.MovementHistory.Last().ArrivalFood.FoodDelta==3 && R.Resources.Food==97);
    TestTrue(TEXT("Journey and feedback use recorded final Food facts"),FBoardRunPresentation::JourneyReport(R).Contains(M.ArrivalFood.Reason) && FBoardRunPresentation::MovementFeedback(M).Contains(M.ArrivalFood.Reason));
    G.Nodes[2].FolklorePresence.bIele=true; G.Nodes[2].bAtCrossroads=true;
    const auto Hidden=FBoardRunPresentation::NodeDebugCard(G.Nodes[2],Q,R,false);
    TestFalse(TEXT("Normal reward card reveals no unresolved folklore assignment"),Hidden.Contains(TEXT("Iele")) || Hidden.Contains(TEXT("Folklore:")));
    TestTrue(TEXT("Replay resets Food outcomes and equipment"),Run->BeginRun(7,G,*S) && Run->GetState().MovementHistory.IsEmpty() && !Run->GetState().EquippedItems.Contains(EBoardItem::Martisor));
    return true;
}
#endif
