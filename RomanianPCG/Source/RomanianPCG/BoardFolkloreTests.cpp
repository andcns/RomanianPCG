#include "BoardRunRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunSubsystem.h"
#include "BoardEnvironmentTags.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

namespace
{
constexpr auto FolkloreTestsFlags=EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
FBoardNavigationGraph GraphFixture()
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=8; G.Links.SetNum(9);
    for(int32 I=0;I<9;++I) G.Nodes.Add({I,FVector::ZeroVector,900-I,I==8});
    G.Links[0].Add({1,{}}); G.Links[1].Add({2,{}});
    G.Links[2].Add({3,{}}); G.Links[2].Add({4,{}});
    G.Links[3].Add({5,{}}); G.Links[4].Add({5,{}});
    G.Links[5].Add({6,{}}); G.Links[6].Add({7,{}}); G.Links[7].Add({8,{}});
    return G;
}
UBoardNavigationSettings* SettingsFixture()
{
    auto* S=NewObject<UBoardNavigationSettings>(); S->bArcadePacing=S->bArcadeWeather=false; S->MinimumJourneyDays=1;
    S->EarlyTerrainWeights=S->LateTerrainWeights={0,100,0,0,0,0};
    S->TravelNodeWeight=S->LateTravelNodeWeight=100;
    S->RumorNodeWeight=S->LateRumorNodeWeight=0;
    S->EncounterNodeWeight=S->LateEncounterNodeWeight=0;
    S->TravelFoodGain=0; S->TravelFolkloreChancePercent=100;
    FBoardNodeTypeOverride O; O.BoardSeed=11; O.NodeID=1;
    O.EnvironmentalTags.AddTag(BoardEnvironmentTags::BurialGround);
    O.EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest); S->NodeTypeOverrides={O};
    return S;
}
FBoardRunState FreshFolkloreState(const UBoardNavigationSettings& S)
{
    FBoardRunState R; FBoardRunRules::Initialize(R,S,11,0);
    R.CurrentDeadline=R.InitialDeadline=1000; R.ElapsedTimeUnits=9;
    R.DailyWeather.Init(EBoardWeather::HeavyFog,100); R.NodeID=1;
    R.ArrivedNodeIDs.AddUnique(1); R.Resources.Food=10;
    FBoardFolklorePresence P; P.NodeID=1; P.bStrigoi=P.bIele=P.bMuma=true;
    R.FolkloreAssignments={P}; return R;
}
FBoardNavigationNode LoreNode()
{
    FBoardNavigationNode N; N.NodeID=1; N.Terrain=EBoardTerrain::Forest;
    N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest);
    N.EnvironmentalTags.AddTag(BoardEnvironmentTags::BurialGround); N.bAtCrossroads=true;
    return N;
}
FBoardMovementRecord Departure()
{
    FBoardMovementRecord D; D.Origin=0; D.Destination=1;
    D.Phase=EBoardTimePhase::Evening; D.Weather=EBoardWeather::HeavyFog; return D;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolkloreGeneration,"RomanianPCG.Run.Folklore.Generation",FolkloreTestsFlags)
