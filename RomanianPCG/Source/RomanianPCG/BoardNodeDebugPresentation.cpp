#include "BoardRunPresentation.h"
#include "BoardRunRules.h"
#include "BoardEnvironmentTags.h"
#include "BoardNavigationGraph.h"

namespace
{
FString BoardCardNodeName(const FBoardNavigationNode& N)
{
    const TCHAR* Terrains[]={TEXT("Rest stop"),TEXT("Farm Fields"),TEXT("Hills"),TEXT("Mountain Path"),TEXT("Marshland"),TEXT("Forest")};
    const TCHAR* Terrain=Terrains[FMath::Clamp(static_cast<int32>(N.Terrain),0,5)];
    if(N.bIsFinish) return TEXT("Finish");
    if(N.NodeType==EBoardNodeType::Rumor)
        return FString::Printf(TEXT("%s - %s"),N.bLocalInn ? TEXT("Local Inn") : TEXT("Villager interaction"),Terrain);
    if(N.NodeType==EBoardNodeType::Graveyard)
        return FString::Printf(TEXT("Graveyard encounter - %s"),Terrain);
    return Terrain;
}
}

TArray<FBoardNodeFloater> FBoardRunPresentation::UpcomingNodeFloaters(const FBoardNavigationGraph& G,int32 CurrentNodeID)
{
    TArray<FBoardNodeFloater> Floaters;
    if(!G.Nodes.IsValidIndex(CurrentNodeID) || G.Nodes[CurrentNodeID].bIsFinish || CurrentNodeID==G.Finish) return Floaters;
    TArray<int32> Depth,Queue; Depth.Init(INDEX_NONE,G.Nodes.Num());
    Depth[CurrentNodeID]=0; Queue.Add(CurrentNodeID);
    for(int32 Index=0;Index<Queue.Num();++Index)
    {
        const int32 ID=Queue[Index];
        if(Depth[ID]>=3 || ID==G.Finish || G.Nodes[ID].bIsFinish || !G.Links.IsValidIndex(ID)) continue;
        TArray<int32> Next;
        for(const auto& L:G.Links[ID])
            if(G.Nodes.IsValidIndex(L.Destination) && L.Destination!=ID) Next.AddUnique(L.Destination);
        Next.Sort();
        for(int32 Dest:Next) if(Depth[Dest]==INDEX_NONE)
        { Depth[Dest]=Depth[ID]+1; Queue.Add(Dest); }
    }
    // BFS chooses the nearest distance at merges. Immediate destinations retain detailed cards.
    for(int32 Distance:{2,3}) for(int32 ID=0;ID<G.Nodes.Num();++ID) if(Depth[ID]==Distance)
    {
        const auto& N=G.Nodes[ID]; FBoardNodeFloater F;
        F.NodeID=ID; F.Depth=Distance; F.WorldPosition=N.WorldPosition;
        F.Opacity=Distance==2 ? .72f : .36f;
        F.TypeLabel=N.bIsFinish ? TEXT("Finish") : N.NodeType==EBoardNodeType::Rumor ? (N.bLocalInn ? TEXT("Local Inn") : TEXT("Villager interaction"))
            : N.NodeType==EBoardNodeType::Graveyard ? TEXT("Encounter") : BoardCardNodeName(N);
        Floaters.Add(MoveTemp(F));
    }
    return Floaters;
}

FString FBoardRunPresentation::NodeDebugCard(const FBoardNavigationNode& N,const FBoardMoveQuote& Q,const FBoardRunState& S,bool bRevealUnresolvedFolklore)
{
    // Player-facing cards show route facts only. Hidden folklore and detailed
    // movement/arrival diagnostics stay in the report and logs.
    FString Text=BoardCardNodeName(N);
    TArray<FString> Features;
    if(N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::Farm) && N.Terrain!=EBoardTerrain::FarmFields) Features.Add(TEXT("Farm"));
    if(N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::BurialGround)) Features.Add(TEXT("Burial ground"));
    if(N.bAtCrossroads) Features.Add(TEXT("Crossroads"));
    if(FBoardRunRules::IsFolkloreEligible(N) && N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::Forest)
        && N.Terrain!=EBoardTerrain::Forest) Features.Add(TEXT("Forest edge"));
    Text+=FString::Printf(TEXT("\nFeature: %s"),Features.IsEmpty() ? TEXT("None") : *FString::Join(Features,TEXT(", ")));
    Text+=FString::Printf(TEXT("\nEstimated cost: %d hours / %d Food"),
        Q.TimeCost*(24/FBoardRunRules::TimeUnitsPerDay),Q.FoodCost);
    return Text;
}

