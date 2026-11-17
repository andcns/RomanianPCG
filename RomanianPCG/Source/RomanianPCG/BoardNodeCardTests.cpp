#include "BoardRunPresentation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardEnvironmentTags.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardNodeCardTests,"RomanianPCG.Run.DebugNodeCard",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardNodeCardTests::RunTest(const FString&)
{
    FBoardNavigationNode N; N.NodeID=7; N.Terrain=EBoardTerrain::FarmFields; N.FoodGain=6;
    N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Farm);
    FBoardRunState S; S.ElapsedTimeUnits=0; S.CurrentDeadline=1000; S.Resources.Food=100; S.DailyWeather={EBoardWeather::Clear};
    FBoardMoveQuote Q; Q.BaseTimeCost=Q.TimeCost=2; Q.FoodCost=6;
    auto Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestEqual(TEXT("Ordinary farm card contains only destination, cost, reward and folklore presence"),Text,
        FString(TEXT("Farm Fields\nTravel terrain: Farm Fields\nTravel: 4 hours | 6 Food\nFood reward: +6\nMartisor missing: reward blocked\nTotal Food gain: 0\nFolklore: None")));
    N.Terrain=EBoardTerrain::Marshland; N.FoodGain=0; N.EnvironmentalTags.Reset();
    N.EnvironmentalTags.AddTag(BoardEnvironmentTags::Forest); N.EnvironmentalTags.AddTag(BoardEnvironmentTags::BurialGround);
    N.bAtCrossroads=true; N.FolklorePresence.NodeID=7; N.FolklorePresence.bStrigoi=N.FolklorePresence.bIele=N.FolklorePresence.bMuma=true;
    S.ElapsedTimeUnits=9; S.DailyWeather={EBoardWeather::HeavyFog}; S.PendingFolkloreTime=2;
    S.EquippedItems.Slot1=EBoardItem::Garlic; S.EquippedItems.Slot2=EBoardItem::Pelin;
    Q.BaseTimeCost=6; Q.FolkloreTimeCost=2; Q.TimeCost=14; Q.FoodCost=0;
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    for(const TCHAR* Fact:{TEXT("Travel terrain: Marshland"),TEXT("Burial ground | Crossroads | Forest edge (folklore)"),TEXT("Folklore: Strigoi, Iele, Muma Padurii"),TEXT("Garlic + Pelin: +1 Food, +1 deadline day"),TEXT("Hungry: +12 hours included; no Food spent"),TEXT("Includes Muma delay: +4 hours"),TEXT("Muma does not apply during this encounter.")})
        TestTrue(TEXT("Card keeps actionable location, consequence and separate included delays"),Text.Contains(Fact));
    for(const TCHAR* Removed:{TEXT("NODE "),TEXT("Environment:"),TEXT("Crossroads: No"),TEXT("Eligible folklore:"),TEXT("Resolves:"),TEXT("Departure:"),TEXT("Time units:"),TEXT("Supplies sufficient"),TEXT("[Elite]"),TEXT("[Basic]")})
        TestFalse(TEXT("Card omits implementation details and redundant labels"),Text.Contains(Removed));
    S.EquippedItems={};
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestTrue(TEXT("Unprotected overlap previews only Strigoi's negative outcome"),Text.Contains(TEXT("lose up to 1 Food")) && Text.Contains(TEXT("Strigoi takes priority")) && !Text.Contains(TEXT("sends you back")));
    S.ElapsedTimeUnits=3; S.DailyWeather={EBoardWeather::Clear}; N.FolklorePresence.bIele=false;
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestTrue(TEXT("Only seeded entities are listed; inactive conditions explicit"),!Text.Contains(TEXT("Iele")) && Text.Contains(TEXT("Strigoi: needs Evening departure")) && Text.Contains(TEXT("Muma: needs Heavy Fog + Afternoon/Evening")));
    N.FolklorePresence.bStrigoi=N.FolklorePresence.bMuma=false; N.FolklorePresence.bIele=true;
    S.ElapsedTimeUnits=9;
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestTrue(TEXT("Iele gives explicit retreat and extra charge"),Text.Contains(TEXT("Iele: sends you back (no Pelin)")) && Text.Contains(TEXT("0 extra hours, 0 extra Food")));
    S.EquippedItems.Slot2=EBoardItem::Pelin;
    TestTrue(TEXT("Real equipped Pelin changes the consequence preview"),FBoardRunPresentation::NodeDebugCard(N,Q,S).Contains(TEXT("Iele: protected by Pelin")));
    FBoardFolkloreResult Resolved; Resolved.NodeID=N.NodeID; S.FolkloreHistory.Add(Resolved);
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestTrue(TEXT("Resolved Iele remains named but never previews another retreat"),Text.Contains(TEXT("Folklore: Iele")) && Text.Contains(TEXT("Already resolved; no repeat effect.")) && !Text.Contains(TEXT("sends you back")));
    S.FolkloreHistory.Reset(); N.NodeType=EBoardNodeType::Rumor; N.RumorFoodPrice=3;
    Text=FBoardRunPresentation::NodeDebugCard(N,Q,S);
    TestTrue(TEXT("Villager role distinguishes interaction from terrain without folklore"),Text.StartsWith(TEXT("Villager interaction - Marshland")) && Text.Contains(TEXT("Folklore: None")) && Text.Contains(TEXT("Travel tip: 3 Food; leave +2 hours")));
    TestEqual(TEXT("Formatting cannot consume pending effect"),S.PendingFolkloreTime,2);
    return true;
}
#endif
