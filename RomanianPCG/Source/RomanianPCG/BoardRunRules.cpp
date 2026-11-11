#include "BoardRunRules.h"

#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "Math/RandomStream.h"

int32 FBoardPhaseCosts::At(int32 Phase) const
{
    switch (Phase) { case 0: return Morning; case 1: return Noon; case 2: return Afternoon; default: return Evening; }
}

int32 FBoardTerrainCosts::At(EBoardWeather Weather, int32 Phase) const
{
    return (Weather == EBoardWeather::Rain ? Rain : Weather == EBoardWeather::HeavyFog ? HeavyFog : Clear).At(Phase);
}

int32 FBoardRunRules::DeriveSeed(int32 Seed, uint32 Domain, int32 Identity)
{
    // Seed-domain revision remains 1; changing clock/budget rules does not reroll biome identities.
    uint32 X = static_cast<uint32>(Seed) ^ Domain ^ (static_cast<uint32>(Identity) * 0x9e3779b9u) ^ 1u;
    X ^= X >> 16; X *= 0x7feb352du;
    X ^= X >> 15; X *= 0x846ca68bu;
    X ^= X >> 16;
    return static_cast<int32>(X & 0x7fffffffu);
}

int32 FBoardRunRules::EncounterSeed(int32 Seed, int32 NodeID)
{
    return DeriveSeed(Seed, 0x42494f4du, NodeID);
}

bool FBoardRunRules::Validate(const UBoardNavigationSettings& S, FString& Error)
{
    const auto Fail = [&Error](const TCHAR* Text) { Error = Text; return false; };
    if (S.TurnsPerDay != PhasesPerDay || S.MinimumJourneyDays < 1
        || S.EasyMaximumDays < S.MinimumJourneyDays || S.MediumMaximumDays <= S.EasyMaximumDays
        || S.HardMaximumDays <= S.MediumMaximumDays || S.HardMaximumDays > 30
        || S.BudgetLeewayMoves < 0 || S.BudgetLeewayMoves > 4)
        return Fail(TEXT("Use four phases/day, ordered difficulty day bands (max 30 days), and 0..4 leeway moves."));
    if (S.StartingFood<0 || S.TravelFoodGain<0 || S.RumorFoodPrice<0
        || S.TravelFoodGainChance<0 || S.TravelFoodGainChance>100 || S.PaidRumorChance<0 || S.PaidRumorChance>100)
        return Fail(TEXT("Food values cannot be negative; food/rumour chances must be 0..100."));
    for (const auto& O:S.NodeTypeOverrides)
        if(O.FoodGain < -1 || O.RumorFoodPrice < -1
            || (O.FoodGain>0 && O.NodeType!=EBoardNodeType::Travel)
            || (O.RumorFoodPrice>0 && O.NodeType!=EBoardNodeType::Rumor))
            return Fail(TEXT("Node economy overrides require non-negative values (or -1 for automatic), Travel rewards and Rumor prices."));
    if (S.TerrainCosts.Num() != 6)
        return Fail(TEXT("Author exactly one cost row for each of the six terrains."));
    const FBoardTerrainCosts* Rows[6] = {};
    for (const auto& Row : S.TerrainCosts)
    {
        const int32 Index = static_cast<int32>(Row.Terrain);
        if (Index < 0 || Index >= 6 || Rows[Index]) return Fail(TEXT("Duplicate or invalid terrain cost row."));
        Rows[Index] = &Row;
    }
    for (int32 Weather = 0; Weather < 3; ++Weather)
    for (int32 Phase = 0; Phase < PhasesPerDay; ++Phase)
    {
        int32 Previous = 0;
        for (int32 Terrain = 0; Terrain < 6; ++Terrain)
        {
            const int32 Cost = Rows[Terrain]->At(static_cast<EBoardWeather>(Weather), Phase);
            if (Cost <= Previous || Cost > 1024 || (Terrain == 0 && Cost != 1))
                return Fail(TEXT("Every condition must cost Rest=1 < Fields < Hills < Mountain < Marsh < Forest (max 1024)."));
            if (Terrain > 0 && Weather > 0 && Cost <= Rows[Terrain]->Clear.At(Phase))
                return Fail(TEXT("Clear must be strictly cheaper than Rain and Heavy Fog on every non-Rest terrain."));
            Previous = Cost;
        }
    }
    // Preserve the authored non-linear examples as an explicit tuning contract.
    for (int32 Weather = 0; Weather < 3; ++Weather)
    for (int32 Phase = 0; Phase < PhasesPerDay; ++Phase)
    {
        if ((Weather != 1 || Phase != 2) && Rows[1]->At(static_cast<EBoardWeather>(Weather), Phase) >= Rows[1]->Rain.Afternoon)
            return Fail(TEXT("Fields must peak uniquely on rainy afternoons."));
        if ((Weather != 2 || Phase != 3) && Rows[2]->At(static_cast<EBoardWeather>(Weather), Phase) >= Rows[2]->HeavyFog.Evening)
            return Fail(TEXT("Hills must peak uniquely on heavy-fog evenings."));
    }
    for (const TArray<float>* Weights : {&S.EarlyTerrainWeights, &S.LateTerrainWeights})
    {
        if (Weights->Num() != 6) return Fail(TEXT("Terrain weight arrays must contain six entries."));
        for (float Weight : *Weights)
            if (!FMath::IsFinite(Weight) || Weight < 0 || Weight > 10000)
                return Fail(TEXT("Terrain weights must be finite and in 0..10000."));
    }
    bool Bands[3] = {};
    for (const auto& Cluster : S.WeatherClusters)
    {
        if (Cluster.DifficultyBand < 0 || Cluster.DifficultyBand > 2 || Cluster.Days.Num() != 5)
            return Fail(TEXT("Weather clusters need band 0..2 and exactly five days."));
        for (auto Weather : Cluster.Days)
            if (static_cast<uint8>(Weather) > 2) return Fail(TEXT("Unknown weather in cluster."));
        Bands[Cluster.DifficultyBand] = true;
    }
    if (!Bands[0] || !Bands[1] || !Bands[2]) return Fail(TEXT("Author at least one weather cluster in each difficulty band."));
    Error.Reset();
    return true;
}

