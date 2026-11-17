#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "BoardRunRules.h"
#include "BoardRunSubsystem.h"
#include "Engine/GameInstance.h"
#include "BoardNavigationSettings.h"
#include "BoardNavigationGraph.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"
#include "UObject/Script.h"
#include "Engine/World.h"

namespace BoardArcadeBehaviorTests
{
constexpr auto TestFlags=EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherFreeze,"RomanianPCG.Arcade.WeatherFreezeAndRelief",TestFlags)
bool FWeatherFreeze::RunTest(const FString&)
{
    auto* S=DuplicateObject<UBoardNavigationSettings>(GetDefault<UBoardNavigationSettings>(),GetTransientPackage());
    S->bArcadeWeather=true; FBoardRunState R;FBoardRunRules::Initialize(R,*S,93,0);
    FBoardRunRules::EnsureForecast(R,*S,100);
    for(const auto* Track:{&R.EarlyWeatherTrack,&R.MiddleWeatherTrack,&R.LateWeatherTrack})
    {
        int32 Streak=0;for(auto W:*Track){Streak=W==EBoardWeather::Clear ? 0 : Streak+1;TestTrue(TEXT("Each seeded track has at most two adverse days"),Streak<=2);}
    }
    const auto Early=R.EarlyWeatherTrack,Middle=R.MiddleWeatherTrack,Late=R.LateWeatherTrack;
    const auto Frozen=R.DailyWeather;R.ElapsedTimeUnits=11;
    FBoardNavigationNode N;N.NodeID=1;N.RouteProgress=.8f;N.Terrain=EBoardTerrain::Rest;
    auto Replay=R;FBoardRunRules::ProjectMove(R,*S,N);
    TestEqual(TEXT("Boundary crossed during travel uses departure stage"),R.DailyWeather[1],Early[1]);
    TestEqual(TEXT("Successful late arrival queues stage, never changes that day"),R.PendingWeatherStage,2);
    TestEqual(TEXT("Existing day zero unchanged"),R.DailyWeather[0],Frozen[0]);
    R.ElapsedTimeUnits=24;FBoardRunRules::FreezeArcadeDays(R);
    const auto Expected=R.DailyWeather[0]!=EBoardWeather::Clear && R.DailyWeather[1]!=EBoardWeather::Clear ? EBoardWeather::Clear : Late[2];
    TestEqual(TEXT("Next day uses precomputed late track with cross-track relief"),R.DailyWeather[2],Expected);
    TestTrue(TEXT("Day commitment does not reroll tracks"),Early==R.EarlyWeatherTrack && Middle==R.MiddleWeatherTrack && Late==R.LateWeatherTrack);
    R.Resources.Food=0;R.Resources.Bani=0;R.EquippedItems={EBoardItem::Boots,EBoardItem::Lantern};
    TestEqual(TEXT("Resources and equipment do not adapt weather"),FBoardRunRules::GetTurn(R).Weather,Expected);
    Replay.Resources.Food=0;FBoardRunRules::ProjectMove(Replay,*S,N);
    TestTrue(TEXT("Same seed, graph-stage path and clock reproduce committed days regardless of supplies on Rest"),Replay.DailyWeather==TArray<EBoardWeather>({Frozen[0],Early[1]}));
    auto Slow=Replay;Slow.PendingWeatherStage=0;Slow.DailyWeather.Reset();Slow.ElapsedTimeUnits=60;FBoardRunRules::FreezeArcadeDays(Slow);
    TestEqual(TEXT("Slow early player uses early day-five track"),Slow.DailyWeather[5],Early[5]);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLayoutContract,"RomanianPCG.Arcade.ExistingGraveyardLayoutContract",TestFlags)
bool FLayoutContract::RunTest(const FString&)
{
    FEditorScriptExecutionGuard Guard;
    UClass* C=LoadClass<AActor>(nullptr,TEXT("/Game/RomanianPCG/Biomes/Graveyard/BP_GraveyardBiomeGenerator.BP_GraveyardBiomeGenerator_C"));
    if(!TestNotNull(TEXT("Existing unmodified biome generator loads"),C))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);auto* A=World->SpawnActor<AActor>(C);
    auto* Seed=FindFProperty<FIntProperty>(C,TEXT("Seed"));auto* Layout=FindFProperty<FIntProperty>(C,TEXT("LayoutVariant"));auto* Generate=A->FindFunction(TEXT("RegenerateTerrain"));
    if(!Seed || !Layout || !Generate) {AddError(TEXT("Existing Graveyard seed/layout contract missing"));World->DestroyWorld(false);return false;}
    TSet<int32> Seen;
    for(int32 Value:{2,5,1,4,0,3,6,124,42,1111,MAX_int32,MIN_int32})
    {
        FEditorScriptExecutionGuard Iteration;Seed->SetPropertyValue_InContainer(A,Value);A->ProcessEvent(Generate,nullptr);
        int32 Actual=Layout->GetPropertyValue_InContainer(A);Seen.Add(Actual);
        TestEqual(TEXT("Layout seed prediction matches actual generator"),FBoardRunRules::GraveyardLayoutForSeed(Value),Actual);
    }
    TestEqual(TEXT("Eight authored variants remain available"),Seen.Num(),8);World->DestroyWorld(false);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlacement,"RomanianPCG.Arcade.PlacementAndShortBoard",TestFlags)
