#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardRunRules.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/Script.h"
#include "UObject/UnrealType.h"
#include "Engine/World.h"

namespace BoardPerformanceAudit
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeReadCost,"RomanianPCG.Performance.StateReadsAndGeneration",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNativeReadCost::RunTest(const FString&)
{
    FEditorScriptExecutionGuard Guard;
    UClass* Class=LoadClass<AActor>(nullptr,TEXT("/Game/RomanianPCG/Board/BPs/BP_BoardGenerator.BP_BoardGenerator_C"));
    if(!TestNotNull(TEXT("Existing board class"),Class)) return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);auto* Board=World->SpawnActor<AActor>(Class);
    auto* SeedProperty=FindFProperty<FIntProperty>(Class,TEXT("GenerationSeed"));auto* Generate=Board->FindFunction(TEXT("RegenerateBoard"));
    const auto* Settings=GetDefault<UBoardNavigationSettings>();
    TArray<TSharedPtr<FJsonValue>> Cases;FBoardRunState Finish;
    for(int32 Seed:{175,707,259,851,1108,1934,MAX_int32,MIN_int32})
    {
        SeedProperty->SetPropertyValue_InContainer(Board,Seed);double Start=FPlatformTime::Seconds();Board->ProcessEvent(Generate,nullptr);
        const double GenerateMs=(FPlatformTime::Seconds()-Start)*1000;
        FBoardRoadSnapshot Snapshot;FBoardNavigationGraph Graph;FString Error;FBoardRunState State;
        if(!TestTrue(TEXT("Accepted graph builds"),Snapshot.Read(*Board) && Graph.Build(Snapshot,*Settings))) continue;
        Start=FPlatformTime::Seconds();const bool Prepared=FBoardRunRules::PrepareBoard(Graph,*Settings,Seed,State,Error);
        const double CertifyMs=(FPlatformTime::Seconds()-Start)*1000;
        if(!TestTrue(TEXT("Certificate succeeds"),Prepared)) continue;
        for(int32 Node:State.CertifiedRoute)
        {
            const auto Record=FBoardRunRules::ProjectMove(State,*Settings,Graph.Nodes[Node],true);
            FBoardRunRules::RecordMovement(State,Record);
            if(State.PendingRumorNodeID!=INDEX_NONE) FBoardRunRules::ResolveRumor(State,State.CertifiedRumorPayNodeIDs.Contains(Node));
        }
        Finish=State;
        auto Case=MakeShared<FJsonObject>();Case->SetNumberField(TEXT("seed"),Seed);Case->SetNumberField(TEXT("generator_ms"),GenerateMs);Case->SetNumberField(TEXT("certification_ms"),CertifyMs);Case->SetNumberField(TEXT("nodes"),Graph.Nodes.Num());Case->SetNumberField(TEXT("journey_history"),State.MovementHistory.Num());Cases.Add(MakeShared<FJsonValueObject>(Case));
    }
    World->DestroyWorld(false);
    // Same representative late-run data and scalar read, retaining the Blueprint-copy contract.
    // Allocation/copy cost is measured separately from the rest of rendering; this is not an FPS claim.
    constexpr int32 Reads=50000;int64 CopySum=0,ViewSum=0;
    double Start=FPlatformTime::Seconds();
    for(int32 I=0;I<Reads;++I){FBoardRunState Copy(Finish);CopySum+=Copy.Resources.Food+Copy.EventHistory.Num();}
    double CopyMs=(FPlatformTime::Seconds()-Start)*1000;Start=FPlatformTime::Seconds();
    for(int32 I=0;I<Reads;++I){const FBoardRunState& View=Finish;ViewSum+=View.Resources.Food+View.EventHistory.Num();}
    double ViewMs=(FPlatformTime::Seconds()-Start)*1000;
    TestEqual(TEXT("Reference reads preserve values"),ViewSum,CopySum);
    auto Report=MakeShared<FJsonObject>();Report->SetStringField(TEXT("scope"),TEXT("Development editor CPU microbenchmark; no GPU/frame-rate guarantee."));Report->SetArrayField(TEXT("cases"),Cases);Report->SetNumberField(TEXT("reads"),Reads);Report->SetNumberField(TEXT("full_state_copy_ms"),CopyMs);Report->SetNumberField(TEXT("state_reference_ms"),ViewMs);Report->SetNumberField(TEXT("history_entries"),Finish.MovementHistory.Num());
    FString Text;auto Writer=TJsonWriterFactory<>::Create(&Text);FJsonSerializer::Serialize(Report,Writer);
    const auto Path=FPaths::ProjectSavedDir()/TEXT("BoardValidation/performance-native.json");FFileHelper::SaveStringToFile(Text,*Path);
    return true;
}
}
#endif