bool FBoardRunRules::AssignNodes(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& S, int32 Seed, int32 TerrainAttempt)
{
    const int32 Count = Graph.Nodes.Num();
    if (!Graph.Nodes.IsValidIndex(Graph.Start) || !Graph.Nodes.IsValidIndex(Graph.Finish) || Graph.Links.Num() != Count)
        return false;
    TArray<TArray<int32>> Reverse;
    Reverse.SetNum(Count);
    for (int32 From = 0; From < Count; ++From)
        for (const auto& Link : Graph.Links[From])
        {
            if (!Graph.Nodes.IsValidIndex(Link.Destination)) return false;
            Reverse[Link.Destination].Add(From);
        }
    TArray<int32> FromStart, ToFinish, Queue;
    FromStart.Init(INDEX_NONE, Count); ToFinish.Init(INDEX_NONE, Count);
    TArray<int32> InDegree;
    for (const auto& Incoming : Reverse) InDegree.Add(Incoming.Num());
    for (int32 ID=0;ID<Count;++ID) if (InDegree[ID]==0) Queue.Add(ID);
    FromStart[Graph.Start] = 0;
    for (int32 I = 0; I < Queue.Num(); ++I)
        for (const auto& Link : Graph.Links[Queue[I]])
        {
            if (FromStart[Queue[I]] >= 0)
                FromStart[Link.Destination] = FMath::Max(FromStart[Link.Destination],FromStart[Queue[I]]+1);
            if (--InDegree[Link.Destination] == 0) Queue.Add(Link.Destination);
        }
    if (Queue.Num()!=Count) return false; // Invalid cycle, rather than partial content assignment.
    ToFinish[Graph.Finish] = 0;
    for (int32 I = Queue.Num()-1; I >= 0; --I)
        for (const auto& Link : Graph.Links[Queue[I]])
            if (ToFinish[Link.Destination] >= 0)
                ToFinish[Queue[I]]=FMath::Max(ToFinish[Queue[I]],ToFinish[Link.Destination]+1);

    for (FBoardNavigationNode& Node : Graph.Nodes)
    {
        const int32 ID = Node.NodeID;
        if (!FromStart.IsValidIndex(ID) || FromStart[ID] < 0 || ToFinish[ID] < 0) return false;
        Node.RouteProgress = static_cast<float>(FromStart[ID]) / FMath::Max(1, FromStart[ID] + ToFinish[ID]);
        Node.NodeType = EBoardNodeType::Travel;
        Node.Terrain = EBoardTerrain::Rest;
        if (ID == Graph.Start || ID == Graph.Finish) continue;
        const float P = Node.RouteProgress;
        const float Travel = FMath::Lerp(static_cast<float>(FMath::Clamp(S.TravelNodeWeight,0,100)),
            static_cast<float>(FMath::Clamp(S.LateTravelNodeWeight,0,100)), P);
        const float Rumor = FMath::Lerp(static_cast<float>(FMath::Clamp(S.RumorNodeWeight,0,100)),
            static_cast<float>(FMath::Clamp(S.LateRumorNodeWeight,0,100)), P);
        const float Encounter = S.bEnableGraveyardEncounter ? FMath::Lerp(
            static_cast<float>(FMath::Clamp(S.EncounterNodeWeight,0,100)),
            static_cast<float>(FMath::Clamp(S.LateEncounterNodeWeight,0,100)), P) : 0;
        FRandomStream TypeRandom(DeriveSeed(Seed,0x4e4f4445u,ID));
        const float Total = Travel + Rumor + Encounter;
        const float Roll = TypeRandom.FRand() * Total;
        if (Total > 0 && Roll >= Travel)
            Node.NodeType = Roll < Travel + Rumor ? EBoardNodeType::Rumor : EBoardNodeType::Graveyard;
        for (const auto& Override : S.NodeTypeOverrides)
            if (Override.BoardSeed == Seed && Override.NodeID == ID
                && (Override.NodeType != EBoardNodeType::Graveyard || S.bEnableGraveyardEncounter))
                Node.NodeType = Override.NodeType;

        float Weights[6], Sum = 0;
        for (int32 T = 0; T < 6; ++T)
        {
            Weights[T] = (T == 0 && Node.NodeType != EBoardNodeType::Travel) ? 0 :
                FMath::Lerp(S.EarlyTerrainWeights[T], S.LateTerrainWeights[T], P);
            Sum += Weights[T];
        }
        const int32 TerrainSeed = TerrainAttempt > 0 && TerrainAttempt < BudgetAssignmentAttempts
            ? DeriveSeed(Seed,0x42554447u,TerrainAttempt) : Seed;
        FRandomStream TerrainRandom(DeriveSeed(TerrainSeed,0x54455252u,ID));
        float Remaining = TerrainRandom.FRand() * Sum;
        Node.Terrain = EBoardTerrain::FarmFields;
        for (int32 T = 0; T < 6 && Sum > 0; ++T)
        {
            if (Remaining < Weights[T]) { Node.Terrain = static_cast<EBoardTerrain>(T); break; }
            Remaining -= Weights[T];
        }
    }
    if (TerrainAttempt == BudgetAssignmentAttempts+1)
    {
        // A moderate authored fallback also handles assignments too trivial for three days.
        for(auto& Node:Graph.Nodes)
            Node.Terrain=Node.NodeID==Graph.Start || Node.bIsFinish ? EBoardTerrain::Rest : EBoardTerrain::Hills;
    }
    else if (TerrainAttempt == BudgetAssignmentAttempts)
    {
        // Bounded authored fallback: preserve every edge and node type, reserve a simple
        // field route with Rest stops only on existing Travel nodes. Re-certify it below.
        TArray<int32> Parents, Pending{Graph.Start};
        Parents.Init(INDEX_NONE,Count); Parents[Graph.Start]=Graph.Start;
        for (int32 I=0;I<Pending.Num();++I)
        {
            TArray<int32> NextIDs;
            for (const auto& Link:Graph.Links[Pending[I]]) NextIDs.Add(Link.Destination);
            NextIDs.Sort();
            for(int32 Next:NextIDs) if(Parents[Next]==INDEX_NONE)
            { Parents[Next]=Pending[I]; Pending.Add(Next); }
        }
        TArray<int32> SafeRoute;
        for(int32 ID=Graph.Finish;ID!=Graph.Start;ID=Parents[ID])
        {
            if(ID==INDEX_NONE) return false;
            SafeRoute.Insert(ID,0);
        }
        for(int32 I=0;I<SafeRoute.Num();++I)
        {
            auto& Node=Graph.Nodes[SafeRoute[I]];
            const bool Rest=Node.bIsFinish || (Node.NodeType==EBoardNodeType::Travel
                && ((I+1)%4==0 || Node.Terrain==EBoardTerrain::Rest));
            Node.Terrain=Rest ? EBoardTerrain::Rest : EBoardTerrain::FarmFields;
        }
    }
    // Independent node economy streams; neither consumes layout, type or terrain randomness.
    for(auto& Node:Graph.Nodes)
    {
        Node.FoodGain=0; Node.RumorFoodPrice=0;
        if(Node.NodeID==Graph.Start || Node.bIsFinish) continue;
        FRandomStream FarmRandom(DeriveSeed(Seed,0x464f4f44u,Node.NodeID));
        FRandomStream RumorRandom(DeriveSeed(Seed,0x52554d52u,Node.NodeID));
        if(Node.NodeType==EBoardNodeType::Travel && Node.Terrain==EBoardTerrain::FarmFields
            && FarmRandom.RandHelper(100)<S.TravelFoodGainChance) Node.FoodGain=S.TravelFoodGain;
        if(Node.NodeType==EBoardNodeType::Rumor && RumorRandom.RandHelper(100)<S.PaidRumorChance)
            Node.RumorFoodPrice=S.RumorFoodPrice;
        for(const auto& O:S.NodeTypeOverrides)
            if(O.BoardSeed==Seed && O.NodeID==Node.NodeID)
            {
                if(Node.NodeType==EBoardNodeType::Travel && O.FoodGain>=0) Node.FoodGain=O.FoodGain;
                if(Node.NodeType==EBoardNodeType::Rumor && O.RumorFoodPrice>=0) Node.RumorFoodPrice=O.RumorFoodPrice;
            }
    }
    return true;
}

