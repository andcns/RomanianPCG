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
        return FString::Printf(TEXT("Villager interaction - %s"),Terrain);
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
        F.TypeLabel=N.bIsFinish ? TEXT("Finish") : N.NodeType==EBoardNodeType::Rumor ? TEXT("Villager interaction")
            : N.NodeType==EBoardNodeType::Graveyard ? TEXT("Encounter") : BoardCardNodeName(N);
        Floaters.Add(MoveTemp(F));
    }
    return Floaters;
}

FString FBoardRunPresentation::NodeDebugCard(const FBoardNavigationNode& N,const FBoardMoveQuote& Q,const FBoardRunState& S,bool bRevealUnresolvedFolklore)
{
    FString Text=BoardCardNodeName(N);
    const bool Eligible=FBoardRunRules::IsFolkloreEligible(N);
    TArray<FString> Features;
    if(N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::Farm) && N.Terrain!=EBoardTerrain::FarmFields) Features.Add(TEXT("Farm (Morning / Martisor)"));
    if(N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::BurialGround)) Features.Add(TEXT("Burial ground"));
    if(N.bAtCrossroads) Features.Add(TEXT("Crossroads"));
    // Preserve gameplay-relevant authored metadata when it differs from travel terrain.
    if(Eligible && N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::Forest) && N.Terrain!=EBoardTerrain::Forest)
        Features.Add(TEXT("Forest edge (folklore)"));
    if(!Features.IsEmpty()) Text+=TEXT("\nFeatures: ")+FString::Join(Features,TEXT(" | "));
    const TCHAR* TerrainNames[]={TEXT("Rest"),TEXT("Farm Fields"),TEXT("Hills"),TEXT("Mountain Path"),TEXT("Marshland"),TEXT("Forest")};
    Text+=FString::Printf(TEXT("\nTravel terrain: %s"),TerrainNames[FMath::Clamp(int32(N.Terrain),0,5)]);
    Text+=TEXT("\n")+TravelCost(Q);
    constexpr int32 HoursPerUnit=24/FBoardRunRules::TimeUnitsPerDay;
    const int32 Hunger=FMath::Max(0,Q.TimeCost-Q.FolkloreTimeCost-Q.BaseTimeCost);
    if(Hunger>0) Text+=FString::Printf(TEXT("\nHungry: +%d hours included; no Food spent"),Hunger*HoursPerUnit);
    if(Q.FolkloreTimeCost>0) Text+=FString::Printf(TEXT("\nIncludes Muma delay: +%d hours"),Q.FolkloreTimeCost*HoursPerUnit);
    const auto Food=FBoardRunRules::QuoteArrivalFood(S,N,Q.TimeCost,Q.FoodCost);
    if(Food.bSkipped)
    {
        if(Food.OriginalReward>0 || (Food.bFarm && Food.bMorning))
            Text+=S.ArrivedNodeIDs.Contains(N.NodeID) ? TEXT("\nFood already resolved: no repeat") : TEXT("\nNo arrival Food: run ends on arrival");
    }
    else if(Food.bFarm && Food.bMorning)
    {
        Text+=FString::Printf(TEXT("\nFood reward: %s%d"),Food.OriginalReward>0 ? TEXT("+") : TEXT(""),Food.OriginalReward);
        if(Food.bMartisorEquipped)
            Text+=Food.OriginalReward>0 ? TEXT("\nMartisor bonus: +1") : TEXT("\nMartisor: prevents -1 Food");
        else Text+=Food.bRewardBlocked ? TEXT("\nMartisor missing: reward blocked") : TEXT("\nMartisor missing: -1 Food (floor 0)");
        Text+=Food.FoodDelta>=0 ? FString::Printf(TEXT("\nTotal Food gain: %s%d"),Food.FoodDelta>0 ? TEXT("+") : TEXT(""),Food.FoodDelta) : FString::Printf(TEXT("\nFood change: %d"),Food.FoodDelta);
    }
    else if(Food.OriginalReward>0) Text+=FString::Printf(TEXT("\nFood reward: +%d"),Food.FoodDelta);
    if(N.NodeType==EBoardNodeType::Rumor)
    {
        if(S.ArrivedNodeIDs.Contains(N.NodeID)) Text+=TEXT("\nVillager already visited");
        else Text+=N.RumorFoodPrice>0 ? FString::Printf(TEXT("\nTravel tip: %d Food; leave +2 hours"),N.RumorFoodPrice)
            : TEXT("\nAdvice: free folklore tutorial");
    }

    const auto* Known=S.FolkloreHistory.FindByPredicate([&](const auto& R){return R.NodeID==N.NodeID;});
    if(!bRevealUnresolvedFolklore && (!Known || !(Known->bStrigoiActive || Known->bIeleActive || Known->bMumaActive))) return Text;
    const auto* Stored=S.FolkloreAssignments.FindByPredicate([&](const auto& P){return P.NodeID==N.NodeID;});
    const auto& P=Stored ? *Stored : N.FolklorePresence;
    const bool Strigoi=Eligible && (bRevealUnresolvedFolklore ? P.bStrigoi : Known->bStrigoiActive) && N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::BurialGround);
    const bool Iele=Eligible && (bRevealUnresolvedFolklore ? P.bIele : Known->bIeleActive) && N.bAtCrossroads;
    const bool Muma=Eligible && (bRevealUnresolvedFolklore ? P.bMuma : Known->bMumaActive) && N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::Forest);
    TArray<FString> Entities;
    if(Strigoi) Entities.Add(TEXT("Strigoi"));
    if(Iele) Entities.Add(TEXT("Iele"));
    if(Muma) Entities.Add(TEXT("Muma Padurii"));
    Text+=TEXT("\nFolklore: ")+(Entities.IsEmpty() ? FString(TEXT("None")) : FString::Join(Entities,TEXT(", ")));
    if(Entities.IsEmpty()) return Text;
    if(S.FolkloreHistory.ContainsByPredicate([&](const auto& R){return R.NodeID==N.NodeID;}))
        return Text+TEXT("\nAlready resolved; no repeat effect.");

    const auto Turn=FBoardRunRules::GetTurn(S);
    const bool Evening=Turn.Phase==EBoardTimePhase::Evening;
    const bool Fog=Turn.Weather==EBoardWeather::HeavyFog;
    const bool MumaTime=Evening || Turn.Phase==EBoardTimePhase::Afternoon;
    const bool SA=Strigoi && Evening,IA=Iele && Evening,MA=Muma && Fog && MumaTime;
    const bool Garlic=S.EquippedItems.Contains(EBoardItem::Garlic),Pelin=S.EquippedItems.Contains(EBoardItem::Pelin);
    // Match the existing resolver: blessing > Strigoi > Iele > Muma; protection never falls through.
    if(SA && IA && Garlic && Pelin)
        Text+=TEXT("\nGarlic + Pelin: +1 Food, +1 deadline day");
    else if(SA)
        Text+=Garlic ? TEXT("\nStrigoi: protected by Garlic") : TEXT("\nStrigoi: lose up to 1 Food (no Garlic)");
    else if(IA)
        Text+=Pelin ? TEXT("\nIele: protected by Pelin") : TEXT("\nIele: sends you back (no Pelin)\nRetreat: 0 extra hours, 0 extra Food");
    else if(MA)
        Text+=S.EquippedItems.Contains(EBoardItem::IronCross) ? TEXT("\nMuma: protected by Iron Cross")
            : TEXT("\nMuma: next non-Rest trip +4 hours");
    if(SA && IA && Garlic && Pelin && MA)
        Text+=TEXT("\nMuma does not apply during this encounter.");
    else if((SA && IA && !(Garlic && Pelin)) || (SA && MA))
        Text+=TEXT("\nStrigoi takes priority over other folklore.");
    else if(IA && MA) Text+=TEXT("\nMuma does not apply during this encounter.");
    if(!Evening && (Strigoi || Iele))
        Text+=Strigoi && Iele ? TEXT("\nStrigoi + Iele: need Evening departure")
            : Strigoi ? TEXT("\nStrigoi: needs Evening departure") : TEXT("\nIele: needs Evening departure");
    if(Muma && !MA)
        Text+=!Fog && !MumaTime ? TEXT("\nMuma: needs Heavy Fog + Afternoon/Evening")
            : !Fog ? TEXT("\nMuma: needs Heavy Fog") : TEXT("\nMuma: needs Afternoon/Evening departure");
    return Text;
}
