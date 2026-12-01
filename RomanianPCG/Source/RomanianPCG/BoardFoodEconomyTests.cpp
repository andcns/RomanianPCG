#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
constexpr auto BoardFoodEconomyTestsFlags=EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter;
FBoardRunState Fresh(const UBoardNavigationSettings& S)
{
    FBoardRunState State; FBoardRunRules::Initialize(State,S,7,0);
    State.DailyWeather[0]=EBoardWeather::Clear; State.ElapsedTimeUnits=3; // Noon: ordinary economy baseline.
    return State;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardTravelFoodTests,"RomanianPCG.Run.FoodTravelCosts",BoardFoodEconomyTestsFlags)
bool FBoardTravelFoodTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    for(int32 W=0;W<3;++W) for(int32 Phase=0;Phase<4;++Phase) for(int32 T=0;T<6;++T)
    {
        auto State=Fresh(*S); State.Resources.Food=100;
        State.DailyWeather[0]=static_cast<EBoardWeather>(W); State.ElapsedTimeUnits=Phase*3;
        const auto Terrain=static_cast<EBoardTerrain>(T);
        const auto Fed=FBoardRunRules::QuoteMove(State,*S,Terrain);
        TestEqual(TEXT("Food is triple base time in every terrain/phase/weather"),Fed.FoodCost,T==0 ? 0 : 3*Fed.BaseTimeCost);
        TestEqual(TEXT("Fed time equals base"),Fed.TimeCost,Fed.BaseTimeCost);
        State.Resources.Food=0;
        const auto Hungry=FBoardRunRules::QuoteMove(State,*S,Terrain);
        TestEqual(TEXT("Zero food charges no food"),Hungry.FoodCost,0);
        TestEqual(TEXT("Zero food doubles time only"),Hungry.TimeCost,T==0 ? 1 : 2*Fed.BaseTimeCost);
    }
    FBoardNavigationNode N; N.NodeID=1; N.Terrain=EBoardTerrain::FarmFields;
    for(int32 Food:{8,6,4,0})
    {
        auto State=Fresh(*S); State.Resources.Food=Food;
        const auto Quote=FBoardRunRules::QuoteMove(State,*S,N.Terrain);
        const bool Fed=Food>=6;
        TestEqual(TEXT("Two-time move threshold"),Quote.TimeCost,Fed ? 2 : 4);
        TestEqual(TEXT("Full requirement or zero food charged"),Quote.FoodCost,Fed ? 6 : 0);
        FBoardRunRules::Arrive(State,*S,N,Quote.TimeCost,Quote.FoodCost);
        TestEqual(TEXT("Insufficient positive food is retained"),State.Resources.Food,Fed ? Food-6 : Food);
        TestEqual(TEXT("Committed time is charged"),State.ElapsedTimeUnits,3+Quote.TimeCost);
        TestTrue(TEXT("Food cannot become negative"),State.Resources.Food>=0);
        TestTrue(TEXT("Hunger alone is nonfatal"),State.Status==EBoardRunStatus::InProgress);
    }
    auto State=Fresh(*S); State.Resources.Food=4; State.ElapsedTimeUnits=11;
    State.DailyWeather[1]=EBoardWeather::Rain;
    const auto Quote=FBoardRunRules::QuoteMove(State,*S,N.Terrain);
    FBoardRunRules::Arrive(State,*S,N,Quote.TimeCost,Quote.FoodCost);
    TestEqual(TEXT("Departure threshold quote crosses midnight unchanged"),State.ElapsedTimeUnits,15);
    TestEqual(TEXT("Next phase uses rainy noon with insufficient food"),FBoardRunRules::QuoteMove(State,*S,N.Terrain).TimeCost,6);
    State=Fresh(*S); State.Resources.Food=0; State.ElapsedTimeUnits=State.CurrentDeadline-1;
    N.Terrain=EBoardTerrain::Rest; N.bIsFinish=true;
    FBoardRunRules::Arrive(State,*S,N,FBoardRunRules::QuoteMove(State,*S,N.Terrain).TimeCost);
    TestTrue(TEXT("Hungry final legal Rest move reaches Finish"),State.Status==EBoardRunStatus::Succeeded);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardRumorFoodTests,"RomanianPCG.Run.FoodRumorTransactions",BoardFoodEconomyTestsFlags)