void FBoardRunRules::Initialize(FBoardRunState& State, const UBoardNavigationSettings& S, int32 Seed, int32 Start)
{
    State = {};
    State.RulesVersion = Version; State.Seed = Seed; State.NodeID = Start;
    // This is the certification horizon. PrepareBoard replaces it with a tight deadline.
    State.BudgetTimeUnits = S.HardMaximumDays * TimeUnitsPerDay;
    State.Resources = {FMath::Max(0,S.StartingBani), FMath::Max(0,S.StartingFood)};
    State.ArrivedNodeIDs.Add(Start);
    // Include the boundary day so exact-budget arrivals have a defined conditions record.
    for (int32 Day = 0; Day <= S.HardMaximumDays; Day += 5)
    {
        const int32 Band = FMath::Min(2, Day / 5);
        TArray<const FBoardWeatherCluster*> Candidates;
        for (const auto& Cluster : S.WeatherClusters)
            if (Cluster.DifficultyBand == Band) Candidates.Add(&Cluster);
        FRandomStream Random(DeriveSeed(Seed,0x57454154u,Day / 5));
        State.DailyWeather.Append(Candidates[Random.RandHelper(Candidates.Num())]->Days);
    }
}

bool FBoardRunRules::FindCheapestRoute(const FBoardNavigationGraph& Graph, const UBoardNavigationSettings& S,
    const FBoardRunState& Initial, TArray<int32>& Route, int32& Cost, FString& Error)
{
    Route.Reset(); Cost=MAX_int32;
    if (!Graph.Nodes.IsValidIndex(Graph.Start) || !Graph.Nodes.IsValidIndex(Graph.Finish)
        || Graph.Links.Num()!=Graph.Nodes.Num() || Graph.Nodes.Num()>512)
    { Error=TEXT("Invalid or oversized certification graph."); return false; }
    int32 States=0;
    bool Exceeded=false;
    TArray<int32> Path;
    TFunction<void(int32,const FBoardRunState&)> Visit;
    Visit=[&](int32 ID,const FBoardRunState& Current)
    {
        if(++States>100000 || Path.Num()>Graph.Nodes.Num()) { Exceeded=true; return; }
        if(ID==Graph.Finish)
        {
            if(Current.Status==EBoardRunStatus::Succeeded &&
                (Current.ElapsedTimeUnits<Cost || (Current.ElapsedTimeUnits==Cost && Path.Num()<Route.Num())))
            { Cost=Current.ElapsedTimeUnits; Route=Path; }
            return;
        }
        if(Current.Status!=EBoardRunStatus::InProgress || Current.ElapsedTimeUnits>=Cost || Exceeded) return;
        TArray<int32> NextIDs;
        for(const auto& Link:Graph.Links[ID]) NextIDs.Add(Link.Destination);
        NextIDs.Sort(); // Canonical tie order, independent of link-array ordering.
        for(int32 NextID:NextIDs)
        {
            if(!Graph.Nodes.IsValidIndex(NextID)) { Exceeded=true; return; }
            const auto& Node=Graph.Nodes[NextID];
            FBoardRunState Next=Current;
            Arrive(Next,S,Node,Quote(Current,S,Node.Terrain));
            if(Next.Status==EBoardRunStatus::Expired) continue;
            Path.Add(NextID); Visit(NextID,Next); Path.Pop(EAllowShrinking::No);
        }
    };
    Visit(Graph.Start,Initial);
    if(Exceeded) { Error=TEXT("Route certification exceeded its bounded search; board was rejected."); return false; }
    if(Route.IsEmpty()) { Error=TEXT("No route can finish within the maximum journey horizon."); return false; }
    Error.Reset(); return true;
}

