#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "BoardRunRules.h"
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UnrealType.h"
#include "UObject/Script.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace BoardArcadeAudit
{
using J=TSharedPtr<FJsonObject>;
int32 Stage(float P) { return P<1.f/3 ? 0 : P<2.f/3 ? 1 : 2; }
TArray<int32> Legal(const FBoardNavigationGraph& G,const FBoardRunState& R)
{
    TArray<int32> IDs;
    for(const auto& L:G.Links[R.NodeID]) if(!R.ArrivedNodeIDs.Contains(L.Destination)
        || R.FolkloreHistory.ContainsByPredicate([&](const auto& F){return F.NodeID==L.Destination && F.RetreatNodeID==R.NodeID;})) IDs.AddUnique(L.Destination);
    IDs.Sort(); return IDs;
}
void EquipTravel(FBoardRunState& R,const UBoardNavigationSettings& S,EBoardTerrain T)
{
    auto Best=R.EquippedItems; int32 Cost=MAX_int32;
    TArray<EBoardItem> Items=R.OwnedItems; Items.Insert(EBoardItem::None,0);
    for(auto A:Items) for(auto B:Items) if(A==EBoardItem::None || A!=B)
    {
        // Inexperienced policy uses visible travel reductions, never hidden folklore.
        if(A>=EBoardItem::Garlic || B>=EBoardItem::Garlic) continue;
        auto C=R; C.EquippedItems={A,B}; int32 V=FBoardRunRules::QuoteMove(C,S,T).TimeCost;
        if(V<Cost) {Cost=V;Best=C.EquippedItems;}
    }
    R.EquippedItems=Best;
}
FBoardRunState Novice(const FBoardNavigationGraph& G,const UBoardNavigationSettings& S,FBoardRunState R,int32 Policy)
{
    int32 Guard=0; FRandomStream Random(FBoardRunRules::DeriveSeed(R.Seed,0x4e4f5649u,Policy));
    while(R.Status==EBoardRunStatus::InProgress && ++Guard<=2*G.Nodes.Num()+2)
    {
        if(R.PendingRumorNodeID!=INDEX_NONE) FBoardRunRules::ResolveRumor(R,R.Resources.Food>=R.PendingRumorFoodPrice+9);
        if(R.Status!=EBoardRunStatus::InProgress) break;
        if(R.VillagerShopNodeID!=INDEX_NONE)
        {
            for(auto Item:{EBoardItem::Staff,EBoardItem::Boots,EBoardItem::Lantern})
                if(FBoardRunRules::TryPurchaseItem(R,Item)) break;
            R.VillagerShopNodeID=INDEX_NONE;
        }
        if(FBoardRunRules::TryOfferRecovery(R,G,S)) FBoardRunRules::ResolveRecovery(R,S,FBoardRunRules::CanAcceptRecovery(R));
        auto IDs=Legal(G,R); if(IDs.IsEmpty()) break;
        int32 ID=IDs[Random.RandHelper(IDs.Num())];
        if(Policy==0)
        {
            int32 Best=MAX_int32;
            for(int32 N:IDs) {auto C=R;EquipTravel(C,S,G.Nodes[N].Terrain);auto Q=FBoardRunRules::QuoteMove(C,S,G.Nodes[N].Terrain);
                if(Q.TimeCost<Best) {Best=Q.TimeCost;ID=N;}}
        }
        EquipTravel(R,S,G.Nodes[ID].Terrain);
        bool Revisit=R.ArrivedNodeIDs.Contains(ID);int32 FoodBefore=R.Resources.Food;
        auto D=FBoardRunRules::ProjectMove(R,S,G.Nodes[ID],true);
        D.TimeCharged=R.ElapsedTimeUnits-D.ElapsedBefore;D.FoodSpent=FMath::Min(FoodBefore,D.FoodSpent);D.ResolvedNodeID=R.NodeID;
        FBoardRunRules::RecordMovement(R,D);
        if(!Revisit && R.NodeID==ID && G.Nodes[ID].NodeType==EBoardNodeType::Graveyard) FBoardRunRules::RecordEncounterEntry(R);
    }
    return R;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardArcadeAudit,"RomanianPCG.Arcade.Audit",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardArcadeAudit::RunTest(const FString&)
{
    FString Label=TEXT("smoke");FParse::Value(FCommandLine::Get(),TEXT("ArcadeAuditLabel="),Label);
    int32 Count=16;FParse::Value(FCommandLine::Get(),TEXT("ArcadeSeedCount="),Count);Count=FMath::Clamp(Count,1,4096);
    FEditorScriptExecutionGuard ScriptGuard;
    auto* S=DuplicateObject<UBoardNavigationSettings>(GetDefault<UBoardNavigationSettings>(),GetTransientPackage());
    const bool Legacy=FParse::Param(FCommandLine::Get(),TEXT("ArcadeLegacyAudit"));
    if(Legacy) S->bArcadePacing=S->bArcadeWeather=false;
    UClass* C=LoadClass<AActor>(nullptr,TEXT("/Game/RomanianPCG/Board/BPs/BP_BoardGenerator.BP_BoardGenerator_C"));
    if(!TestNotNull(TEXT("Accepted generator loads"),C)) return false;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);AActor* Board=World->SpawnActor<AActor>(C);
    auto* SeedProperty=FindFProperty<FIntProperty>(C,TEXT("GenerationSeed"));auto* Generate=Board->FindFunction(TEXT("RegenerateBoard"));
    TArray<TSharedPtr<FJsonValue>> Rows;int32 Passed=0,ReplayFailures=0,GreedyWins=0,RandomWins=0,ConfigPass=0,ConfigCount=0;
    for(int32 Index=0;Index<Count;++Index)
    {
        FEditorScriptExecutionGuard IterationGuard;
        const int32 Seed=Index==Count-1 && Count>16 ? MIN_int32 : Index;
        SeedProperty->SetPropertyValue_InContainer(Board,Seed);Board->ProcessEvent(Generate,nullptr);
        FBoardRoadSnapshot Road; FBoardNavigationGraph G; FBoardRunState R; FString Error;
        J Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("seed"),Seed);
        bool OK=Road.Read(*Board) && G.Build(Road,*S) && FBoardRunRules::PrepareBoard(G,*S,Seed,R,Error);
        if(!OK && !G.Nodes.IsEmpty())
        {
            TArray<TSharedPtr<FJsonValue>> Attempts;
            for(int32 A=0;A<=FBoardRunRules::BudgetAssignmentAttempts+1;++A)
            {
                auto Assigned=G;FBoardRunState Trial;FBoardRunRules::Initialize(Trial,*S,Seed,G.Start);
                if(!FBoardRunRules::AssignNodes(Assigned,*S,Seed,A))continue;
                for(const auto& N:Assigned.Nodes)Trial.FolkloreAssignments.Add(N.FolklorePresence);
                TArray<int32> Path;int32 Cost;FString Why;bool Found=FBoardRunRules::FindCheapestRoute(Assigned,*S,Trial,Path,Cost,Why);
                J Value=MakeShared<FJsonObject>();Value->SetNumberField(TEXT("attempt"),A);Value->SetBoolField(TEXT("route_exists"),Found);Value->SetStringField(TEXT("error"),Why);
                if(Found){Value->SetNumberField(TEXT("cost"),Cost);Value->SetNumberField(TEXT("budget"),Cost+S->BudgetLeewayMoves*FMath::DivideAndRoundUp(Cost,Path.Num()));}
                Attempts.Add(MakeShared<FJsonValueObject>(Value));
            }
            Row->SetArrayField(TEXT("rejected_attempts"),Attempts);
        }
        Row->SetBoolField(TEXT("certified"),OK);Row->SetStringField(TEXT("failure"),Error);
        if(OK)
        {
            if(Legacy) R.RulesVersion=7; // Exact prior recovery-roll version, with complete live transaction history.
            FBoardRunRules::EnsureForecast(R,*S,30);
            ++Passed;auto Play=R;int32 FoodSpent=0,Retreats=0,Delay=0,Graves=0;int32 Times[3]={},FoodByBand[3]={},Steps[3]={};int32 Weather[3][3]={},Terrain[3]={},Nodes[3]={},Villagers[3]={},Paid[3]={},Lore[3]={};
            for(int32 ID:R.CertifiedRoute)
            {
                if(!Legal(G,Play).Contains(ID)) {++ReplayFailures;break;}
                int32 Band=Stage(G.Nodes[ID].RouteProgress);auto Turn=FBoardRunRules::GetTurn(Play);++Weather[Band][int32(Turn.Weather)];
                auto D=FBoardRunRules::ProjectMove(Play,*S,G.Nodes[ID],true);FoodSpent+=D.FoodSpent;Times[Band]+=D.QuotedTime;FoodByBand[Band]+=D.FoodSpent;++Steps[Band];Delay+=D.FolkloreTimeCost;Retreats+=Play.NodeID!=ID;
                if(Play.NodeID==ID && G.Nodes[ID].NodeType==EBoardNodeType::Graveyard) ++Graves;
                if(Play.PendingRumorNodeID!=INDEX_NONE) FBoardRunRules::ResolveRumor(Play,R.CertifiedRumorPayNodeIDs.Contains(ID));
            }
            bool Replayed=Play.Status==EBoardRunStatus::Succeeded && Play.ElapsedTimeUnits==R.OptimalRouteCost;
            ReplayFailures+=!Replayed;Row->SetBoolField(TEXT("certificate_replayed"),Replayed);
            Row->SetNumberField(TEXT("optimal_time"),R.OptimalRouteCost);Row->SetNumberField(TEXT("deadline"),R.CurrentDeadline);
            Row->SetNumberField(TEXT("food_spent"),FoodSpent);Row->SetNumberField(TEXT("food_remaining"),Play.Resources.Food);
            Row->SetNumberField(TEXT("slack"),Play.CurrentDeadline-Play.ElapsedTimeUnits);Row->SetNumberField(TEXT("terrain_attempt"),R.TerrainAssignmentAttempt);
            Row->SetNumberField(TEXT("retreats"),Retreats);Row->SetNumberField(TEXT("folklore_delay"),Delay);Row->SetNumberField(TEXT("route_graveyards"),Graves);
            auto Greedy=Novice(G,*S,R,0); bool GreedyWin=Greedy.Status==EBoardRunStatus::Succeeded;GreedyWins+=GreedyWin;
            Row->SetBoolField(TEXT("greedy_win"),GreedyWin);Row->SetBoolField(TEXT("greedy_recovery_used"),Greedy.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Accepted);Row->SetNumberField(TEXT("greedy_time"),Greedy.ElapsedTimeUnits);
            Row->SetNumberField(TEXT("greedy_slack"),Greedy.CurrentDeadline-Greedy.ElapsedTimeUnits);
            int32 RandomOK=0;for(int32 Policy=1;Policy<=4;++Policy) RandomOK+=Novice(G,*S,R,Policy).Status==EBoardRunStatus::Succeeded;
            RandomWins+=RandomOK;Row->SetNumberField(TEXT("random_wins_of_4"),RandomOK);
            TArray<TSharedPtr<FJsonValue>> ConfigFailures;int32 LocalConfigs=0,LocalPass=0;TArray<EBoardItem> Items=R.OwnedItems;Items.Insert(EBoardItem::None,0);
            for(int32 A=0;A<Items.Num();++A) for(int32 B=A;B<Items.Num();++B) if(A==0 || A!=B)
            {
                auto Equipped=R;Equipped.EquippedItems={Items[A],Items[B]};TArray<int32> Path;int32 Cost;FString Why;
                bool CanFinish=FBoardRunRules::FindCheapestRoute(G,*S,Equipped,Path,Cost,Why);LocalPass+=CanFinish;++LocalConfigs;
                if(!CanFinish){J V=MakeShared<FJsonObject>();V->SetNumberField(TEXT("slot1"),int32(Items[A]));V->SetNumberField(TEXT("slot2"),int32(Items[B]));V->SetStringField(TEXT("reason"),Why);ConfigFailures.Add(MakeShared<FJsonValueObject>(V));}
            }
            Row->SetArrayField(TEXT("static_equipment_failures"),ConfigFailures);ConfigPass+=LocalPass;ConfigCount+=LocalConfigs;Row->SetNumberField(TEXT("starting_configs"),LocalConfigs);Row->SetNumberField(TEXT("finishable_starting_configs"),LocalPass);
            // Measure actual minimum starting Food in coarse samples; lower Food is not monotonic because phase activation can change.
            int32 MinFood=INDEX_NONE;for(int32 Food=0;Food<=R.Resources.Food;++Food)
            {auto Capped=R;Capped.Resources.Food=Food;TArray<int32> Path;int32 Cost;FString Why;if(FBoardRunRules::FindCheapestRoute(G,*S,Capped,Path,Cost,Why)){MinFood=Food;break;}}
            Row->SetNumberField(TEXT("minimum_starting_food"),MinFood);
            TArray<int32> MaxGraves;MaxGraves.Init(INDEX_NONE,G.Nodes.Num());MaxGraves[G.Start]=0;
            TArray<int32> Sorted;for(int32 N=0;N<G.Nodes.Num();++N)Sorted.Add(N);Sorted.Sort([&](int32 A,int32 B){return G.Nodes[A].RouteProgress<G.Nodes[B].RouteProgress;});
            int32 MaxPath=0;TArray<TSharedPtr<FJsonValue>> Metadata;
            for(int32 ID:Sorted)
            {
                const auto& N=G.Nodes[ID];const int32 Band=Stage(N.RouteProgress);++Nodes[Band];Terrain[Band]+=int32(N.Terrain);
                Villagers[Band]+=N.NodeType==EBoardNodeType::Rumor;Paid[Band]+=N.RumorFoodPrice>0;
                Lore[Band]+=N.FolklorePresence.bStrigoi || N.FolklorePresence.bIele || N.FolklorePresence.bMuma;
                if(MaxGraves[ID]>=0)for(const auto& L:G.Links[ID])MaxGraves[L.Destination]=FMath::Max(MaxGraves[L.Destination],MaxGraves[ID]+int32(G.Nodes[L.Destination].NodeType==EBoardNodeType::Graveyard));
                MaxPath=FMath::Max(MaxPath,MaxGraves[ID]);
                J Node=MakeShared<FJsonObject>();Node->SetNumberField(TEXT("id"),ID);Node->SetNumberField(TEXT("x"),N.WorldPosition.X);Node->SetNumberField(TEXT("y"),N.WorldPosition.Y);
                Node->SetNumberField(TEXT("progress"),N.RouteProgress);Node->SetNumberField(TEXT("terrain"),int32(N.Terrain));Node->SetNumberField(TEXT("role"),int32(N.NodeType));
                Node->SetBoolField(TEXT("free_knowledge_cut"),N.bFreeKnowledge);Node->SetNumberField(TEXT("food"),N.FoodGain);Node->SetNumberField(TEXT("price"),N.RumorFoodPrice);
                TArray<TSharedPtr<FJsonValue>> Links;for(const auto& L:G.Links[ID]) Links.Add(MakeShared<FJsonValueNumber>(L.Destination));Node->SetArrayField(TEXT("links"),Links);Metadata.Add(MakeShared<FJsonValueObject>(Node));
            }
            TSet<int32> Layouts;bool UniqueLayouts=true;
            for(int32 E:R.GraveyardNodeSeeds) if(E!=INDEX_NONE){int32 L=FBoardRunRules::GraveyardLayoutForSeed(E);UniqueLayouts&=!Layouts.Contains(L);Layouts.Add(L);}
            Row->SetBoolField(TEXT("unique_graveyard_layouts"),UniqueLayouts);
            Row->SetNumberField(TEXT("shortest_moves"),G.Shortest);Row->SetNumberField(TEXT("longest_moves"),G.Longest);
            Row->SetNumberField(TEXT("max_graveyards_any_path"),MaxPath);Row->SetArrayField(TEXT("nodes"),Metadata);
            Row->SetNumberField(TEXT("start"),G.Start);Row->SetNumberField(TEXT("finish"),G.Finish);
            TArray<TSharedPtr<FJsonValue>> Route;for(int32 ID:R.CertifiedRoute)Route.Add(MakeShared<FJsonValueNumber>(ID));Row->SetArrayField(TEXT("route"),Route);
            TArray<TSharedPtr<FJsonValue>> Bands;for(int32 B=0;B<3;++B){J V=MakeShared<FJsonObject>();V->SetNumberField(TEXT("nodes"),Nodes[B]);V->SetNumberField(TEXT("travel_time"),Times[B]);V->SetNumberField(TEXT("travel_steps"),Steps[B]);V->SetNumberField(TEXT("travel_food"),FoodByBand[B]);V->SetNumberField(TEXT("terrain_sum"),Terrain[B]);V->SetNumberField(TEXT("villagers"),Villagers[B]);V->SetNumberField(TEXT("paid"),Paid[B]);V->SetNumberField(TEXT("folklore_nodes"),Lore[B]);
                TArray<TSharedPtr<FJsonValue>> W;for(int32 N:Weather[B])W.Add(MakeShared<FJsonValueNumber>(N));V->SetArrayField(TEXT("weather_departures"),W);Bands.Add(MakeShared<FJsonValueObject>(V));}Row->SetArrayField(TEXT("bands"),Bands);
            TArray<TSharedPtr<FJsonValue>> Forecast;int32 Streak=0,MaxStreak=0;for(auto W:Play.DailyWeather){Forecast.Add(MakeShared<FJsonValueNumber>(int32(W)));Streak=W==EBoardWeather::Clear?0:Streak+1;MaxStreak=FMath::Max(MaxStreak,Streak);}Row->SetArrayField(TEXT("forecast"),Forecast);
            TArray<TSharedPtr<FJsonValue>> Tracks;
            for(const auto* Track:{&R.EarlyWeatherTrack,&R.MiddleWeatherTrack,&R.LateWeatherTrack})
            {TArray<TSharedPtr<FJsonValue>> Values;for(auto W:*Track)Values.Add(MakeShared<FJsonValueNumber>(int32(W)));Tracks.Add(MakeShared<FJsonValueArray>(Values));}
            Row->SetArrayField(TEXT("weather_tracks"),Tracks);Row->SetNumberField(TEXT("max_adverse_streak"),MaxStreak);
        }
        Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    J Report=MakeShared<FJsonObject>();Report->SetNumberField(TEXT("starting_food"),S->StartingFood);Report->SetNumberField(TEXT("starting_bani"),S->StartingBani);Report->SetNumberField(TEXT("seeds"),Count);Report->SetNumberField(TEXT("certified"),Passed);Report->SetNumberField(TEXT("replay_failures"),ReplayFailures);
    Report->SetNumberField(TEXT("greedy_wins"),GreedyWins);Report->SetNumberField(TEXT("random_wins_of_4_per_seed"),RandomWins);
    Report->SetNumberField(TEXT("starting_configurations"),ConfigCount);Report->SetNumberField(TEXT("finishable_configurations"),ConfigPass);Report->SetArrayField(TEXT("rows"),Rows);
    FString Text;auto Writer=TJsonWriterFactory<>::Create(&Text);FJsonSerializer::Serialize(Report.ToSharedRef(),Writer);
    FString Folder=FPaths::ProjectSavedDir()/TEXT("BoardValidation");IFileManager::Get().MakeDirectory(*Folder,true);FFileHelper::SaveStringToFile(Text,*(Folder/(TEXT("arcade-")+Label+TEXT(".json"))));
    AddInfo(FString::Printf(TEXT("%s: %d/%d certified; %d replay failures; %d greedy wins; %d/%d starting equipment configurations finishable."),*Label,Passed,Count,ReplayFailures,GreedyWins,ConfigPass,ConfigCount));
    TestEqual(TEXT("Every exposed certificate replays gameplay"),ReplayFailures,0);
    World->DestroyWorld(false);return true;
}
}
#endif