bool FBoardRumorFoodTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    FBoardNavigationNode N; N.NodeID=1; N.NodeType=EBoardNodeType::Rumor; N.Terrain=EBoardTerrain::FarmFields;
    N.RumorFoodPrice=3;
    auto State=Fresh(*S); State.Resources.Food=9; State.Resources.Bani=3;
    FBoardRunRules::Arrive(State,*S,N,FBoardRunRules::QuoteMove(State,*S,N.Terrain).TimeCost);
    TestEqual(TEXT("Arrival spends travel food only"),State.Resources.Food,3);
    TestFalse(TEXT("Paid information hidden before decision"),State.LastRumorResult.bInformationGained);
    TestTrue(TEXT("Exact exchange price affordable"),FBoardRunRules::CanPayRumor(State));
    auto Blocked=State;
    FBoardNavigationNode Other=N; Other.NodeID=2;
    FBoardRunRules::Arrive(Blocked,*S,Other,2);
    TestEqual(TEXT("Pending choice blocks next arrival"),Blocked.NodeID,State.NodeID);
    TestTrue(TEXT("Explicit pay succeeds"),FBoardRunRules::ResolveRumor(State,true));
    TestEqual(TEXT("Paid advice does not consume food"),State.Resources.Food,3);
    TestEqual(TEXT("Advice costs Bani"),State.Resources.Bani,0);
    TestEqual(TEXT("Bani captured in result"),State.LastRumorResult.BaniSpent,3);
    TestTrue(TEXT("Information learned once"),State.KnownRumorNodeIDs==TArray<int32>{1});
    TestEqual(TEXT("Payment adds no time"),State.ElapsedTimeUnits,5);
    TestFalse(TEXT("Duplicate payment rejected"),FBoardRunRules::ResolveRumor(State,true));
    TestFalse(TEXT("Duplicate decline rejected"),FBoardRunRules::ResolveRumor(State,false));
    FBoardRunRules::Arrive(State,*S,N,2,6);
    TestEqual(TEXT("Reopened popup has no second transaction"),State.EventHistory.Num(),1);
    for(int32 W=0;W<3;++W) for(int32 Phase=0;Phase<4;++Phase)
    {
        State=Fresh(*S); State.Resources.Food=0; State.Resources.Bani=0; State.ElapsedTimeUnits=Phase*3;
        State.DailyWeather[0]=static_cast<EBoardWeather>(W);
        const int32 Before=State.ElapsedTimeUnits,Move=FBoardRunRules::QuoteMove(State,*S,N.Terrain).TimeCost;
        FBoardRunRules::Arrive(State,*S,N,Move);
        TestEqual(TEXT("Paid arrival charges movement only before explicit decision"),State.ElapsedTimeUnits-Before,Move);
        TestFalse(TEXT("Insufficient Bani disables payment"),FBoardRunRules::CanPayRumor(State));
        TestFalse(TEXT("Unaffordable payment rejected authoritatively"),FBoardRunRules::ResolveRumor(State,true));
        TestEqual(TEXT("Rejected payment does not resolve choice"),State.PendingRumorNodeID,1);
        TestTrue(TEXT("Explicit decline succeeds"),FBoardRunRules::ResolveRumor(State,false));
        TestEqual(TEXT("Decline always one extra time unit"),State.ElapsedTimeUnits-Before-Move,1);
        TestFalse(TEXT("Decline reveals nothing"),State.LastRumorResult.bInformationGained);
        TestFalse(TEXT("Decline stores no knowledge"),State.KnownRumorNodeIDs.Contains(1));
        TestEqual(TEXT("Decline spends no exchange food"),State.Resources.Food,0);
    }
    State=Fresh(*S); State.Resources.Food=9;
    FBoardRunRules::Arrive(State,*S,N,2);
    TestTrue(TEXT("Affordable player may explicitly decline"),FBoardRunRules::ResolveRumor(State,false));
    TestEqual(TEXT("Affordable decline retains food"),State.Resources.Food,3);
    State=Fresh(*S); State.Resources.Food=0; N.RumorFoodPrice=0;
    FBoardRunRules::Arrive(State,*S,N,4);
    TestTrue(TEXT("Free rumour resolves at zero food"),State.LastRumorResult.bResolved && State.LastRumorResult.bInformationGained);
    TestEqual(TEXT("Free rumour adds no time"),State.ElapsedTimeUnits,7);
    TestEqual(TEXT("Free rumour no pending choice"),State.PendingRumorNodeID,INDEX_NONE);
    N.RumorFoodPrice=3; State=Fresh(*S); State.Resources.Food=0; State.ElapsedTimeUnits=State.CurrentDeadline-5;
    FBoardRunRules::Arrive(State,*S,N,4);
    TestTrue(TEXT("Still active before decline"),State.Status==EBoardRunStatus::InProgress);
    FBoardRunRules::ResolveRumor(State,false);
    TestTrue(TEXT("Decline can exhaust time"),State.Status==EBoardRunStatus::Expired);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardFoodGainTests,"RomanianPCG.Run.FoodGainsAndIdempotence",BoardFoodEconomyTestsFlags)
bool FBoardFoodGainTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    auto State=Fresh(*S); State.Resources.Food=0;
    FBoardNavigationNode N; N.NodeID=1; N.Terrain=EBoardTerrain::FarmFields; N.FoodGain=6;
    FBoardRunRules::Arrive(State,*S,N,4,0);
    TestEqual(TEXT("Hungry fruit farm grants six after movement"),State.Resources.Food,6);
    const auto After=State;
    FBoardRunRules::Arrive(State,*S,N,4,0);
    TestEqual(TEXT("Food reward cannot repeat"),State.Resources.Food,6);
    TestEqual(TEXT("Repeated arrival spends no time"),State.ElapsedTimeUnits,After.ElapsedTimeUnits);
    TestEqual(TEXT("One arrival recorded"),State.MovesCompleted,1);
    State=Fresh(*S); State.Resources.Food=0; N.Terrain=EBoardTerrain::Rest; N.FoodGain=0;
    FBoardRunRules::Arrive(State,*S,N,FBoardRunRules::QuoteMove(State,*S,N.Terrain).TimeCost,0);
    TestEqual(TEXT("Rest has no automatic food reward"),State.Resources.Food,0);
    TestTrue(TEXT("Food remains non-fatal"),State.Status==EBoardRunStatus::InProgress);
    State=Fresh(*S); State.Resources.Food=0; State.ElapsedTimeUnits=State.CurrentDeadline-4;
    N.Terrain=EBoardTerrain::FarmFields; N.FoodGain=6;
    FBoardRunRules::Arrive(State,*S,N,4,0);
    TestTrue(TEXT("Time exhaustion is failure"),State.Status==EBoardRunStatus::Expired);
    TestEqual(TEXT("Expired arrival cannot grant food"),State.Resources.Food,0);
    return true;
}
#endif