bool FBoardRunRules::PrepareBoard(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& S,
    int32 Seed, FBoardRunState& State, FString& Error)
{
    if(!Validate(S,Error)) return false;
    FBoardRunState Initial;
    Initialize(Initial,S,Seed,Graph.Start);
    for(int32 Attempt=0;Attempt<=BudgetAssignmentAttempts+1;++Attempt)
    {
        if(!AssignNodes(Graph,S,Seed,Attempt)) { Error=TEXT("Invalid forward graph during board certification."); return false; }
        TArray<int32> Route; int32 Cost;
        if(!FindCheapestRoute(Graph,S,Initial,Route,Cost,Error))
        {
            if(Error.StartsWith(TEXT("Route certification exceeded"))) return false;
            continue;
        }
        const int32 AverageMove=FMath::DivideAndRoundUp(Cost,Route.Num());
        const int32 Budget=Cost+S.BudgetLeewayMoves*AverageMove;
        if(Budget<S.MinimumJourneyDays*TimeUnitsPerDay || Budget>S.HardMaximumDays*TimeUnitsPerDay) continue;
        State=Initial;
        State.BudgetTimeUnits=Budget;
        State.OptimalRouteCost=Cost;
        State.LeewayTimeUnits=Budget-Cost;
        State.TerrainAssignmentAttempt=Attempt;
        State.CertifiedRoute=MoveTemp(Route);
        State.Difficulty=Budget<=S.EasyMaximumDays*TimeUnitsPerDay ? EBoardDifficulty::Easy :
            Budget<=S.MediumMaximumDays*TimeUnitsPerDay ? EBoardDifficulty::Medium : EBoardDifficulty::Hard;
        Error.Reset(); return true;
    }
    Error=TEXT("No solvable assignment with the requested leeway fits the authored difficulty bands; board rejected.");
    return false;
}