bool FFolkloreGeneration::RunTest(const FString&)
{
    auto* S=SettingsFixture(); S->TravelFolkloreChancePercent=25;
    int32 Present=0,Absent=0;
    for(int32 Seed=0;Seed<300;++Seed)
    {
        auto A=GraphFixture();
        for(auto& N:A.Nodes) N.Terrain=EBoardTerrain::Forest;
        FBoardRunRules::AssignEnvironmentalMetadata(A); FBoardRunRules::AssignFolklore(A,*S,Seed);
        auto B=A; FBoardRunRules::AssignEnvironmentalMetadata(B); FBoardRunRules::AssignFolklore(B,*S,Seed);
        TestTrue(TEXT("Travel directly before a two-way junction"),A.Nodes[1].bBeforeCrossroads);
        TestFalse(TEXT("No skipping a gameplay stop"),A.Nodes[0].bBeforeCrossroads);
        TestFalse(TEXT("Junction is not its own predecessor"),A.Nodes[2].bBeforeCrossroads);
        for(int32 I=0;I<A.Nodes.Num();++I)
        {
            const auto& P=A.Nodes[I].FolklorePresence; const auto& Q=B.Nodes[I].FolklorePresence;
            TestTrue(TEXT("Stable per-GameplayNodeID presence"),P.bStrigoi==Q.bStrigoi && P.bIele==Q.bIele && P.bMuma==Q.bMuma && P.AssignmentSeed==Q.AssignmentSeed);
            TestFalse(TEXT("Strigoi requires burial metadata"),P.bStrigoi && !A.Nodes[I].EnvironmentalTags.HasTagExact(BoardEnvironmentTags::BurialGround));
            if(I>0 && I<8) { Present+=P.bMuma; Absent+=!P.bMuma; }
        }
        TestFalse(TEXT("Iele never seeded on the predecessor"),A.Nodes[1].FolklorePresence.bIele);
        TestTrue(TEXT("Iele geometry is the junction itself"),A.Nodes[2].bAtCrossroads);
        A.Nodes[2].NodeType=EBoardNodeType::Graveyard;
        FBoardRunRules::AssignEnvironmentalMetadata(A); FBoardRunRules::AssignFolklore(A,*S,Seed);
        TestTrue(TEXT("Eligible Encounter guarantees every eligible presence"),A.Nodes[2].FolklorePresence.bStrigoi && A.Nodes[2].FolklorePresence.bIele && A.Nodes[2].FolklorePresence.bMuma);
        for(auto& N:A.Nodes) N.Terrain=EBoardTerrain::Hills;
        FBoardRunRules::AssignEnvironmentalMetadata(A); FBoardRunRules::AssignFolklore(A,*S,Seed);
        TestFalse(TEXT("Hills Travel never gets generated burial tag"),A.Nodes[3].EnvironmentalTags.HasTagExact(BoardEnvironmentTags::BurialGround));
    }
    TestTrue(TEXT("Travel rate near configured 25 percent"),Present>350 && Present<700 && Absent>0);
    auto G=GraphFixture(); FBoardRunRules::AssignEnvironmentalMetadata(G);
    G.Links[2].Add({6,{}}); FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestTrue(TEXT("Three distinct choices"),G.Nodes[1].bBeforeCrossroads);
    G.Links[2].Add({6,{}}); FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestTrue(TEXT("Duplicate link does not add distinct choice"),G.Nodes[1].bBeforeCrossroads);
    G.Links[2].Add({7,{}}); FBoardRunRules::AssignEnvironmentalMetadata(G);
    TestFalse(TEXT("Four choices ineligible"),G.Nodes[1].bBeforeCrossroads);
    auto* T=SettingsFixture(); auto A=GraphFixture(),B=A; FBoardRunState RA,RB; FString Error;
    TestTrue(TEXT("Generate with folklore"),FBoardRunRules::PrepareBoard(A,*T,11,RA,Error));
    T->TravelFolkloreChancePercent=0; T->TravelBurialGroundChancePercent=0;
    TestTrue(TEXT("Generate without folklore"),FBoardRunRules::PrepareBoard(B,*T,11,RB,Error));
    TestTrue(TEXT("Weather and original certificate independent of lore RNG"),RA.DailyWeather==RB.DailyWeather && RA.CertifiedRoute==RB.CertifiedRoute && RA.InitialDeadline==RB.InitialDeadline);
    for(int32 I=0;I<A.Nodes.Num();++I)
        TestTrue(TEXT("Terrain/type/geometry unchanged by lore tuning"),A.Nodes[I].Terrain==B.Nodes[I].Terrain && A.Nodes[I].NodeType==B.Nodes[I].NodeType && A.Nodes[I].WorldPosition==B.Nodes[I].WorldPosition);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolkloreResolver,"RomanianPCG.Run.Folklore.ResolverMatrix",FolkloreTestsFlags)
