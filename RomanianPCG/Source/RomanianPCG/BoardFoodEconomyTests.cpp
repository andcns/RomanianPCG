#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
constexpr auto Flags=EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter;
FBoardRunState Fresh(const UBoardNavigationSettings& S)
{
    FBoardRunState State; FBoardRunRules::Initialize(State,S,7,0);
    State.DailyWeather[0]=EBoardWeather::Clear;
    return State;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardTravelFoodTests,"RomanianPCG.Run.FoodTravelCosts",Flags)
bool FBoardTravelFoodTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>();
    for(int32 W=0;W<3;++W) for(int32 Phase=0;Phase<4;++Phase) for(int32 T=0;T<6;++T)
    {
        auto State=Fresh(*S); State.Resources.Food=100;
        State.DailyWeather[0]=static_cast<EBoardWeather>(W); State.ElapsedTimeUnits=Phase*3;
        const auto Terrain=static_cast<EBoardTerrain>(T);
        const auto Fed=FBoardRunRules::QuoteMove(State,*S,Terrain);
        TestEqual(TEXT("Food is triple base time in every terrain/phase/weather"),Fed.FoodCost,3*Fed.BaseTimeCost);
        TestEqual(TEXT("Fed time equals base"),Fed.TimeCost,Fed.BaseTimeCost);
        State.Resources.Food=0;
        const auto Hungry=FBoardRunRules::QuoteMove(State,*S,Terrain);
        TestEqual(TEXT("Zero food charges no food"),Hungry.FoodCost,0);
        TestEqual(TEXT("Zero food doubles time only"),Hungry.TimeCost,2*Fed.BaseTimeCost);
    }
    FBoardNavigationNode N; N.NodeID=1; N.Terrain=EBoardTerrain::FarmFields;
    auto State=Fresh(*S); State.Resources.Food=12;
    auto Quote=FBoardRunRules::QuoteMove(State,*S,N.Terrain);
    TestEqual(TEXT("Example two-time move"),Quote.TimeCost,2);
    TestEqual(TEXT("Example six-food cost"),Quote.FoodCost,6);
    FBoardRunRules::Arrive(State,*S,N,Quote.TimeCost,Quote.FoodCost);
    TestEqual(TEXT("Food actually deducted"),State.Resources.Food,6);
    State=Fresh(*S); State.Resources.Food=3;
    FBoardRunRules::Arrive(State,*S,N,FBoardRunRules::Quote(State,*S,N.Terrain));
    TestEqual(TEXT("Partial food clamps at zero without debt"),State.Resources.Food,0);
    TestEqual(TEXT("Partial food does not trigger hunger until next move"),State.ElapsedTimeUnits,2);
    TestTrue(TEXT("Zero food is not failure"),State.Status==EBoardRunStatus::InProgress);
    TestEqual(TEXT("Next move uses doubled time"),FBoardRunRules::Quote(State,*S,N.Terrain),4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardRumorFoodTests,"RomanianPCG.Run.FoodRumorTransactions",Flags)
bool FBoardRumorFoodTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>();
    FBoardNavigationNode N; N.NodeID=1; N.NodeType=EBoardNodeType::Rumor; N.Terrain=EBoardTerrain::FarmFields;
    N.RumorFoodPrice=3;
    auto State=Fresh(*S); State.Resources.Food=9;
    FBoardRunRules::Arrive(State,*S,N,FBoardRunRules::Quote(State,*S,N.Terrain));
    TestEqual(TEXT("Travel six plus rumour three"),State.Resources.Food,0);
    TestTrue(TEXT("Affordable information granted"),State.LastRumorResult.bInformationGained && State.KnownRumorNodeIDs.Contains(1));
    TestEqual(TEXT("Paid exchange spends no additional time"),State.ElapsedTimeUnits,2);
    const auto Paid=State;
    FBoardRunRules::Arrive(State,*S,N,2,6);
    TestEqual(TEXT("Repeated arrival cannot buy twice"),State.ElapsedTimeUnits,Paid.ElapsedTimeUnits);
    TestEqual(TEXT("Knowledge recorded once"),State.KnownRumorNodeIDs.Num(),1);
    for(int32 W=0;W<3;++W) for(int32 Phase=0;Phase<4;++Phase)
    {
        State=Fresh(*S); State.Resources.Food=0; State.ElapsedTimeUnits=Phase*3;
        State.DailyWeather[0]=static_cast<EBoardWeather>(W);
        const int32 Before=State.ElapsedTimeUnits,Move=FBoardRunRules::Quote(State,*S,N.Terrain);
        TestEqual(TEXT("Preview includes one fixed exchange penalty"),FBoardRunRules::QuoteNodeTime(State,*S,N),Move+1);
        FBoardRunRules::Arrive(State,*S,N,Move);
        TestEqual(TEXT("Failed exchange always one time unit"),State.ElapsedTimeUnits-Before-Move,1);
        TestFalse(TEXT("Failed exchange reveals nothing"),State.LastRumorResult.bInformationGained);
        TestFalse(TEXT("No knowledge stored on failure"),State.KnownRumorNodeIDs.Contains(1));
        TestEqual(TEXT("Failed exchange never creates food debt"),State.Resources.Food,0);
    }
    State=Fresh(*S); State.Resources.Food=7;
    FBoardRunRules::Arrive(State,*S,N,2);
    TestEqual(TEXT("Insufficient remaining food is not partially sold"),State.Resources.Food,1);
    TestFalse(TEXT("Partial payment does not reveal information"),State.LastRumorResult.bInformationGained);
    State=Fresh(*S); State.Resources.Food=0; N.RumorFoodPrice=0;
    FBoardRunRules::Arrive(State,*S,N,4);
    TestTrue(TEXT("Free rumour works with zero food"),State.LastRumorResult.bInformationGained);
    TestEqual(TEXT("Free rumour adds no time"),State.ElapsedTimeUnits,4);
    N.RumorFoodPrice=3; State=Fresh(*S); State.Resources.Food=0; State.ElapsedTimeUnits=State.BudgetTimeUnits-5;
    FBoardRunRules::Arrive(State,*S,N,4);
    TestTrue(TEXT("Failed rumour can exhaust time"),State.Status==EBoardRunStatus::Expired);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardFoodGainTests,"RomanianPCG.Run.FoodGainsAndIdempotence",Flags)
bool FBoardFoodGainTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>();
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
    FBoardRunRules::Arrive(State,*S,N,2,0);
    TestEqual(TEXT("Rest has no automatic food reward"),State.Resources.Food,0);
    TestTrue(TEXT("Food remains non-fatal"),State.Status==EBoardRunStatus::InProgress);
    State=Fresh(*S); State.Resources.Food=0; State.ElapsedTimeUnits=State.BudgetTimeUnits-4;
    N.Terrain=EBoardTerrain::FarmFields; N.FoodGain=6;
    FBoardRunRules::Arrive(State,*S,N,4,0);
    TestTrue(TEXT("Time exhaustion is failure"),State.Status==EBoardRunStatus::Expired);
    TestEqual(TEXT("Expired arrival cannot grant food"),State.Resources.Food,0);
    return true;
}
#endif
