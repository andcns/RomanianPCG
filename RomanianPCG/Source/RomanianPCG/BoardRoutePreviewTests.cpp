#include "BoardRunPresentation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BoardNavigationGraph.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardNodeFloaterTests,"RomanianPCG.Run.NodeFloaters",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardNodeFloaterTests::RunTest(const FString&)
{
    FBoardNavigationGraph G; G.Start=0; G.Finish=6; G.Links.SetNum(7);
    for(int32 I=0;I<7;++I) G.Nodes.Add({I,FVector(I*250,0,0),I,I==6});
    G.Nodes[1].Terrain=EBoardTerrain::FarmFields; G.Nodes[2].Terrain=G.Nodes[3].Terrain=EBoardTerrain::Hills;
    G.Nodes[4].Terrain=EBoardTerrain::Marshland; G.Nodes[5].Terrain=EBoardTerrain::Rest;
    G.Links[0].Add({1,{}}); G.Links[1].Add({2,{}}); G.Links[2].Add({3,{}}); G.Links[3].Add({5,{}});
    auto F=FBoardRunPresentation::UpcomingNodeFloaters(G,0);
    TestEqual(TEXT("Two following nodes have separate floaters"),F.Num(),2);
    TestTrue(TEXT("Consecutive Hills are attached to their distinct nodes"),F[0].NodeID==2 && F[1].NodeID==3 && F[0].TypeLabel==TEXT("Hills") && F[1].TypeLabel==TEXT("Hills"));
    TestTrue(TEXT("Near/far opacity is translucent and decreases with distance"),F[0].Depth==2 && F[1].Depth==3 && F[0].Opacity<1 && F[1].Opacity>0 && F[0].Opacity>F[1].Opacity);
    TestTrue(TEXT("World anchors are gameplay stop positions"),F[0].WorldPosition==G.Nodes[2].WorldPosition && F[1].WorldPosition==G.Nodes[3].WorldPosition);
    TestFalse(TEXT("Immediate destination and fourth stop are excluded"),F.ContainsByPredicate([](const auto& Item){return Item.NodeID==1 || Item.NodeID==5;}));
    G.Links[0].Add({4,{}}); G.Links[4].Add({5,{}}); G.Links[5].Add({6,{}});
    F=FBoardRunPresentation::UpcomingNodeFloaters(G,0);
    TestEqual(TEXT("All fork paths receive their own node labels"),F.Num(),4);
    TestTrue(TEXT("Finish is visible but nothing beyond it"),F.ContainsByPredicate([](const auto& Item){return Item.NodeID==6 && Item.TypeLabel==TEXT("Finish") && Item.Depth==3;}));
    // Shared node 3 is reached in two moves through the second branch, three through the first.
    G.Links[4].Add({3,{}}); G.Links[1].Add({2,{}}); G.Links[0].Add({99,{}}); G.Links[0].Add({0,{}}); G.Links[2].Add({0,{}});
    F=FBoardRunPresentation::UpcomingNodeFloaters(G,0);
    TestEqual(TEXT("Merges and duplicate links give one floater per gameplay node"),F.FilterByPredicate([](const auto& Item){return Item.NodeID==3;}).Num(),1);
    TestTrue(TEXT("Shared nodes use the nearer opacity"),F.ContainsByPredicate([](const auto& Item){return Item.NodeID==3 && Item.Depth==2 && FMath::IsNearlyEqual(Item.Opacity,.72f);}));
    G.Nodes[2].NodeType=EBoardNodeType::Rumor; G.Nodes[3].NodeType=EBoardNodeType::Graveyard;
    F=FBoardRunPresentation::UpcomingNodeFloaters(G,0);
    TestTrue(TEXT("Future roles show type only without cost/terrain/lore detail"),F.ContainsByPredicate([](const auto& Item){return Item.NodeID==2 && Item.TypeLabel==TEXT("Villager interaction");}) && F.ContainsByPredicate([](const auto& Item){return Item.NodeID==3 && Item.TypeLabel==TEXT("Encounter");}));
    G.Links[0].Add({3,{}});
    F=FBoardRunPresentation::UpcomingNodeFloaters(G,0);
    TestFalse(TEXT("A directly selectable node keeps its detailed card instead of a duplicate floater"),F.ContainsByPredicate([](const auto& Item){return Item.NodeID==3;}));
    G.Links[6].Add({2,{}});
    TestTrue(TEXT("No lookahead past Finish or an invalid node"),FBoardRunPresentation::UpcomingNodeFloaters(G,6).IsEmpty() && FBoardRunPresentation::UpcomingNodeFloaters(G,99).IsEmpty());
    return true;
}
#endif
