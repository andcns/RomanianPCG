#include "BoardRunPresentation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardEnvironmentTags.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardNodeCardTests,"RomanianPCG.Run.DebugNodeCard",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardNodeCardTests::RunTest(const FString&)
{
    FBoardNavigationNode N;N.NodeID=7;N.Terrain=EBoardTerrain::FarmFields;N.FoodGain=6;
    N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Farm);
    FBoardRunState S;S.Resources.Food=100;
    FBoardMoveQuote Q;Q.BaseTimeCost=Q.TimeCost=2;Q.FoodCost=6;
    auto Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestEqual(TEXT("Card shows only type, feature and estimated cost"),Text,
        FString(TEXT("Farm Fields\nFeature: None\nEstimated cost: 4 hours / 6 Food")));
    N.Terrain=EBoardTerrain::Marshland;N.EnvironmentalTags.Reset();
    N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest);
    N.EnvironmentalTags.AddTag(BoardEnvironmentTags::BurialGround);
    N.bAtCrossroads=true;N.FolklorePresence.bStrigoi=N.FolklorePresence.bIele=N.FolklorePresence.bMuma=true;
    Q.BaseTimeCost=6;Q.FolkloreTimeCost=2;Q.TimeCost=14;Q.FoodCost=0;
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S,true);
    TestTrue(TEXT("Authored features remain visible"),Text.Contains(TEXT("Feature: Burial ground, Crossroads, Forest edge")));
    TestTrue(TEXT("Quote remains a compact estimate"),Text.Contains(TEXT("Estimated cost: 28 hours / 0 Food")));
    for(const TCHAR* Hidden:{TEXT("Strigoi"),TEXT("Iele"),TEXT("Muma"),TEXT("Hungry"),TEXT("reward"),TEXT("Travel terrain"),TEXT("Folklore:")})
        TestFalse(TEXT("Compact player card never reveals consequences or internals"),Text.Contains(Hidden));
    N.NodeType=EBoardNodeType::Rumor;N.RumorFoodPrice=3;
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestTrue(TEXT("Villager role wins over terrain and avoids payment details"),
        Text.StartsWith(TEXT("Villager interaction - Marshland")) && !Text.Contains(TEXT("Travel tip:")));
    N.bLocalInn=true;
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestTrue(TEXT("Inn is explicitly labeled rather than generic villager"),Text.StartsWith(TEXT("Local Inn - Marshland")));
    return true;
}
#endif