FBoardTravelTurn FBoardRunRules::GetTurn(const FBoardRunState& State)
{
    FBoardTravelTurn Turn;
    Turn.MovesCompleted = State.MovesCompleted;
    Turn.ElapsedTimeUnits = State.ElapsedTimeUnits;
    Turn.ElapsedPhases = State.ElapsedTimeUnits / TimeUnitsPerPhase;
    Turn.TravelDay = State.ElapsedTimeUnits / TimeUnitsPerDay + 1;
    Turn.TurnOfDay = Turn.ElapsedPhases % PhasesPerDay + 1;
    Turn.Phase = static_cast<EBoardTimePhase>(Turn.TurnOfDay - 1);
    Turn.TimeUnitsRemaining = FMath::Max(0, State.BudgetTimeUnits - State.ElapsedTimeUnits);
    Turn.TotalPhasesRemaining = FMath::DivideAndRoundUp(Turn.TimeUnitsRemaining,TimeUnitsPerPhase);
    Turn.DaysRemaining = FMath::DivideAndRoundUp(Turn.TimeUnitsRemaining,TimeUnitsPerDay);
    Turn.TurnsRemaining = FMath::DivideAndRoundUp(FMath::Min(Turn.TimeUnitsRemaining,
        TimeUnitsPerDay-State.ElapsedTimeUnits%TimeUnitsPerDay),TimeUnitsPerPhase);
    Turn.TimeUnitsUntilNextPhase=FMath::Min(Turn.TimeUnitsRemaining,TimeUnitsPerPhase-State.ElapsedTimeUnits%TimeUnitsPerPhase);
    const int32 Day = State.ElapsedTimeUnits / TimeUnitsPerDay;
    Turn.Weather = State.DailyWeather.IsValidIndex(Day) ? State.DailyWeather[Day] : EBoardWeather::Clear;
    return Turn;
}

