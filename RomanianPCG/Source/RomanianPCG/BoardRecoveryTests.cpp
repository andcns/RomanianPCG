#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

namespace
{
constexpr auto BoardRecoveryTestsFlags=EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter;
FBoardNavigationGraph Routes()
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=5; G.Links.SetNum(6);
    for(int32 ID=0;ID<6;++ID) G.Nodes.Add({ID,FVector::ZeroVector,INDEX_NONE,ID==5});
    G.Links[0]={{1,{}},{2,{}}}; G.Links[1]={{3,{}}}; G.Links[2]={{4,{}}};
    G.Links[3]={{5,{}}}; G.Links[4]={{5,{}}};
    G.Nodes[1].Terrain=EBoardTerrain::Rest; G.Nodes[1].FoodGain=9;
    G.Nodes[3].Terrain=EBoardTerrain::Hills;
    G.Nodes[2].Terrain=EBoardTerrain::FarmFields;
    G.Nodes[4].Terrain=G.Nodes[5].Terrain=EBoardTerrain::Rest;
    return G;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardDeadlineTests,"RomanianPCG.Run.ExtendableDeadline",BoardRecoveryTestsFlags)
bool FBoardDeadlineTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    FBoardRunState State; FBoardRunRules::Initialize(State,*S,11,0);
    const auto Initial=State; const auto Weather=State.DailyWeather;
    TestFalse(TEXT("Zero rejected"),FBoardRunRules::TryGrantAdditionalDays(State,*S,0,TEXT("invalid")));
    TestFalse(TEXT("Negative rejected"),FBoardRunRules::TryGrantAdditionalDays(State,*S,-1,TEXT("invalid")));
    TestFalse(TEXT("Empty ID rejected"),FBoardRunRules::TryGrantAdditionalDays(State,*S,1,TEXT(" ")));
    TestFalse(TEXT("Overflow rejected"),FBoardRunRules::TryGrantAdditionalDays(State,*S,MAX_int32,TEXT("overflow")));
    TestTrue(TEXT("Unique day granted"),FBoardRunRules::TryGrantAdditionalDays(State,*S,1,TEXT("encounter/17/reward")));
    TestEqual(TEXT("Initial deadline immutable"),State.InitialDeadline,Initial.InitialDeadline);
    TestTrue(TEXT("Difficulty immutable"),State.Difficulty==Initial.Difficulty);
    TestEqual(TEXT("One day is twelve"),State.EarnedTimeExtension,12);
    TestEqual(TEXT("Deadline includes extension"),State.CurrentDeadline,Initial.InitialDeadline+12);
    TestFalse(TEXT("Same source cannot award again"),FBoardRunRules::TryGrantAdditionalDays(State,*S,2,TEXT("encounter/17/reward")));
    TestEqual(TEXT("One recorded transaction"),State.EventHistory.Num(),1);
    const auto Granted=State;
    auto LongForecast=State;
    TestTrue(TEXT("Later unique source can extend beyond original forecast"),FBoardRunRules::TryGrantAdditionalDays(LongForecast,*S,10,TEXT("later/day")));
    TestTrue(TEXT("Extended forecast covers current deadline boundary"),LongForecast.DailyWeather.Num()>LongForecast.CurrentDeadline/12);
    auto LongReplay=State;
    FBoardRunRules::TryGrantAdditionalDays(LongReplay,*S,10,TEXT("later/day"));
    TestTrue(TEXT("Appended forecast is seeded"),LongForecast.DailyWeather==LongReplay.DailyWeather);
    for(int32 I=0;I<Weather.Num();++I) TestTrue(TEXT("Existing forecast remains true"),State.DailyWeather[I]==Weather[I]);
    State.ElapsedTimeUnits=Initial.InitialDeadline;
    FBoardNavigationNode Finish; Finish.NodeID=1; Finish.bIsFinish=true; Finish.Terrain=EBoardTerrain::Rest;
    FBoardRunRules::Arrive(State,*S,Finish,1,0);
    TestTrue(TEXT("Finish beyond initial deadline uses earned time"),State.Status==EBoardRunStatus::Succeeded);
    auto Replay=Initial;
    FBoardRunRules::TryGrantAdditionalDays(Replay,*S,1,TEXT("encounter/17/reward"));
    TestEqual(TEXT("Transaction inputs reproduce decision seed"),
        FBoardRunRules::AssessRecovery(Replay,{}).DecisionSeed,FBoardRunRules::AssessRecovery(Granted,{}).DecisionSeed);
    TestTrue(TEXT("Extended weather remains seeded"),Replay.DailyWeather==State.DailyWeather);
    Replay.ElapsedTimeUnits=Replay.CurrentDeadline-1; Finish.bIsFinish=false;
    FBoardRunRules::Arrive(Replay,*S,Finish,1,0);
    TestTrue(TEXT("Extended deadline still expires"),Replay.Status==EBoardRunStatus::Expired);
    TestFalse(TEXT("Terminal runs cannot be revived"),FBoardRunRules::TryGrantAdditionalDays(Replay,*S,1,TEXT("late")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardViabilityTests,"RomanianPCG.Run.RemainingRouteViability",BoardRecoveryTestsFlags)
bool FBoardViabilityTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; auto G=Routes();
    FBoardRunState State; FBoardRunRules::Initialize(State,*S,11,0);
    for(auto& W:State.DailyWeather) W=EBoardWeather::Clear;
    State.Resources.Food=0; State.CurrentDeadline=State.InitialDeadline=36;
    auto A=FBoardRunRules::AssessRemaining(G,*S,State);
    TestTrue(TEXT("Healthy run evaluated"),A.bEvaluationSucceeded && A.CanFinishWithoutRecovery);
    TestEqual(TEXT("Reward route saves later hunger costs"),A.CheapestRemainingTime,5);
    TestEqual(TEXT("Slack measured in time units"),A.TimeSlack,31);
    TestTrue(TEXT("Healthy pressure"),FBoardRunRules::AssessRecovery(State,A).Pressure==EBoardRecoveryPressure::Healthy);
    State.CurrentDeadline=State.InitialDeadline=6;
    A=FBoardRunRules::AssessRemaining(G,*S,State);
    TestTrue(TEXT("Low slack still viable"),A.CanFinishWithoutRecovery && A.TimeSlack==1);
    TestTrue(TEXT("Low slack pressure"),FBoardRunRules::AssessRecovery(State,A).Pressure==EBoardRecoveryPressure::LowSlack);
    State.CurrentDeadline=State.InitialDeadline=4;
    A=FBoardRunRules::AssessRemaining(G,*S,State);
    TestFalse(TEXT("Unfinishable state"),A.CanFinishWithoutRecovery);
    TestEqual(TEXT("Exact deficit"),A.TimeDeficit,1);
    TestTrue(TEXT("Needs recovery pressure"),FBoardRunRules::AssessRecovery(State,A).Pressure==EBoardRecoveryPressure::NeedsRecovery);
    TestTrue(TEXT("Can earn time before expiry"),FBoardRunRules::TryGrantAdditionalDays(State,*S,1,TEXT("test/recovery")));
    TestTrue(TEXT("Recovery restores viability"),FBoardRunRules::AssessRemaining(G,*S,State).CanFinishWithoutRecovery);
    TArray<int32> Route; int32 Cost; FString Error;
    TestTrue(TEXT("Hungry solver finds reward path"),FBoardRunRules::FindCheapestRoute(G,*S,State,Route,Cost,Error));
    TestTrue(TEXT("Hungry route benefits from farm"),Route==TArray<int32>({1,3,5}));
    State.Resources.Food=9;
    TestTrue(TEXT("Fed solver finds route"),FBoardRunRules::FindCheapestRoute(G,*S,State,Route,Cost,Error));
    TestTrue(TEXT("Food changes optimal route ordering"),Route==TArray<int32>({2,4,5}));
    TestEqual(TEXT("Fed alternative strictly cheaper"),Cost,4);
    // Starting in the middle must not collect the reward behind us a second time.
    State.NodeID=3; State.ArrivedNodeIDs={0,1,3}; State.Resources.Food=0;
    A=FBoardRunRules::AssessRemaining(G,*S,State);
    TestEqual(TEXT("Remaining simulation starts at current node"),A.CheapestRemainingTime,1);
    return true;
}
#endif