bool FFolkloreResolver::RunTest(const FString&)
{
    auto* S=SettingsFixture(); const auto N=LoreNode();
    for(auto Type:{EBoardNodeType::Travel,EBoardNodeType::Graveyard})
    for(int32 Mask=0;Mask<4;++Mask)
    {
        auto R=FreshFolkloreState(*S); auto D=Departure(); auto Node=N; Node.NodeType=Type;
        D.EquippedItemsSnapshot.Slot1=(Mask&1)?EBoardItem::Garlic:EBoardItem::None;
        D.EquippedItemsSnapshot.Slot2=(Mask&2)?EBoardItem::Pelin:EBoardItem::None;
        FBoardRunRules::ResolveFolklore(R,*S,Node,D);
        TestEqual(TEXT("Overlap exact Food result"),R.Resources.Food,Mask==3?11:(Mask&1)?10:9);
        TestEqual(TEXT("Overlap never retreats"),R.NodeID,1);
        TestEqual(TEXT("Only both slots grant one deadline day"),R.EarnedTimeExtension,Mask==3?12:0);
        TestEqual(TEXT("Blessing never rewinds clock"),R.ElapsedTimeUnits,9);
        TestEqual(TEXT("Muma suppressed by higher priority even with protection"),R.PendingFolkloreTime,0);
        const auto Events=R.EventHistory.Num(); FBoardRunRules::ResolveFolklore(R,*S,Node,D);
        TestEqual(TEXT("No duplicate consequence/event/reward"),R.EventHistory.Num(),Events);
    }
    for(int32 Phase=0;Phase<4;++Phase)
    for(auto Weather:{EBoardWeather::Clear,EBoardWeather::Rain,EBoardWeather::HeavyFog})
    for(bool Cross:{false,true})
    {
        auto R=FreshFolkloreState(*S); auto D=Departure();
        R.FolkloreAssignments[0].bStrigoi=R.FolkloreAssignments[0].bIele=false;
        D.Phase=static_cast<EBoardTimePhase>(Phase); D.Weather=Weather;
        if(Cross) D.EquippedItemsSnapshot.Slot1=EBoardItem::IronCross;
        FBoardRunRules::ResolveFolklore(R,*S,N,D);
        const bool Active=Weather==EBoardWeather::HeavyFog && Phase>=2;
        TestEqual(TEXT("Forest fog Afternoon/Evening only; Cross protection"),R.PendingFolkloreTime,Active && !Cross ? 2 : 0);
        TestEqual(TEXT("Presence reported separately from activation"),R.FolkloreHistory[0].bMumaActive,Active);
    }
    for(bool Pelin:{false,true})
    {
        auto R=FreshFolkloreState(*S); auto D=Departure(); R.FolkloreAssignments[0].bStrigoi=false;
        if(Pelin) D.EquippedItemsSnapshot.Slot2=EBoardItem::Pelin;
        FBoardRunRules::ResolveFolklore(R,*S,N,D);
        TestEqual(TEXT("Unprotected Iele retreats only to committed origin"),R.NodeID,Pelin?1:0);
        TestEqual(TEXT("Retreat adds zero time"),R.ElapsedTimeUnits,9);
        TestEqual(TEXT("Retreat spends zero Food"),R.Resources.Food,10);
        TestEqual(TEXT("Iele suppresses Muma"),R.PendingFolkloreTime,0);
    }
    auto R=FreshFolkloreState(*S); auto D=Departure(); D.Phase=EBoardTimePhase::Noon;
    FBoardRunRules::ResolveFolklore(R,*S,N,D);
    TestFalse(TEXT("Noon departure cannot trigger Evening on late arrival"),R.FolkloreHistory[0].bStrigoiActive || R.FolkloreHistory[0].bIeleActive);
    R=FreshFolkloreState(*S); R.Resources.Food=0; FBoardRunRules::ResolveFolklore(R,*S,N,Departure());
    TestEqual(TEXT("Strigoi Food floor zero"),R.Resources.Food,0);
    R=FreshFolkloreState(*S); R.FolkloreAssignments[0].bStrigoi=R.FolkloreAssignments[0].bIele=false; R.PendingFolkloreTime=2;
    FBoardRunRules::ResolveFolklore(R,*S,N,Departure());
    TestEqual(TEXT("Pending Muma never stacks"),R.PendingFolkloreTime,2);
    TestTrue(TEXT("Nonstacking reason explicit"),R.FolkloreHistory[0].Reason.Contains(TEXT("nonstacking")));
    R=FreshFolkloreState(*S); auto NoForest=N; NoForest.EnvironmentalTags.RemoveTag(BoardEnvironmentTags::Forest);
    R.FolkloreAssignments[0].bStrigoi=R.FolkloreAssignments[0].bIele=false;
    FBoardRunRules::ResolveFolklore(R,*S,NoForest,Departure());
    TestEqual(TEXT("Muma requires Forest environmental tag"),R.PendingFolkloreTime,0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolkloreCommit,"RomanianPCG.Run.Folklore.CommittedArrivalAndRetreat",FolkloreTestsFlags)
bool FFolkloreCommit::RunTest(const FString&)
{
    auto* S=SettingsFixture(); auto G=GraphFixture();
    G.Links[1].Add({4,{}}); // First destination is now an actual crossroads.
    auto* GI=NewObject<UGameInstance>(); auto* Run=NewObject<UBoardRunSubsystem>(GI);
    if(!TestTrue(TEXT("Certified test run"),Run->BeginRun(11,G,*S))) return false;
    // Native-only fixture positioning. Production exposes no mutable clock/presence API.
    auto& R=const_cast<FBoardRunState&>(Run->GetState());
    R.ElapsedTimeUnits=9; R.CurrentDeadline=R.InitialDeadline=1000; R.Resources.Food=100;
    R.DailyWeather.Init(EBoardWeather::Clear,100);
    auto& P=R.FolkloreAssignments[1]; P.bStrigoi=false; P.bIele=true; P.bMuma=false;
    R.PendingFolkloreTime=2;
    const auto Q=Run->GetMoveQuote(G.Nodes[1].Terrain);
    TestEqual(TEXT("Pure preview leaves pending effect"),R.PendingFolkloreTime,2);
    TestTrue(TEXT("Commit valid edge"),Run->CommitMove(G.Nodes[1]).TimeCost>0);
    TestEqual(TEXT("Preparation leaves authoritative clock untouched"),R.ElapsedTimeUnits,9);
    TestEqual(TEXT("Preparation leaves pending effect untouched until arrival"),R.PendingFolkloreTime,2);
    TestFalse(TEXT("Equipment blocked while movement pending"),Run->EquipItem(0,EBoardItem::Pelin));
    Run->CancelCommittedMove(); TestEqual(TEXT("Cancel preserves pending effect"),R.PendingFolkloreTime,2);
    TestTrue(TEXT("Retry same commitment"),Run->CommitMove(G.Nodes[1]).TimeCost>0);
    Run->Arrive(G.Nodes[1],999,999);
    TestEqual(TEXT("Iele result synchronizes run to origin"),R.NodeID,0);
    TestEqual(TEXT("Only normal move cost charged, retreat zero"),R.ElapsedTimeUnits,9+Q.TimeCost);
    TestEqual(TEXT("Pending consumed exactly once by valid movement"),R.PendingFolkloreTime,0);
    TestEqual(TEXT("One movement, no synthetic retreat move"),R.MovementHistory.Num(),1);
    TestEqual(TEXT("History retains committed destination"),R.MovementHistory[0].Destination,1);
    TestEqual(TEXT("History retains final graph position"),R.MovementHistory[0].ResolvedNodeID,0);
    TestEqual(TEXT("History separates post-hunger modifier"),R.MovementHistory[0].FolkloreTimeCost,2);
    TestTrue(TEXT("Existing route assessor can traverse paid re-entry after retreat"),Run->AssessRemaining().bEvaluationSucceeded);
    const int32 Events=R.EventHistory.Num(); Run->Arrive(G.Nodes[1],999,999);
    TestEqual(TEXT("Duplicate arrival has no effect"),R.EventHistory.Num(),Events);
    const int32 Food=R.Resources.Food;
    const auto Revisit=Run->CommitMove(G.Nodes[1]); TestTrue(TEXT("Retreated node can be traversed again"),Revisit.TimeCost>0);
    Run->Arrive(G.Nodes[1],999,999);
    TestEqual(TEXT("No Iele feedback loop"),R.NodeID,1);
    TestEqual(TEXT("No repeat folklore outcome"),R.FolkloreHistory.Num(),1);
    TestEqual(TEXT("Revisit charges only ordinary Food"),R.Resources.Food,Food-Revisit.FoodCost);
    TestTrue(TEXT("Original forward link remains usable"),Run->CommitMove(G.Nodes[2]).TimeCost>0);
    Run->CancelCommittedMove();
    auto Restored=G; for(auto& Node:Restored.Nodes) Node.FolklorePresence={};
    Run->RestoreFolklore(Restored);
    TestTrue(TEXT("Map return restores authoritative assignment"),Restored.Nodes[1].FolklorePresence.bIele);
    TestTrue(TEXT("Replay resets pending/outcomes"),Run->BeginRun(11,G,*S) && Run->GetState().PendingFolkloreTime==0 && Run->GetState().FolkloreHistory.IsEmpty());
    // Exact departure/equipment snapshot through real slot API, including midnight crossing.
    auto& New=const_cast<FBoardRunState&>(Run->GetState()); New.ElapsedTimeUnits=11;
    New.CurrentDeadline=New.InitialDeadline=1000; New.Resources.Food=0;
    TestTrue(TEXT("Development fixture owns folklore gear"),Run->DebugUnlockInventory());
    // Two-item fixture is assigned directly; player swaps are restricted per move.
    auto& Equipped=const_cast<FBoardRunState&>(Run->GetState()).EquippedItems;
    Equipped={EBoardItem::Garlic,EBoardItem::Pelin};
    const auto Bless=Run->CommitMove(G.Nodes[1]); Run->Arrive(G.Nodes[1],999,999);
    TestEqual(TEXT("Real two slots produce blessing Food after hungry travel"),Run->GetState().Resources.Food,1);
    TestEqual(TEXT("Midnight departure snapshot remains Evening"),Run->GetState().MovementHistory.Last().Phase,EBoardTimePhase::Evening);
    TestEqual(TEXT("Clock includes travel and no rewind"),Run->GetState().ElapsedTimeUnits,11+Bless.TimeCost);
    TestEqual(TEXT("One deadline day added through existing API"),Run->GetState().EarnedTimeExtension,12);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolkloreDelay,"RomanianPCG.Run.Folklore.PostHungerDelay",FolkloreTestsFlags)
bool FFolkloreDelay::RunTest(const FString&)
{
    auto* S=SettingsFixture();
    for(int32 Food:{0,1,100})
    {
        auto R=FreshFolkloreState(*S); R.NodeID=0; R.ArrivedNodeIDs={0}; R.Resources.Food=Food;
        const auto Baseline=FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::Marshland);
        R.PendingFolkloreTime=2;
        for(int32 I=0;I<3;++I)
        {
            const auto Q=FBoardRunRules::QuoteMove(R,*S,EBoardTerrain::Marshland);
            TestEqual(TEXT("Delay exactly +2 after hunger, never doubled"),Q.TimeCost,Baseline.TimeCost+2);
            TestEqual(TEXT("Food economy unchanged"),Q.FoodCost,Baseline.FoodCost);
            TestEqual(TEXT("Preview cannot consume"),R.PendingFolkloreTime,2);
        }
        FBoardNavigationNode Rest; Rest.NodeID=2; Rest.Terrain=EBoardTerrain::Rest;
        const auto QRest=FBoardRunRules::QuoteMove(R,*S,Rest.Terrain);
        TestEqual(TEXT("Rest fixed one time"),QRest.TimeCost,1);
        TestEqual(TEXT("Rest fixed zero Food"),QRest.FoodCost,0);
        FBoardRunRules::Arrive(R,*S,Rest,QRest.TimeCost,QRest.FoodCost);
        TestEqual(TEXT("Actual Rest retains pending"),R.PendingFolkloreTime,2);
        FBoardNavigationNode N; N.NodeID=3; N.Terrain=EBoardTerrain::Marshland;
        const auto Q=FBoardRunRules::QuoteMove(R,*S,N.Terrain);
        FBoardRunRules::Arrive(R,*S,N,Q.TimeCost,Q.FoodCost);
        TestEqual(TEXT("Actual movement consumes once"),R.PendingFolkloreTime,0);
        TestEqual(TEXT("Following quote has no delay"),FBoardRunRules::QuoteMove(R,*S,N.Terrain).FolkloreTimeCost,0);
    }
    return true;
}
#endif
