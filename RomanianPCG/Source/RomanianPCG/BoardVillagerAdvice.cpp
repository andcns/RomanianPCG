#include "BoardRunRules.h"
#include "BoardNavigationGraph.h"
#include "BoardObjectiveDirections.h"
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
    // Local inns compare alternatives at the next fork, without disclosing seeded folklore.
    // Forecast and costs remain estimates; the player still makes the route decision.
    if(G.Nodes.IsValidIndex(VillagerNodeID) && G.Nodes[VillagerNodeID].bLocalInn
        && G.Links.IsValidIndex(VillagerNodeID) && G.Links[VillagerNodeID].Num()==1)
    {
        const int32 Fork=G.Links[VillagerNodeID][0].Destination;
        if(G.Links.IsValidIndex(Fork) && G.Links[Fork].Num()>=2)
        {
            // Compare the complete corridor of each branch, stopping at its next
            // decision point. Difficulty does not change how far the road exists.
            const int32 MaxDepth=G.Nodes.Num();
            struct FOption
            {
                int32 First=INDEX_NONE,Time=0,Food=0,Count=0;
                EBoardTerrain FirstTerrain=EBoardTerrain::Rest;
                TArray<EBoardTerrain> Terrains;
                bool bNextFork=false,bFinish=false;
            };
            TArray<FOption> Options;
            for(const auto& Link:G.Links[Fork])
            {
                if(!G.Nodes.IsValidIndex(Link.Destination)) continue;
                FOption Option; Option.First=Link.Destination; Option.FirstTerrain=G.Nodes[Link.Destination].Terrain;
                auto Projection=State;
                int32 Next=Link.Destination;
                TSet<int32> Seen;
                while(G.Nodes.IsValidIndex(Next) && !Seen.Contains(Next) && Option.Count<MaxDepth)
                {
                    Seen.Add(Next);
                    const auto& Node=G.Nodes[Next];
                    const auto Quote=QuoteMove(Projection,S,Node.Terrain);
                    Option.Time+=Quote.TimeCost;
                    Option.Food+=Quote.FoodCost;
                    ++Option.Count;
                    if(Option.Terrains.IsEmpty() || Option.Terrains.Last()!=Node.Terrain)
                        Option.Terrains.Add(Node.Terrain);
                    if(Node.bIsFinish) { Option.bFinish=true; break; }
                    if(!G.Links.IsValidIndex(Next) || G.Links[Next].IsEmpty()) break;
                    if(G.Links[Next].Num()>1) { Option.bNextFork=true; break; }
                    // Approximate ordinary travel only: do not resolve or expose hidden folklore.
                    Projection.Resources.Food=FMath::Max(0,Projection.Resources.Food-Quote.FoodCost);
                    Projection.ElapsedTimeUnits+=Quote.TimeCost;
                    Projection.NodeID=Next;
                    if(Projection.ElapsedTimeUnits>=Projection.CurrentDeadline) break;
                    int32 Choice=INDEX_NONE;
                    int32 Cheapest=MAX_int32;
                    for(const auto& Edge:G.Links[Next])
                        if(G.Nodes.IsValidIndex(Edge.Destination) && !Seen.Contains(Edge.Destination))
                        {
                            const int32 Cost=QuoteMove(Projection,S,G.Nodes[Edge.Destination].Terrain).TimeCost;
                            if(Cost<Cheapest || (Cost==Cheapest && Edge.Destination<Choice))
                            { Cheapest=Cost; Choice=Edge.Destination; }
                        }
                    Next=Choice;
                }
                Options.Add(Option);
            }
            Options.Sort([](const FOption& A,const FOption& B){return A.First<B.First;});
            if(Options.Num()>0)
            {
                Advice.Text=TEXT("");
                // Directions are relative to the finish as seen from this fork.
                // A purchased report keeps its original labels even after travelling.
                TArray<FString> RoadNames;
                for(int32 I=0;I<Options.Num();++I)
                {
                    if(!G.Nodes.IsValidIndex(G.Finish))
                    {
                        RoadNames.Add(FString::Printf(TEXT("Route %d"),I+1));
                        continue;
                    }
                    const FString Bearing=BoardObjectiveDirections::Bearing(
                        G.Nodes[Fork].WorldPosition,G.Nodes[Options[I].First].WorldPosition,
                        G.Nodes[G.Finish].WorldPosition);
                    RoadNames.Add(Bearing==TEXT("Route") ? FString::Printf(TEXT("Route %d"),I+1) : Bearing);
                }
                const TArray<FString> BaseNames=RoadNames;
                for(int32 I=0;I<RoadNames.Num();++I)
                    if(BaseNames.FilterByPredicate([&](const FString& Other){return Other==BaseNames[I];}).Num()>1)
                        RoadNames[I]+=FString::Printf(TEXT(" route %d"),I+1);
                // The handwritten journal font is intentionally text-only. Compare
                // complete corridors in ordinary language, not numeric glyphs.
                int32 MinTime=MAX_int32,MaxTime=0,MinFood=MAX_int32,MaxFood=0;
                for(const FOption& O:Options)
                {
                    MinTime=FMath::Min(MinTime,O.Time); MaxTime=FMath::Max(MaxTime,O.Time);
                    MinFood=FMath::Min(MinFood,O.Food); MaxFood=FMath::Max(MaxFood,O.Food);
                }
                for(int32 I=0;I<Options.Num();++I)
                {
                    const auto& O=Options[I];
                    const FString& Road=RoadNames[I];
                    FString Comparison;
                    if(MinTime!=MaxTime)
                        Comparison=O.Time==MinTime ? TEXT("Quicker") : O.Time==MaxTime ? TEXT("Longer") : TEXT("Moderate journey");
                    if(MinFood!=MaxFood)
                    {
                        const TCHAR* Provisions=O.Food==MinFood ? TEXT("easier on food")
                            : O.Food==MaxFood ? TEXT("uses more food") : TEXT("moderate provisions");
                        if(!Comparison.IsEmpty()) Comparison+=TEXT(", ");
                        Comparison+=Provisions;
                    }
                    if(Comparison.IsEmpty()) Comparison=TEXT("About the same");
                    // Add a route-specific warning from authored terrain only. These
                    // conditional risks do not predict future weather or reveal folklore.
                    FString Caution;
                    if(O.Terrains.Contains(EBoardTerrain::Marshland))
                        Caution=TEXT("Marshland ahead; rain can make the crossing slower and cost more food");
                    else if(O.Terrains.Contains(EBoardTerrain::Forest))
                        Caution=TEXT("Forest ahead; rain or heavy fog can raise the time and food needed");
                    else if(O.Terrains.Contains(EBoardTerrain::MountainPath))
                        Caution=TEXT("Mountain paths ahead; poor weather can make the climb slower and more costly");
                    else if(O.Terrains.Contains(EBoardTerrain::Hills))
                        Caution=TEXT("Hilly ground ahead; rain or fog can increase the journey's cost");
                    else if(O.Terrains.Contains(EBoardTerrain::FarmFields))
                        Caution=TEXT("Mostly fields ahead; rainy afternoons can still demand extra time and food");
                    else
                        Caution=TEXT("Rest stops ahead; these do not consume travel food");
                    FString Label(Road);
                    Label.RemoveFromStart(TEXT("the "));
                    if(!Label.IsEmpty()) Label[0]=FChar::ToUpper(Label[0]);
                    // Keep the journal as short, route-specific weather/terrain field notes.
                    // The spoken innkeeper report below retains its full comparison.
                    const TCHAR* JournalTip=O.Terrains.Contains(EBoardTerrain::Marshland)
                        ? TEXT("rain slows marsh crossings")
                        : O.Terrains.Contains(EBoardTerrain::Forest)
                        ? TEXT("rain or fog raises forest costs")
                        : O.Terrains.Contains(EBoardTerrain::MountainPath)
                        ? TEXT("poor weather slows mountain paths")
                        : O.Terrains.Contains(EBoardTerrain::Hills)
                        ? TEXT("rain or fog raises hill costs")
                        : O.Terrains.Contains(EBoardTerrain::FarmFields)
                        ? TEXT("rainy afternoons need extra time and food")
                        : TEXT("rest stops cost no travel food");
                    if(!Advice.JournalText.IsEmpty()) Advice.JournalText+=TEXT("\n\n");
                    Advice.JournalText+=FString::Printf(TEXT("%s %s"),*Label,JournalTip);
                    FString SpokenRoad(Road);
                    if(!SpokenRoad.IsEmpty()) SpokenRoad[0]=FChar::ToUpper(SpokenRoad[0]);
                    if(!Comparison.IsEmpty()) Comparison[0]=FChar::ToLower(Comparison[0]);
                    if(!Caution.IsEmpty()) Caution[0]=FChar::ToLower(Caution[0]);
                    Advice.Text+=FString::Printf(TEXT("%s through %s looks %s, but %s. "),*SpokenRoad,VillagerAdviceTerrain(O.FirstTerrain),*Comparison,*Caution);
                }
                Advice.Text.TrimEndInline();
                return Advice;
            }
        }
    }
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
            ProjectMove(Next,S,N,true);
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
        Advice.Text=Advice.bSearchComplete ? TEXT("Nothing too troublesome that I know of just ahead. Still, keep an eye on the weather.")
            : TEXT("Wish I knew those roads better. Ask the next person you meet, they'll know more than me.");
        return Advice;
    }
    EBoardItem Item=EBoardItem::None;
    const TCHAR* Gear=TEXT("");
    if(Advice.Weather==EBoardWeather::Rain && (Advice.Terrain==EBoardTerrain::Forest || Advice.Terrain==EBoardTerrain::Marshland))
    {
        Advice.Text=FString::Printf(TEXT("Looks like rain might find you near the %s. Mud makes a mess of those paths."),VillagerAdviceTerrain(Advice.Terrain));
        Item=EBoardItem::Boots; Gear=TEXT("Boots");
    }
    else if(Advice.Weather==EBoardWeather::HeavyFog)
    {
        Advice.Text=FString::Printf(TEXT("The fog's been thick around the %s lately. Easy to lose your bearings."),VillagerAdviceTerrain(Advice.Terrain));
        Item=EBoardItem::Lantern; Gear=TEXT("Lantern");
    }
    else
    {
        Advice.Text=FString::Printf(TEXT("You'll be passing through %s before long."),VillagerAdviceTerrain(Advice.Terrain));
        if(Advice.Terrain==EBoardTerrain::FarmFields || Advice.Terrain==EBoardTerrain::Hills || Advice.Terrain==EBoardTerrain::Marshland)
        { Item=EBoardItem::Staff; Gear=TEXT("Shepherd's Staff"); }
    }
    if(Item!=EBoardItem::None)
        Advice.Text+=Advice.Quote.EquippedItemsSnapshot.Contains(Item)
            ? (Item==EBoardItem::Boots ? FString::Printf(TEXT(" I'd keep those %s handy if I were you."),Gear) : FString::Printf(TEXT(" I'd keep that %s handy if I were you."),Gear))
            : FString::Printf(TEXT(" You'd do well to wear %s%s before setting off."),Item==EBoardItem::Boots ? TEXT("") : TEXT("a "),Gear);
    else Advice.Text+=TEXT(" Best not to rush that stretch.");
    return Advice;
}
