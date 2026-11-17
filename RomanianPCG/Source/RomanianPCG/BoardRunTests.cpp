#include "BoardRunRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include "UObject/Script.h"
#include "Misc/AutomationTest.h"

namespace
{
constexpr auto BoardRunTestsFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
UBoardNavigationSettings* TestSettings()
{
    auto* S = NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false;
    S->TurnsPerDay = 4;
    return S;
}
FBoardNavigationGraph TestGraph()
{
    FBoardNavigationGraph G;
    G.Start = 0; G.Finish = 2;
    for (int32 ID = 0; ID < 5; ++ID) G.Nodes.Add({ID,FVector::ZeroVector,INDEX_NONE,ID == 2});
    G.Links.SetNum(5);
    // Deliberately non-monotonic IDs: route distance must drive assignment.
    G.Links[0].Add({4,{}}); G.Links[4].Add({1,{}}); G.Links[1].Add({3,{}}); G.Links[3].Add({2,{}});
    return G;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardCostTests,"RomanianPCG.Run.CostMatrix",BoardRunTestsFlags)
bool FBoardCostTests::RunTest(const FString&)
{
    auto* S = TestSettings(); FString Error;
    TestTrue(TEXT("Valid authored tuning"),FBoardRunRules::Validate(*S,Error));
    for (int32 W = 0; W < 3; ++W)
    for (int32 P = 0; P < 4; ++P)
    for (int32 Food : {0,1,1000})
    {
        FBoardRunState State; FBoardRunRules::Initialize(State,*S,7,0);
        State.ElapsedTimeUnits=P*FBoardRunRules::TimeUnitsPerPhase; State.DailyWeather[0]=static_cast<EBoardWeather>(W); State.Resources.Food=Food;
        int32 Previous=0;
        for (int32 T=0;T<6;++T)
        {
            const int32 Cost=FBoardRunRules::QuoteMove(State,*S,static_cast<EBoardTerrain>(T)).TimeCost;
            TestTrue(TEXT("Strict terrain ordering, fed and hungry"),Cost>Previous);
            if (T==0) TestEqual(TEXT("Rest absolute one in all conditions"),Cost,1);
            Previous=Cost;
        }
    }
    S->TerrainCosts[1].Rain.Afternoon=1;
    TestFalse(TEXT("Invalid tuning rejected before play"),FBoardRunRules::Validate(*S,Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardClockTests,"RomanianPCG.Run.ClockAndFinish",BoardRunTestsFlags)
bool FBoardClockTests::RunTest(const FString&)
{
    auto* S=TestSettings(); FBoardRunState State;
    FBoardRunRules::Initialize(State,*S,7,0);
    State.ElapsedTimeUnits=11; State.DailyWeather[0]=EBoardWeather::Clear; State.DailyWeather[1]=EBoardWeather::Rain;
    FBoardNavigationNode N; N.NodeID=4; N.Terrain=EBoardTerrain::Hills;
    const int32 Cost=FBoardRunRules::QuoteMove(State,*S,N.Terrain).TimeCost;
    TestEqual(TEXT("Departure quote"),Cost,3);
    FBoardRunRules::Arrive(State,*S,N,Cost);
    auto Turn=FBoardRunRules::GetTurn(State);
    TestEqual(TEXT("One move is separate from the clock"),State.MovesCompleted,1);
    TestEqual(TEXT("Across midnight with a fractional phase"),State.ElapsedTimeUnits,14);
    TestEqual(TEXT("Day two"),Turn.TravelDay,2);
    TestTrue(TEXT("Current phase morning"),Turn.Phase==EBoardTimePhase::Morning);
    TestEqual(TEXT("Fractional phase preserved"),Turn.TimeUnitsUntilNextPhase,1);
    TestTrue(TEXT("New day's weather"),Turn.Weather==EBoardWeather::Rain);
    TestEqual(TEXT("Next quote uses new conditions"),FBoardRunRules::QuoteMove(State,*S,N.Terrain).TimeCost,4);
    FBoardRunRules::Initialize(State,*S,7,0); State.ElapsedTimeUnits=11; State.Resources.Food=0;
    FBoardRunRules::Arrive(State,*S,N,24);
    TestEqual(TEXT("Multi-day cost retains partial phase"),State.ElapsedTimeUnits,35);
    TestEqual(TEXT("Twenty-four units are two days"),FBoardRunRules::GetTurn(State).TravelDay,3);
    for(bool Finish:{false,true}) for(int32 Quoted:{1,2})
    {
        FBoardRunRules::Initialize(State,*S,7,0); State.ElapsedTimeUnits=State.CurrentDeadline-1;
        N.bIsFinish=Finish; FBoardRunRules::Arrive(State,*S,N,Quoted);
        TestTrue(TEXT("Only affordable final-unit Finish wins"),State.Status==
            (Finish && Quoted==1 ? EBoardRunStatus::Succeeded : EBoardRunStatus::Expired));
        TestEqual(TEXT("No negative budget"),FBoardRunRules::GetTurn(State).TimeUnitsRemaining,0);
        const int32 Moves=State.MovesCompleted; FBoardRunRules::Arrive(State,*S,N,Quoted);
        TestEqual(TEXT("Terminal arrival cannot apply twice"),State.MovesCompleted,Moves);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardWeatherTests,"RomanianPCG.Run.SeedsAndWeather",BoardRunTestsFlags)
bool FBoardWeatherTests::RunTest(const FString&)
{
    auto* S=TestSettings();
    for (int32 Seed : {0,7,1111,74567,MAX_int32,-1})
    {
        FBoardRunState A,B;
        FBoardRunRules::Initialize(A,*S,Seed,0); FBoardRunRules::Initialize(B,*S,Seed,0);
        TestTrue(TEXT("Same seed reproduces complete schedule"),A.DailyWeather==B.DailyWeather);
        TestTrue(TEXT("Weather includes exact-budget boundary day"),A.DailyWeather.Num()>S->HardMaximumDays);
        for (int32 Day=0;Day<S->HardMaximumDays;Day+=5)
        {
            const int32 Band=FMath::Min(2,Day/5);
            bool Matches=false;
            for (const auto& C:S->WeatherClusters)
            {
                if (C.DifficultyBand!=Band) continue;
                bool Same=true;
                for (int32 I=0;I<5;++I) Same &= A.DailyWeather[Day+I]==C.Days[I];
                Matches |= Same;
            }
            TestTrue(TEXT("Every block is one authored pattern of its difficulty band"),Matches);
        }
        int32 EarlyFog=0,LateFog=0;
        for (int32 I=0;I<5;++I) EarlyFog+=A.DailyWeather[I]==EBoardWeather::HeavyFog;
        for (int32 I=10;I<15;++I) LateFog+=A.DailyWeather[I]==EBoardWeather::HeavyFog;
        TestTrue(TEXT("Fog pressure evolves while retaining clear recovery days"),LateFog>EarlyFog);
        const int32 Encounter=FBoardRunRules::EncounterSeed(Seed,17);
        FRandomStream Unrelated(Seed); for(int32 I=0;I<100;++I) Unrelated.GetUnsignedInt();
        TestEqual(TEXT("Route and cosmetic draws cannot reroll encounters"),FBoardRunRules::EncounterSeed(Seed,17),Encounter);
        TestNotEqual(TEXT("Other node has a separate encounter seed"),FBoardRunRules::EncounterSeed(Seed,18),Encounter);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardAssignmentTests,"RomanianPCG.Run.ProgressWeights",BoardRunTestsFlags)
bool FBoardAssignmentTests::RunTest(const FString&)
{
    auto* S=TestSettings();
    S->TravelNodeWeight=100; S->LateTravelNodeWeight=0;
    S->RumorNodeWeight=S->LateRumorNodeWeight=0;
    S->EncounterNodeWeight=0; S->LateEncounterNodeWeight=100;
    S->NodeTypeOverrides.Empty(); S->bEnableGraveyardEncounter=true;
    int32 Early=0,Late=0;
    for (int32 Seed=0;Seed<2000;++Seed)
    {
        auto A=TestGraph(),B=TestGraph();
        TestTrue(TEXT("Reachable graph assigned"),FBoardRunRules::AssignNodes(A,*S,Seed));
        FBoardRunRules::AssignNodes(B,*S,Seed);
        TestEqual(TEXT("Progress ignores ID order"),A.Nodes[4].RouteProgress,.25f);
        TestEqual(TEXT("Later progress"),A.Nodes[3].RouteProgress,.75f);
        Early+=A.Nodes[4].NodeType==EBoardNodeType::Graveyard;
        Late+=A.Nodes[3].NodeType==EBoardNodeType::Graveyard;
        for(int32 I=0;I<A.Nodes.Num();++I)
        {
            TestTrue(TEXT("Type replay"),A.Nodes[I].NodeType==B.Nodes[I].NodeType);
            TestTrue(TEXT("Terrain replay"),A.Nodes[I].Terrain==B.Nodes[I].Terrain);
        }
        TestTrue(TEXT("Endpoints are travel"),A.Nodes[0].NodeType==EBoardNodeType::Travel && A.Nodes[2].NodeType==EBoardNodeType::Travel);
    }
    TestTrue(TEXT("Progress weighting changes encounter frequency"),Late>Early*2);
    S->bEnableGraveyardEncounter=false;
    auto G=TestGraph(); FBoardRunRules::AssignNodes(G,*S,7);
    for(const auto& N:G.Nodes) TestTrue(TEXT("Disabled encounters excluded"),N.NodeType!=EBoardNodeType::Graveyard);
    S->TravelNodeWeight=S->LateTravelNodeWeight=0;
    G=TestGraph(); FBoardRunRules::AssignNodes(G,*S,7);
    for(const auto& N:G.Nodes) TestTrue(TEXT("All-zero type weights fall back to Travel"),N.NodeType==EBoardNodeType::Travel);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardResourceTests,"RomanianPCG.Run.ResourcesAndReplay",BoardRunTestsFlags)
bool FBoardResourceTests::RunTest(const FString&)
{
    auto* S=TestSettings();
    S->MinimumJourneyDays=1; // This deliberately tiny four-hop fixture is not a production board.
    S->BudgetLeewayMoves=3; // Keep the all-Fields fixture above the one-day minimum.
    S->EarlyTerrainWeights=S->LateTerrainWeights={0,100,0,0,0,0};
    S->TravelNodeWeight=S->LateTravelNodeWeight=100;
    S->RumorNodeWeight=S->LateRumorNodeWeight=S->EncounterNodeWeight=S->LateEncounterNodeWeight=0;
    S->TravelFoodGainChance=100; S->TravelFoodGain=6;
    S->TravelFolkloreChancePercent=0;
    auto* Instance=NewObject<UGameInstance>();
    auto* Run=NewObject<UBoardRunSubsystem>(Instance);
    auto Graph=TestGraph();
    if(!TestTrue(TEXT("Run initializes from a certified board"),Run->BeginRun(7,Graph,*S))) return false;
    const int32 OriginalBudget=Run->GetState().CurrentDeadline;
    TestTrue(TEXT("Resources can be spent explicitly"),Run->AdjustResources(-100,-100));
    TestEqual(TEXT("Food clamps to zero"),Run->GetState().Resources.Food,0);
    TestEqual(TEXT("Bani clamps to zero"),Run->GetState().Resources.Bani,0);
    auto N=Graph.Nodes[4]; // First actual adjacent gameplay node.
    const auto Move=Run->CommitMove(N);
    Run->Arrive(N,Move.TimeCost,Move.FoodCost);
    TestEqual(TEXT("Morning Farm reward is blocked without equipped Martisor"),Run->GetState().Resources.Food,0);
    TestEqual(TEXT("Hungry fields use four time units"),Run->GetState().ElapsedTimeUnits,4);
    const auto Weather=Run->GetState().DailyWeather;
    S->HardMaximumDays=15;
    TestEqual(TEXT("Active deadline frozen after spending resources"),Run->GetState().CurrentDeadline,OriginalBudget);
    TestEqual(TEXT("Active rules frozen"),Run->GetRules().HardMaximumDays,12);
    TestTrue(TEXT("Schedule not rerolled"),Run->GetState().DailyWeather==Weather);
    S->HardMaximumDays=12;
    FBoardRunState A,B; FBoardRunRules::Initialize(A,*S,7,0); FBoardRunRules::Initialize(B,*S,7,0);
    for(int32 I=1;I<=16;++I)
    {
        N.NodeID=I; N.bIsFinish=I==16;
        N.Terrain=I%4==0 ? EBoardTerrain::Rest : EBoardTerrain::FarmFields;
        FBoardRunRules::Arrive(A,*S,N,FBoardRunRules::QuoteMove(A,*S,N.Terrain).TimeCost);
        FBoardRunRules::Arrive(B,*S,N,FBoardRunRules::QuoteMove(B,*S,N.Terrain).TimeCost);
        TestEqual(TEXT("Every choice replays elapsed time"),A.ElapsedTimeUnits,B.ElapsedTimeUnits);
        TestEqual(TEXT("Every choice replays Food"),A.Resources.Food,B.Resources.Food);
    }
    TestTrue(TEXT("Full deterministic route can finish"),A.Status==EBoardRunStatus::Succeeded);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardBudgetTests,"RomanianPCG.Run.GeneratedRouteBudget",BoardRunTestsFlags)
bool FBoardBudgetTests::RunTest(const FString&)
{
    FEditorScriptExecutionGuard ScriptGuard;
    auto* S=TestSettings();
    UClass* BoardClass=LoadClass<AActor>(nullptr,TEXT("/Game/RomanianPCG/Board/BPs/BP_BoardGenerator.BP_BoardGenerator_C"));
    if(!TestNotNull(TEXT("Accepted board loads"),BoardClass)) return false;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    AActor* Board=World->SpawnActor<AActor>(BoardClass);
    auto* SeedProperty=FindFProperty<FIntProperty>(BoardClass,TEXT("GenerationSeed"));
    auto* Regenerate=Board->FindFunction(TEXT("RegenerateBoard"));
    int32 Bands[3]={},MinBudget=MAX_int32,MaxBudget=0,Adjusted=0,Fallbacks=0,LosingRoutes=0,TotalRoutes=0;
    TArray<int32> Seeds;
    for(int32 I=0;I<512;++I) Seeds.Add(I);
    Seeds.Append({-1,MIN_int32,MAX_int32,1111,12345,74567});
    for(int32 Seed:Seeds)
    {
        // Each generation is an independent editor script call, even in this single-frame sweep.
        FEditorScriptExecutionGuard IterationGuard;
        SeedProperty->SetPropertyValue_InContainer(Board,Seed); Board->ProcessEvent(Regenerate,nullptr);
        FBoardRoadSnapshot Road;
        if(!TestTrue(TEXT("Road snapshot ready"),Road.Read(*Board))) continue;
        TestEqual(TEXT("Snapshot belongs to requested seed"),Road.Seed,Seed);
        FBoardNavigationGraph G;
        if(!TestTrue(TEXT("Accepted graph builds"),G.Build(Road,*S))) continue;
        auto Replay=G;
        FBoardRunState Initial,Repeated; FString Error;
        if(!TestTrue(*FString::Printf(TEXT("Seed %d certified: %s"),Seed,*Error),FBoardRunRules::PrepareBoard(G,*S,Seed,Initial,Error)))
            { AddInfo(FString::Printf(TEXT("Seed %d: %s"),Seed,*Error)); continue; }
        TestTrue(TEXT("Generation replay certified"),FBoardRunRules::PrepareBoard(Replay,*S,Seed,Repeated,Error));
        TestEqual(TEXT("Stable deadline"),Initial.CurrentDeadline,Repeated.CurrentDeadline);
        TestTrue(TEXT("Stable difficulty"),Initial.Difficulty==Repeated.Difficulty);
        TestTrue(TEXT("Stable solution"),Initial.CertifiedRoute==Repeated.CertifiedRoute);
        TestTrue(TEXT("Stable certified choices"),Initial.CertifiedRumorPayNodeIDs==Repeated.CertifiedRumorPayNodeIDs);
        TestTrue(TEXT("Stable weather"),Initial.DailyWeather==Repeated.DailyWeather);
        TestTrue(TEXT("Budget inside 3..12 days"),Initial.CurrentDeadline>=36 && Initial.CurrentDeadline<=144);
        const int32 Expected=Initial.OptimalRouteCost+2*FMath::DivideAndRoundUp(Initial.OptimalRouteCost,Initial.CertifiedRoute.Num());
        TestEqual(TEXT("Deadline is exactly optimal cost plus two typical moves"),Initial.CurrentDeadline,Expected);
        const int32 Band=static_cast<int32>(Initial.Difficulty);
        const int32 Minimums[]={36,61,97},Maximums[]={60,96,144};
        TestTrue(TEXT("Classification matches duration band"),Initial.CurrentDeadline>=Minimums[Band] && Initial.CurrentDeadline<=Maximums[Band]);
        ++Bands[Band]; Adjusted+=Initial.TerrainAssignmentAttempt>0;
        if(Bands[Band]==1)
            AddInfo(FString::Printf(TEXT("Difficulty example: band %d, seed %d, budget %d units, optimal %d, moves %d."),
                Band,Seed,Initial.CurrentDeadline,Initial.OptimalRouteCost,Initial.CertifiedRoute.Num()));
        if(Adjusted==1 && Initial.TerrainAssignmentAttempt>0)
            AddInfo(FString::Printf(TEXT("Adjusted example: seed %d, attempt %d, budget %d units."),Seed,Initial.TerrainAssignmentAttempt,Initial.CurrentDeadline));
        Fallbacks+=Initial.TerrainAssignmentAttempt>=FBoardRunRules::BudgetAssignmentAttempts;
        MinBudget=FMath::Min(MinBudget,Initial.CurrentDeadline); MaxBudget=FMath::Max(MaxBudget,Initial.CurrentDeadline);
        FBoardRunRules::AssignNodes(Replay,*S,Seed,Initial.TerrainAssignmentAttempt);
        for(int32 I=0;I<G.Nodes.Num();++I)
        {
            TestTrue(TEXT("Return reconstructs recorded terrain"),G.Nodes[I].Terrain==Replay.Nodes[I].Terrain);
            TestTrue(TEXT("Return reconstructs recorded type"),G.Nodes[I].NodeType==Replay.Nodes[I].NodeType);
            TestEqual(TEXT("Return reconstructs food gains"),G.Nodes[I].FoodGain,Replay.Nodes[I].FoodGain);
            TestEqual(TEXT("Return reconstructs rumour prices"),G.Nodes[I].RumorFoodPrice,Replay.Nodes[I].RumorFoodPrice);
            TestEqual(TEXT("Topology unchanged"),G.Links[I].Num(),Replay.Links[I].Num());
            for(const auto& Link:G.Links[I])
                TestTrue(TEXT("Monotonic route progress"),G.Nodes[Link.Destination].RouteProgress>G.Nodes[I].RouteProgress);
        }
        auto Play=Initial;
        int32 Previous=G.Start;
        for(int32 ID:Initial.CertifiedRoute)
        {
            TestTrue(TEXT("Certificate follows actual connections"),G.Links[Previous].ContainsByPredicate([ID](const auto& L){return L.Destination==ID;}));
            const auto& N=G.Nodes[ID];
            FBoardRunRules::ProjectMove(Play,*S,N,true);
            if(Play.PendingRumorNodeID!=INDEX_NONE)
                TestTrue(TEXT("Certificate includes legal explicit rumour choice"),FBoardRunRules::ResolveRumor(Play,Initial.CertifiedRumorPayNodeIDs.Contains(ID)));
            Previous=Play.NodeID;
        }
        TestTrue(TEXT("Certified route really finishes"),Play.Status==EBoardRunStatus::Succeeded);
        TestEqual(TEXT("Certified cost reproduced"),Play.ElapsedTimeUnits,Initial.OptimalRouteCost);
        TestEqual(TEXT("Leeway survives winning route"),FBoardRunRules::GetTurn(Play).TimeUnitsRemaining,Initial.LeewayTimeUnits);
        TFunction<void(int32,FBoardRunState)> Walk;
        Walk=[&](int32 ID,FBoardRunState Current)
        {
            if(ID==G.Finish) { ++TotalRoutes; LosingRoutes+=Current.Status!=EBoardRunStatus::Succeeded; return; }
            if(Current.Status==EBoardRunStatus::Expired) { ++TotalRoutes; ++LosingRoutes; return; }
            if(Current.Status!=EBoardRunStatus::InProgress || Current.MovesCompleted>2*G.Nodes.Num()) return;
            for(const auto& Link:G.Links[ID])
            {
                auto Next=Current; const auto& N=G.Nodes[Link.Destination];
                FBoardRunRules::ProjectMove(Next,*S,N,true);
                if(Next.PendingRumorNodeID!=INDEX_NONE) FBoardRunRules::ResolveRumor(Next,FBoardRunRules::CanPayRumor(Next));
                Walk(Next.NodeID,Next);
            }
        };
        Walk(G.Start,Initial);
    }
    TestEqual(TEXT("Every tested seed produced a valid board"),Bands[0]+Bands[1]+Bands[2],Seeds.Num());
    for(int32 Band=0;Band<3;++Band) TestTrue(TEXT("All three difficulty classes occur"),Bands[Band]>0);
    TestTrue(TEXT("Deadline does not fund every bad route"),LosingRoutes>0);
    AddInfo(FString::Printf(TEXT("Certified %d seeds. Easy %d, Medium %d, Hard %d. Budgets %.2f..%.2f days. Adjusted terrain %d, fallback %d. Losing alternatives %d/%d."),
        Seeds.Num(),Bands[0],Bands[1],Bands[2],MinBudget/12.f,MaxBudget/12.f,Adjusted,Fallbacks,LosingRoutes,TotalRoutes));
    World->DestroyWorld(false); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardSolverTests,"RomanianPCG.Run.SolverAndBoundedRepair",BoardRunTestsFlags)
bool FBoardSolverTests::RunTest(const FString&)
{
    auto* S=TestSettings();
    FBoardNavigationGraph G; G.Start=0; G.Finish=5; G.Links.SetNum(6);
    for(int32 I=0;I<6;++I) G.Nodes.Add({I,FVector::ZeroVector,INDEX_NONE,I==5});
    G.Links[0]={{1,{}},{2,{}}}; G.Links[1]={{3,{}}}; G.Links[2]={{4,{}}}; G.Links[3]={{5,{}}}; G.Links[4]={{5,{}}};
    G.Nodes[1].Terrain=EBoardTerrain::FarmFields; G.Nodes[3].Terrain=EBoardTerrain::Forest;
    G.Nodes[2].Terrain=EBoardTerrain::Hills; G.Nodes[4].Terrain=G.Nodes[5].Terrain=EBoardTerrain::Rest;
    FBoardRunState Initial; FBoardRunRules::Initialize(Initial,*S,7,0); Initial.DailyWeather[0]=EBoardWeather::Clear;
    TArray<int32> Route; int32 Cost; FString Error;
    TestTrue(TEXT("Exact solver succeeds"),FBoardRunRules::FindCheapestRoute(G,*S,Initial,Route,Cost,Error));
    TestTrue(TEXT("Global route beats cheapest next click"),Route==TArray<int32>({2,4,5}));
    TestEqual(TEXT("Global route costs five units"),Cost,5);
    auto Linear=[](int32 Moves)
    {
        FBoardNavigationGraph L; L.Start=0; L.Finish=Moves; L.Links.SetNum(Moves+1);
        for(int32 I=0;I<=Moves;++I)
        { L.Nodes.Add({I,FVector::ZeroVector,INDEX_NONE,I==Moves}); if(I<Moves) L.Links[I].Add({I+1,{}}); }
        return L;
    };
    S->TravelNodeWeight=S->LateTravelNodeWeight=100; S->RumorNodeWeight=S->LateRumorNodeWeight=0;
    S->EncounterNodeWeight=S->LateEncounterNodeWeight=0;
    S->EarlyTerrainWeights=S->LateTerrainWeights={0,0,0,0,0,1};
    auto Difficult=Linear(24);
    TestTrue(TEXT("Unaffordable all-forest assignment repaired without changing geometry"),FBoardRunRules::PrepareBoard(Difficult,*S,7,Initial,Error));
    TestEqual(TEXT("Fallback is bounded and recorded"),Initial.TerrainAssignmentAttempt,FBoardRunRules::BudgetAssignmentAttempts);
    TestEqual(TEXT("All twenty-four moves retained"),Initial.CertifiedRoute.Num(),24);
    S->EarlyTerrainWeights=S->LateTerrainWeights={1,0,0,0,0,0};
    auto Trivial=Linear(9);
    TestTrue(TEXT("Short trivial route is re-authored instead of receiving excessive minimum-day padding"),FBoardRunRules::PrepareBoard(Trivial,*S,7,Initial,Error));
    TestEqual(TEXT("Moderate fallback is recorded"),Initial.TerrainAssignmentAttempt,FBoardRunRules::BudgetAssignmentAttempts+1);
    TestEqual(TEXT("No hidden minimum-day slack"),Initial.CurrentDeadline,Initial.OptimalRouteCost+2*FMath::DivideAndRoundUp(Initial.OptimalRouteCost,Initial.CertifiedRoute.Num()));
    auto Impossible=Linear(200);
    TestFalse(TEXT("Impossible settings never expose an uncertified board"),FBoardRunRules::PrepareBoard(Impossible,*S,7,Initial,Error));
    TestTrue(TEXT("Rejected board has actionable error"),!Error.IsEmpty());
    return true;
}
#endif