int32 FBoardRunRules::Quote(const FBoardRunState& State, const UBoardNavigationSettings& S, EBoardTerrain Terrain)
{
    return QuoteMove(State,S,Terrain).TimeCost;
}

FBoardMoveQuote FBoardRunRules::QuoteMove(const FBoardRunState& State, const UBoardNavigationSettings& S, EBoardTerrain Terrain)
{
    FBoardMoveQuote Result;
    const auto* Row = S.TerrainCosts.FindByPredicate([Terrain](const auto& R) { return R.Terrain == Terrain; });
    if (!Row) return Result;
    const auto Turn = GetTurn(State);
    Result.BaseTimeCost=Row->At(Turn.Weather,static_cast<int32>(Turn.Phase));
    const bool Hungry=State.Resources.Food==0;
    Result.TimeCost=Result.BaseTimeCost*(Hungry ? 2 : 1);
    Result.FoodCost=Hungry ? 0 : Result.BaseTimeCost*FoodPerBaseTimeUnit;
    return Result;
}

int32 FBoardRunRules::QuoteNodeTime(const FBoardRunState& State, const UBoardNavigationSettings& S, const FBoardNavigationNode& Node)
{
    const auto Move=QuoteMove(State,S,Node.Terrain);
    const int32 FoodAfterTravel=FMath::Max(0,State.Resources.Food-Move.FoodCost);
    const bool FailedTrade=Node.NodeType==EBoardNodeType::Rumor && FoodAfterTravel<Node.RumorFoodPrice;
    return Move.TimeCost+(FailedTrade ? 1 : 0);
}

void FBoardRunRules::Arrive(FBoardRunState& State, const UBoardNavigationSettings& S,
    const FBoardNavigationNode& Node, int32 Cost, int32 CommittedFoodCost)
{
    if (State.Status != EBoardRunStatus::InProgress || Cost <= 0 || State.ArrivedNodeIDs.Contains(Node.NodeID)) return;
    const int32 FoodCost=CommittedFoodCost>=0 ? CommittedFoodCost : QuoteMove(State,S,Node.Terrain).FoodCost;
    const int32 Remaining = FMath::Max(0, State.BudgetTimeUnits - State.ElapsedTimeUnits);
    State.ElapsedTimeUnits += FMath::Min(Cost,Remaining);
    State.NodeID = Node.NodeID;
    ++State.MovesCompleted;
    State.ArrivedNodeIDs.Add(Node.NodeID);
    State.Resources.Food = FMath::Max(0,State.Resources.Food-FoodCost);
    if (Cost > Remaining || (!Node.bIsFinish && Cost == Remaining)) State.Status = EBoardRunStatus::Expired;
    else if (Node.bIsFinish) State.Status = EBoardRunStatus::Succeeded;
    if(State.Status!=EBoardRunStatus::InProgress) return;
    if(Node.NodeType==EBoardNodeType::Travel)
        State.Resources.Food=static_cast<int32>(FMath::Min<int64>(MAX_int32,static_cast<int64>(State.Resources.Food)+FMath::Max(0,Node.FoodGain)));
    else if(Node.NodeType==EBoardNodeType::Rumor)
    {
        State.LastRumorResult={}; State.LastRumorResult.NodeID=Node.NodeID;
        if(State.Resources.Food>=Node.RumorFoodPrice)
        {
            State.Resources.Food-=Node.RumorFoodPrice;
            State.LastRumorResult.FoodSpent=Node.RumorFoodPrice;
            State.LastRumorResult.bInformationGained=true;
            State.KnownRumorNodeIDs.AddUnique(Node.NodeID);
        }
        else
        {
            // A failed information exchange always costs exactly one, independent of hunger/weather.
            ++State.ElapsedTimeUnits;
            State.LastRumorResult.TimeSpent=1;
            if(State.ElapsedTimeUnits>=State.BudgetTimeUnits) State.Status=EBoardRunStatus::Expired;
        }
    }
}
