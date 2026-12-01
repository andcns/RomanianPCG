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
constexpr auto FinalPassTestsFlags=EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter;
FBoardNavigationGraph RecoveryGraph()
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=3; G.Links.SetNum(4);
    for(int32 I=0;I<4;++I) { G.Nodes.Add({I,FVector::ZeroVector,INDEX_NONE,I==3}); G.Nodes.Last().Terrain=EBoardTerrain::Rest; if(I<3) G.Links[I].Add({I+1,{}}); }
    return G;
}
FBoardRunState AtDecision(const UBoardNavigationSettings& S,int32 Seed,int32 Deadline)
{
    FBoardRunState R; FBoardRunRules::Initialize(R,S,Seed,0); R.NodeID=1; R.ArrivedNodeIDs.Add(1);
    R.Resources.Food=12; R.InitialDeadline=R.CurrentDeadline=Deadline; return R;
}
FString Snapshot(const FBoardRunState& S)
{ FString Text; FBoardRunState::StaticStruct()->ExportText(Text,&S,nullptr,nullptr,PPF_None,nullptr); return Text; }
void Chance(UBoardNavigationSettings& S,int32 Percent)
{ for(auto& W:S.RecoveryWeights) if(W.Pressure==EBoardRecoveryPressure::LowSlack || W.Pressure==EBoardRecoveryPressure::NeedsRecovery) W.ChancePercent=Percent; }
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardQualitativeTests,"RomanianPCG.Run.QualitativePreviews",FinalPassTestsFlags)
bool FBoardQualitativeTests::RunTest(const FString&)
{
    TestEqual(TEXT("Fractional days display as whole days and hours"),FBoardRunPresentation::RemainingTime(75),FString(TEXT("6 days 6 hours left")));
    TestEqual(TEXT("Day boundary displays exactly"),FBoardRunPresentation::RemainingTime(12),FString(TEXT("1 day 0 hours left")));
    TestEqual(TEXT("Less than a day displays hours"),FBoardRunPresentation::RemainingTime(11),FString(TEXT("0 days 22 hours left")));
    TestEqual(TEXT("Expired time cannot display negative hours"),FBoardRunPresentation::RemainingTime(-1),FString(TEXT("0 days 0 hours left")));
    for(int32 W=0;W<3;++W) TestTrue(TEXT("All current weather types have HUD labels"),FBoardRunPresentation::WeatherStatus(static_cast<EBoardWeather>(W)).StartsWith(TEXT("Weather: ")));
    FBoardMoveQuote DisplayQuote; DisplayQuote.TimeCost=3; DisplayQuote.FoodCost=2;
    TestEqual(TEXT("Travel price displays six hours for three units"),FBoardRunPresentation::TravelCost(DisplayQuote),FString(TEXT("Travel: 6 hours | 2 Food")));
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    auto R=AtDecision(*S,11,36); R.DailyWeather[0]=EBoardWeather::Clear;
    for(int32 Food:{8,6,4,0})
    {
        R.Resources.Food=Food; const auto Q=FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::FarmFields);
        const auto Text=FBoardRunPresentation::RouteStatus(EBoardTerrain::FarmFields,Q);
        TestTrue(TEXT("Status follows authoritative full-food threshold"),Text.Contains(Food>=6 ? TEXT("Supplies sufficient") : TEXT("Insufficient Food")));
        TestFalse(TEXT("No exact movement time shown"),Text.Contains(FString::FromInt(Q.TimeCost)));
        TestTrue(TEXT("Hungry travel stays possible"),Food>=6 || Text.Contains(TEXT("still possible")));
    }
    R.Resources.Food=0;
    const auto Rest=FBoardRunPresentation::RouteStatus(EBoardTerrain::Rest,FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::Rest));
    TestTrue(TEXT("Rest explicitly needs no Food"),Rest.Contains(TEXT("no Food required")));
    TestFalse(TEXT("Rest does not promise a reward"),Rest.Contains(TEXT("replenish")));
    R.Resources.Food=6; const auto Before=FBoardRunPresentation::RouteStatus(EBoardTerrain::FarmFields,FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::FarmFields));
    R.DailyWeather[0]=EBoardWeather::Rain; R.ElapsedTimeUnits=6;
    TestTrue(TEXT("Conditions before commitment update the preview"),Before!=FBoardRunPresentation::RouteStatus(EBoardTerrain::FarmFields,FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::FarmFields)));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardOfferRollTests,"RomanianPCG.Run.RecoveryDecisionRolls",FinalPassTestsFlags)