bool FPlacement::RunTest(const FString&)
{
    auto* S=DuplicateObject<UBoardNavigationSettings>(GetDefault<UBoardNavigationSettings>(),GetTransientPackage());S->bArcadePacing=S->bArcadeWeather=true;
    FBoardNavigationGraph G;G.Start=0;G.Finish=5;G.Links.SetNum(6);
    for(int32 I=0;I<6;++I){G.Nodes.Add({I,FVector::ZeroVector,I,I==5});if(I<5)G.Links[I].Add({I+1,{}});}
    FBoardRunState R;FString Error;
    TestTrue(TEXT("Affordable short board is accepted rather than rejected as too easy"),FBoardRunRules::PrepareBoard(G,*S,143,R,Error));
    TestEqual(TEXT("Deadline still uses original budget formula"),R.CurrentDeadline,R.OptimalRouteCost+S->BudgetLeewayMoves*FMath::DivideAndRoundUp(R.OptimalRouteCost,R.CertifiedRoute.Num()));
    int32 Graveyards=0;TSet<int32> Layouts;bool Free=false,Paid=false;
    for(const auto& N:G.Nodes){Graveyards+=N.NodeType==EBoardNodeType::Graveyard;Free|=N.NodeType==EBoardNodeType::Rumor && N.RumorFoodPrice==0;Paid|=N.NodeType==EBoardNodeType::Rumor && N.RumorFoodPrice>0;}
    for(int32 Seed:R.GraveyardNodeSeeds)if(Seed!=INDEX_NONE)Layouts.Add(FBoardRunRules::GraveyardLayoutForSeed(Seed));
    TestTrue(TEXT("No more than two placed Graveyards"),Graveyards<=2);TestEqual(TEXT("No layout repeats among placed encounters"),Layouts.Num(),Graveyards);
    TestTrue(TEXT("Free knowledge is available"),Free);
    S->NodeTypeOverrides.Reset();for(int32 I=1;I<=3;++I){FBoardNodeTypeOverride O;O.BoardSeed=143;O.NodeID=I;O.NodeType=EBoardNodeType::Graveyard;S->NodeTypeOverrides.Add(O);}
    TestFalse(TEXT("Invalid authored encounter overrides fail visibly"),FBoardRunRules::Validate(*S,Error));
    TestTrue(TEXT("Authored cap failure has a reason"),Error.Contains(TEXT("two authored")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTutorialPreset,"RomanianPCG.Arcade.TutorialPresetAndSelection",TestFlags)
bool FTutorialPreset::RunTest(const FString&)
{
    const auto* S=GetDefault<UBoardNavigationSettings>();FString Error;
    TestTrue(TEXT("Production preset validates"),FBoardRunRules::Validate(*S,Error));
    TestEqual(TEXT("Locked tutorial candidate"),S->TutorialSeed,175);
    auto* GI=NewObject<UGameInstance>();auto* Run=NewObject<UBoardRunSubsystem>(GI);
    TestEqual(TEXT("First automatic selection uses preset"),Run->ChooseNewRunSeed(),175);
    TestNotEqual(TEXT("Second automatic selection remains procedural"),Run->ChooseNewRunSeed(),175);
    FBoardRunState R;FBoardRunRules::Initialize(R,*S,175,0);FBoardRunRules::EnsureForecast(R,*S,30);
    TestTrue(TEXT("Locked early forecast imported exactly"),R.EarlyWeatherTrack==S->TutorialWeatherTracks[0].Days);
    TestTrue(TEXT("Locked middle forecast imported exactly"),R.MiddleWeatherTrack==S->TutorialWeatherTracks[1].Days);
    TestTrue(TEXT("Locked late forecast imported exactly"),R.LateWeatherTrack==S->TutorialWeatherTracks[2].Days);
    return true;
}

}
#endif
