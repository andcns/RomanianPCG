#include "BoardRunRules.h"
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"

namespace
{
const TCHAR* VillagerAdviceTerrain(EBoardTerrain Terrain)
{
    const TCHAR* AdviceTerrainNames[]={TEXT("Rest stop"),TEXT("Farm Fields"),TEXT("Hills"),TEXT("Mountain Path"),TEXT("Marshland"),TEXT("Forest")};
    return AdviceTerrainNames[FMath::Clamp(static_cast<int32>(Terrain),0,5)];
}

}

FBoardVillagerAdvice FBoardRunRules::BuildVillagerAdvice(const FBoardNavigationGraph& G,
    const UBoardNavigationSettings& S,const FBoardRunState& State,int32 VillagerNodeID)
{
    FBoardVillagerAdvice Advice; Advice.NodeID=VillagerNodeID; Advice.Seed=State.Seed;
    Advice.PurchaseElapsedTime=State.ElapsedTimeUnits; Advice.FoodAfterPayment=State.Resources.Food;
    Advice.Lookahead=FMath::Clamp(S.PaidVillagerLookahead,1,6);
    int32 Examined=0; TArray<int32> Path;
    TFunction<void(const FBoardRunState&,bool)> Search;
    Search=[&](const FBoardRunState& Current,bool IncludesRetreat)
    {
        if(++Examined>4096) { Advice.bSearchComplete=false; return; }
        if(Path.Num()>=Advice.Lookahead || Current.Status!=EBoardRunStatus::InProgress
            || !G.Links.IsValidIndex(Current.NodeID) || Current.PendingRumorNodeID!=INDEX_NONE
            || Current.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending) return;
        if(!Current.DailyWeather.IsValidIndex(Current.ElapsedTimeUnits/TimeUnitsPerDay))
        { Advice.bSearchComplete=false; return; } // Never invent weather outside the recorded forecast.
        TArray<int32> IDs;
        for(const auto& L:G.Links[Current.NodeID])
            if(G.Nodes.IsValidIndex(L.Destination) && L.Destination!=Current.NodeID) IDs.AddUnique(L.Destination);
        IDs.Sort();
        for(int32 ID:IDs)
        {
            if(Examined>4096) break;
            const bool Revisit=Current.ArrivedNodeIDs.Contains(ID);
            if(Revisit && !Current.FolkloreHistory.ContainsByPredicate([&](const auto& R)
                {return R.NodeID==ID && R.RetreatNodeID==Current.NodeID;})) continue;
            const auto& N=G.Nodes[ID]; const auto Turn=GetTurn(Current); const auto Q=QuoteMove(Current,S,N.Terrain);
            if(Q.TimeCost<=0) continue;
            Path.Add(ID);
            if(N.Terrain!=EBoardTerrain::Rest && !N.bIsFinish)
            {
                const auto* Row=S.TerrainCosts.FindByPredicate([&](const auto& R){return R.Terrain==N.Terrain;});
                const int32 Extra=Row ? FMath::Max(0,Q.AuthoredBaseTimeCost-Row->At(EBoardWeather::Clear,static_cast<int32>(Turn.Phase))) : 0;
                // Prefer a real weather premium, then the greatest actual movement time.
                // Sorted Gameplay NodeIDs and shortest equal-cost route make ties deterministic.
                const bool SameWeatherClass=(Extra>0)==(Advice.WeatherExtraTime>0);
                const bool Better=Advice.TargetNodeID==INDEX_NONE || (Extra>0 && Advice.WeatherExtraTime==0)
                    || (SameWeatherClass && (Q.TimeCost>Advice.Quote.TimeCost
                        || (Q.TimeCost==Advice.Quote.TimeCost && (Extra>Advice.WeatherExtraTime
                            || (Extra==Advice.WeatherExtraTime && (Q.FoodCost>Advice.Quote.FoodCost
                                || (Q.FoodCost==Advice.Quote.FoodCost && Path.Num()<Advice.RouteNodeIDs.Num())))))));
                if(Better)
                {
                    Advice.TargetNodeID=ID; Advice.RouteNodeIDs=Path;
                    Advice.Terrain=N.Terrain; Advice.Weather=Turn.Weather; Advice.Phase=Turn.Phase;
                    Advice.DepartureDay=Turn.TravelDay; Advice.Quote=Q; Advice.WeatherExtraTime=Extra;
                    Advice.bIncludesRetreat=IncludesRetreat;
                }
            }
            auto Next=Current;
            FBoardMovementRecord D; D.Origin=Current.NodeID; D.Destination=ID; D.Terrain=N.Terrain;
            D.Weather=Turn.Weather; D.Phase=Turn.Phase; D.EquippedItemsSnapshot=Q.EquippedItemsSnapshot;
            Arrive(Next,S,N,Q.TimeCost,Q.FoodCost,true);
            ResolveFolklore(Next,S,N,D);
            const bool Retreated=Next.NodeID!=ID;
            if(Next.PendingRumorNodeID!=INDEX_NONE) ResolveRumor(Next,false);
            Search(Next,IncludesRetreat || Retreated);
            Path.Pop(EAllowShrinking::No);
        }
    };
    if(G.Nodes.IsValidIndex(State.NodeID) && State.NodeID==VillagerNodeID)
    {
        auto Initial=State; Initial.PaidVillagerAdvice.Reset(); Search(Initial,false);
    }
    if(Advice.TargetNodeID==INDEX_NONE)
    {
        Advice.Text=Advice.bSearchComplete ? TEXT("There is no ordinary travel to warn about nearby.")
            : TEXT("I have no reliable travel tip for the road ahead.");
        return Advice;
    }
    EBoardItem Item=EBoardItem::None;
    const TCHAR* Gear=TEXT("");
    if(Advice.Weather==EBoardWeather::Rain && (Advice.Terrain==EBoardTerrain::Forest || Advice.Terrain==EBoardTerrain::Marshland))
    {
        Advice.Text=FString::Printf(TEXT("Rain may catch you at a %s stop ahead."),VillagerAdviceTerrain(Advice.Terrain));
        Item=EBoardItem::Boots; Gear=TEXT("Boots");
    }
    else if(Advice.Weather==EBoardWeather::HeavyFog)
    {
        Advice.Text=FString::Printf(TEXT("Heavy Fog may catch you at a %s stop ahead."),VillagerAdviceTerrain(Advice.Terrain));
        Item=EBoardItem::Lantern; Gear=TEXT("Lantern");
    }
    else
    {
        Advice.Text=FString::Printf(TEXT("One of the stops ahead is %s."),VillagerAdviceTerrain(Advice.Terrain));
        if(Advice.Terrain==EBoardTerrain::FarmFields || Advice.Terrain==EBoardTerrain::Hills || Advice.Terrain==EBoardTerrain::Marshland)
        { Item=EBoardItem::Staff; Gear=TEXT("Shepherd's Staff"); }
    }
    if(Item!=EBoardItem::None)
        Advice.Text+=Advice.Quote.EquippedItemsSnapshot.Contains(Item)
            ? FString::Printf(TEXT(" Keep %s equipped to shorten that journey."),Gear)
            : FString::Printf(TEXT(" Equip %s%s to shorten that journey."),Item==EBoardItem::Boots ? TEXT("") : TEXT("a "),Gear);
    else Advice.Text+=TEXT(" Allow extra time for that journey.");
    return Advice;
}