bool FBoardOfferRollTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; auto G=RecoveryGraph(); FString Error;
    TestTrue(TEXT("Authored recovery defaults valid"),FBoardRunRules::Validate(*S,Error));
    int32 Low=0,Needs=0;
    for(int32 Seed=0;Seed<512;++Seed)
    {
        for(int32 Deadline:{20,3,1})
        {
            auto A=AtDecision(*S,Seed,Deadline),B=A; const auto Original=Snapshot(A);
            auto Assessment=FBoardRunRules::AssessRemaining(G,*S,A);
            TestEqual(TEXT("Assessment never mutates active state"),Snapshot(A),Original);
            const auto Pressure=FBoardRunRules::AssessRecovery(A,Assessment);
            const bool Offer=FBoardRunRules::TryOfferRecovery(A,G,*S);
            TestEqual(TEXT("Identical input gives identical decision"),Offer,FBoardRunRules::TryOfferRecovery(B,G,*S));
            TestEqual(TEXT("Complete decision state replays"),Snapshot(A),Snapshot(B));
            TestFalse(TEXT("Same node cannot reroll"),FBoardRunRules::TryOfferRecovery(A,G,*S));
            if(Deadline==20) TestFalse(TEXT("Healthy default never offers"),Offer);
            else
            {
                const int32 DecisionSeed=FBoardRunRules::DeriveSeed(Pressure.DecisionSeed,0x4f464652u,1);
                FRandomStream Random(DecisionSeed);
                TestEqual(TEXT("Correct independent 20/60 percent roll"),Offer,Random.RandHelper(100)<(Deadline==3 ? 20 : 60));
                if(Deadline==3) Low+=Offer; else Needs+=Offer;
            }
        }
    }
    TestTrue(TEXT("Low-slack default offers sometimes, never always"),Low>0 && Low<512);
    TestTrue(TEXT("NeedsRecovery increases opportunities without guarantee"),Needs>Low && Needs<512);
    auto A=AtDecision(*S,7,3); A.NodeID=0;
    TestFalse(TEXT("No Start offer"),FBoardRunRules::TryOfferRecovery(A,G,*S));
    A.NodeID=3; TestFalse(TEXT("No Finish offer"),FBoardRunRules::TryOfferRecovery(A,G,*S));
    A=AtDecision(*S,7,3); A.PendingRumorNodeID=1;
    TestFalse(TEXT("Unresolved rumour cannot be interrupted"),FBoardRunRules::TryOfferRecovery(A,G,*S));
    A=AtDecision(*S,7,3); G.Nodes.SetNum(513); G.Links.SetNum(513);
    TestTrue(TEXT("Oversized search is Unknown"),FBoardRunRules::AssessRecovery(A,FBoardRunRules::AssessRemaining(G,*S,A)).Pressure==EBoardRecoveryPressure::Unknown);
    TestFalse(TEXT("Unknown never treated as failure"),FBoardRunRules::TryOfferRecovery(A,G,*S));
    AddInfo(FString::Printf(TEXT("512 seeds: low-slack offers %d, needs-recovery offers %d."),Low,Needs));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardOfferTransactionTests,"RomanianPCG.Run.RecoveryAtomicChoices",FinalPassTestsFlags)
bool FBoardOfferTransactionTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; Chance(*S,100); auto G=RecoveryGraph();
    auto R=AtDecision(*S,11,3); TestTrue(TEXT("Fixture offers"),FBoardRunRules::TryOfferRecovery(R,G,*S));
    const auto Pending=R; const auto Weather=R.DailyWeather;
    TestTrue(TEXT("Affordable offer accepted"),FBoardRunRules::ResolveRecovery(R,*S,true));
    TestEqual(TEXT("Exactly six Food surrendered"),R.Resources.Food,6);
    TestEqual(TEXT("Exactly twelve units granted"),R.CurrentDeadline,15);
    TestEqual(TEXT("Original deadline retained"),R.InitialDeadline,3);
    TestEqual(TEXT("No movement or conversation time charged"),R.ElapsedTimeUnits,0);
    TestTrue(TEXT("Weather unchanged"),R.DailyWeather==Weather);
    const auto Accepted=Snapshot(R);
    TestFalse(TEXT("Duplicate accept rejected"),FBoardRunRules::ResolveRecovery(R,*S,true));
    TestFalse(TEXT("Grant source cannot repeat"),FBoardRunRules::TryGrantAdditionalDays(R,*S,1,R.RecoveryOffer.SourceEventID));
    TestEqual(TEXT("Rejected duplicates are atomic"),Snapshot(R),Accepted);
    R=Pending; R.Resources.Food=5; const auto Poor=Snapshot(R);
    TestFalse(TEXT("Unaffordable accept disabled"),FBoardRunRules::CanAcceptRecovery(R));
    TestFalse(TEXT("Unaffordable accept refused"),FBoardRunRules::ResolveRecovery(R,*S,true));
    TestEqual(TEXT("No partial payment or resolution"),Snapshot(R),Poor);
    TestTrue(TEXT("Decline allowed without supplies"),FBoardRunRules::ResolveRecovery(R,*S,false));
    TestEqual(TEXT("Decline keeps Food"),R.Resources.Food,5);
    TestEqual(TEXT("Decline keeps deadline"),R.CurrentDeadline,3);
    R.NodeID=2; R.ArrivedNodeIDs.Add(2);
    TestFalse(TEXT("Declined offer cannot recur at another node"),FBoardRunRules::TryOfferRecovery(R,G,*S));
    R=Pending;
    TestTrue(TEXT("Simulate a prior grant of same source"),FBoardRunRules::TryGrantAdditionalDays(R,*S,1,R.RecoveryOffer.SourceEventID));
    const auto Duplicate=Snapshot(R);
    TestFalse(TEXT("Prior source refuses entire acceptance"),FBoardRunRules::ResolveRecovery(R,*S,true));
    TestEqual(TEXT("Failed grant cannot deduct Food"),Snapshot(R),Duplicate);
    R=Pending; R.Status=EBoardRunStatus::Expired;
    TestFalse(TEXT("Expired run cannot be rescued"),FBoardRunRules::ResolveRecovery(R,*S,true));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardJourneyTests,"RomanianPCG.Run.CommittedJourneyRecords",FinalPassTestsFlags)
bool FBoardJourneyTests::RunTest(const FString&)
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; S->MinimumJourneyDays=1;
    auto* Instance=NewObject<UGameInstance>(); auto* Run=NewObject<UBoardRunSubsystem>(Instance); auto G=RecoveryGraph();
    if(!TestTrue(TEXT("Fixture certified"),Run->BeginRun(11,G,*S))) return false;
    const int32 ID=G.Links[0][0].Destination; const auto Conditions=Run->GetConditions();
    const auto Q=Run->CommitMove(G.Nodes[ID]);
    TestTrue(TEXT("Committed valid quote"),Q.TimeCost>0);
    const FBoardRunState Presented=*Run->GetCommittedArrival();
    TestEqual(TEXT("Presentation has exact committed clock"),Presented.ElapsedTimeUnits,Run->GetState().ElapsedTimeUnits+Q.TimeCost);
    TestEqual(TEXT("Presentation does not arrive the pawn"),Run->GetState().NodeID,0);
    TestEqual(TEXT("Presentation does not spend time"),Run->GetState().ElapsedTimeUnits,0);
    TestFalse(TEXT("Cannot change resources under a committed presentation"),Run->AdjustResources(100,100));
    TestFalse(TEXT("Cannot extend deadline under a committed presentation"),Run->TryGrantAdditionalDays(1,TEXT("during/presentation")));
    TestFalse(TEXT("Cannot commit a second simultaneous move"),Run->CommitMove(G.Nodes[ID]).TimeCost>0);
    TestFalse(TEXT("No recovery evaluation during committed movement"),Run->EvaluateRecovery());
    S->TerrainCosts[1].Clear.Morning=999;
    Run->Arrive(G.Nodes[ID],999,999);
    const auto& State=Run->GetState();
    TestFalse(TEXT("Presentation snapshot consumed at arrival"),Run->GetCommittedArrival()!=nullptr);
    TestEqual(TEXT("Presented resources match actual arrival"),State.Resources.Food,Presented.Resources.Food);
    TestTrue(TEXT("Presented arrival status matches actual arrival"),State.Status==Presented.Status);
    TestEqual(TEXT("Commitment remains authoritative at arrival"),State.ElapsedTimeUnits,Q.TimeCost);
    TestEqual(TEXT("One actual movement captured"),State.MovementHistory.Num(),1);
    const auto& M=State.MovementHistory[0];
    TestEqual(TEXT("Captured actual time"),M.TimeCharged,Q.TimeCost);
    TestEqual(TEXT("Captured actual Food cost"),M.FoodSpent,Q.FoodCost);
    TestTrue(TEXT("Departure conditions captured, not arrival conditions"),M.Phase==Conditions.Phase && M.Weather==Conditions.Weather);
    auto ReportState=State; ReportState.Status=EBoardRunStatus::Succeeded;
    ReportState.DailyWeather.Init(EBoardWeather::HeavyFog,20);
    const auto Text=FBoardRunPresentation::JourneyReport(ReportState);
    TestTrue(TEXT("Report uses captured road transaction"),Text.Contains(FString::Printf(TEXT("Road 0 -> %d"),ID)) && Text.Contains(FString::Printf(TEXT("time charged %d"),M.TimeCharged)));
    TestTrue(TEXT("Report contains actual result"),Text.Contains(TEXT("Win - Finish reached")));
    for(const TCHAR* Hidden:{TEXT("LowSlack"),TEXT("NeedsRecovery"),TEXT("DecisionSeed"),TEXT("Roll="),TEXT("OptimalRoute"),TEXT("TimeSlack")})
        TestFalse(TEXT("Report leaks no solver/director values"),Text.Contains(Hidden));
    Run->Arrive(G.Nodes[ID],Q.TimeCost,Q.FoodCost);
    TestEqual(TEXT("Duplicate arrival cannot duplicate history"),Run->GetState().MovementHistory.Num(),1);
    return true;
}
#endif
