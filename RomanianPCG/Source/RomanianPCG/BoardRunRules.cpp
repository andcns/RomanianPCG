#include "BoardRunRules.h"

#include "BoardNavigationGraph.h"
#include "BoardEnvironmentTags.h"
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
    if(S.bArcadePacing || S.bArcadeWeather)
    {
        for(const auto* Weights:{&S.ArcadeEarlyTerrain,&S.ArcadeMiddleTerrain,&S.ArcadeLateTerrain})
        {
            float Sum=0; if(Weights->Num()!=6) {Error=TEXT("Arcade terrain needs six weights per stage.");return false;}
            for(float W:*Weights){if(!FMath::IsFinite(W) || W<0) {Error=TEXT("Invalid arcade terrain weight.");return false;} Sum+=W;}
            if(Sum<=0) {Error=TEXT("Empty arcade terrain weights.");return false;}
        }
        for(const auto* Rows:{&S.ArcadeNodeWeights,&S.ArcadeWeatherWeights})
        {
            if(Rows->Num()!=3) {Error=TEXT("Arcade distributions need three stages.");return false;}
            for(const auto& W:*Rows) if(W.ContainsNaN() || W.X<0 || W.Y<0 || W.Z<0 || W.X+W.Y+W.Z<=0)
                {Error=TEXT("Invalid arcade distribution.");return false;}
        }
        TMap<int32,int32> Overrides;
        for(const auto& O:S.NodeTypeOverrides) if(O.NodeType==EBoardNodeType::Graveyard && ++Overrides.FindOrAdd(O.BoardSeed)>2)
            {Error=TEXT("More than two authored Graveyard nodes for one seed.");return false;}
    }
    if(S.bArcadeWeather && S.TutorialSeed>=0)
    {
        bool Seen[3]={};
        for(const auto& Track:S.TutorialWeatherTracks)
        {
            const int32 Band=Track.DifficultyBand;
            if(Band<0 || Band>2 || Seen[Band] || Track.Days.Num()<=S.HardMaximumDays)
                {Error=TEXT("Tutorial preset needs one complete weather track per board stage.");return false;}
            Seen[Band]=true;int32 Streak=0;
            for(auto W:Track.Days)
            {
                if(int32(W)>2) {Error=TEXT("Invalid tutorial weather state.");return false;}
                Streak=W==EBoardWeather::Clear ? 0 : Streak+1;
                if(Streak>2) {Error=TEXT("Tutorial weather violates relief-day constraint.");return false;}
            }
            if(Track.Days[0]!=EBoardWeather::Clear) {Error=TEXT("Tutorial starts in Clear weather.");return false;}
        }
        if(!Seen[0] || !Seen[1] || !Seen[2]) {Error=TEXT("Tutorial weather tracks are missing.");return false;}
    }
    const auto Fail = [&Error](const TCHAR* Text) { Error = Text; return false; };
    if (S.TravelFolkloreChancePercent < 0 || S.TravelFolkloreChancePercent > 100
        || S.TravelBurialGroundChancePercent < 0 || S.TravelBurialGroundChancePercent > 100)
        return Fail(TEXT("Folklore and burial-feature chances must be 0..100."));
    if (S.TurnsPerDay != PhasesPerDay || S.MinimumJourneyDays < 1
        || S.EasyMaximumDays < S.MinimumJourneyDays || S.MediumMaximumDays <= S.EasyMaximumDays
        || S.HardMaximumDays <= S.MediumMaximumDays || S.HardMaximumDays > 30
        || S.BudgetLeewayMoves < 0 || S.BudgetLeewayMoves > 4)
        return Fail(TEXT("Use four phases/day, ordered difficulty day bands (max 30 days), and 0..4 leeway moves."));
    if(S.RecoveryFoodPrice<=0 || S.RecoveryWeights.Num()!=4)
        return Fail(TEXT("Recovery needs a positive Food price and one chance per pressure class."));
    bool RecoveryRows[4]={};
    for(const auto& Row:S.RecoveryWeights)
    {
        const int32 Index=static_cast<int32>(Row.Pressure);
        if(Index<0 || Index>=4 || RecoveryRows[Index] || Row.ChancePercent<0 || Row.ChancePercent>100
            || (Row.Pressure==EBoardRecoveryPressure::Unknown && Row.ChancePercent!=0))
            return Fail(TEXT("Recovery chances must be unique, 0..100, and Unknown must remain zero."));
        RecoveryRows[Index]=true;
    }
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

void FBoardRunRules::AssignEnvironmentalMetadata(FBoardNavigationGraph& Graph)
{
    using namespace BoardEnvironmentTags;
    const auto ForwardChoices=[&](int32 ID,TSet<int32>& Choices)
    {
        if(!Graph.Links.IsValidIndex(ID)) return false;
        for(const auto& Link:Graph.Links[ID])
        {
            if(!Graph.Nodes.IsValidIndex(Link.Destination) || Link.Destination==ID) return false;
            Choices.Add(Link.Destination);
        }
        return true;
    };
    for(auto& Node:Graph.Nodes)
    {
        Node.EnvironmentalTags.Reset(); Node.bAtCrossroads=false; Node.bBeforeCrossroads=false;
        switch(Node.Terrain)
        {
        case EBoardTerrain::Rest: Node.EnvironmentalTags.AddTag(Rest); break;
        case EBoardTerrain::FarmFields: Node.EnvironmentalTags.AddTag(Farm); break;
        case EBoardTerrain::Hills: Node.EnvironmentalTags.AddTag(Hills); break;
        case EBoardTerrain::MountainPath: Node.EnvironmentalTags.AddTag(MountainPath); break;
        case EBoardTerrain::Marshland: Node.EnvironmentalTags.AddTag(Marshland); break;
        case EBoardTerrain::Forest: Node.EnvironmentalTags.AddTag(Forest); break;
        }
        if(Node.NodeType==EBoardNodeType::Graveyard) Node.EnvironmentalTags.AddTag(BurialGround);
        TSet<int32> Choices;
        Node.bAtCrossroads=ForwardChoices(Node.NodeID,Choices) && (Choices.Num()==2 || Choices.Num()==3);
    }
    // Retain truthful predecessor metadata for existing authoring consumers; it is not lore eligibility.
    for(auto& Node:Graph.Nodes)
    {
        TSet<int32> Choices;
        if(ForwardChoices(Node.NodeID,Choices) && Choices.Num()==1)
            for(int32 Next:Choices) Node.bBeforeCrossroads=Graph.Nodes[Next].bAtCrossroads;
    }
}

bool FBoardRunRules::AssignNodes(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& S, int32 Seed, int32 TerrainAttempt, bool bGenerateFolklore)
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
        Node.bFreeKnowledge=false;
        Node.bLocalInn=false;
        Node.NodeType = EBoardNodeType::Travel;
        Node.Terrain = EBoardTerrain::Rest;
        if (ID == Graph.Start || ID == Graph.Finish) continue;
        const float P = Node.RouteProgress;
        const int32 Stage=ProgressionStage(P);
        const float Travel = S.bArcadePacing ? S.ArcadeNodeWeights[Stage].X : FMath::Lerp(static_cast<float>(FMath::Clamp(S.TravelNodeWeight,0,100)),
            static_cast<float>(FMath::Clamp(S.LateTravelNodeWeight,0,100)), P);
        const float Rumor = S.bArcadePacing ? S.ArcadeNodeWeights[Stage].Y : FMath::Lerp(static_cast<float>(FMath::Clamp(S.RumorNodeWeight,0,100)),
            static_cast<float>(FMath::Clamp(S.LateRumorNodeWeight,0,100)), P);
        const float Encounter = S.bEnableGraveyardEncounter ? S.bArcadePacing ? S.ArcadeNodeWeights[Stage].Z : FMath::Lerp(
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
                S.bArcadePacing ? (Stage==0 ? S.ArcadeEarlyTerrain[T] : Stage==1 ? S.ArcadeMiddleTerrain[T] : S.ArcadeLateTerrain[T])
                : FMath::Lerp(S.EarlyTerrainWeights[T], S.LateTerrainWeights[T], P);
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
            Node.Terrain=Node.NodeID==Graph.Start || Node.bIsFinish ? EBoardTerrain::Rest :
                S.bArcadePacing ? ProgressionStage(Node.RouteProgress)==0 ? EBoardTerrain::FarmFields :
                    ProgressionStage(Node.RouteProgress)==1 ? EBoardTerrain::Hills : EBoardTerrain::MountainPath : EBoardTerrain::Hills;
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
    if(S.bArcadePacing) ApplyArcadeRoles(Graph,S,Seed);
    // Inns use existing gameplay nodes, never an additional road or junction.
    // Place services at selected immediate predecessors of real splits.
    TArray<int32> InnCandidates;
    for (const FBoardNavigationNode& Node : Graph.Nodes)
    {
        // Never replace a route's guaranteed opening lesson with a paid inn.
        // The lesson frontier is allocated first and must remain traversable.
        if (Node.NodeID==Graph.Start || Node.bIsFinish || Node.NodeType==EBoardNodeType::Graveyard
            || Node.bFreeKnowledge) continue;
        if (!Graph.Links.IsValidIndex(Node.NodeID) || Graph.Links[Node.NodeID].Num()!=1) continue;
        const int32 Next=Graph.Links[Node.NodeID][0].Destination;
        if (Graph.Links.IsValidIndex(Next) && Graph.Links[Next].Num()>=2)
            InnCandidates.Add(Node.NodeID);
    }
    InnCandidates.Sort([&](int32 A,int32 B)
    {
        const bool ARumor=Graph.Nodes[A].NodeType==EBoardNodeType::Rumor;
        const bool BRumor=Graph.Nodes[B].NodeType==EBoardNodeType::Rumor;
        if (ARumor!=BRumor) return ARumor;
        return A<B;
    });
    // Limit guaranteed inns to one per split frontier, while preserving
    // authored/seeded villager placements elsewhere as free conversations.
    for (int32 ID : InnCandidates)
    {
        FBoardNavigationNode& Node=Graph.Nodes[ID];
        Node.NodeType=EBoardNodeType::Rumor;
        Node.bLocalInn=true;
        Node.bFreeKnowledge=false;
        if (Node.Terrain==EBoardTerrain::Rest) Node.Terrain=EBoardTerrain::FarmFields;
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
        if(Node.NodeType==EBoardNodeType::Rumor && Node.bLocalInn)
            Node.RumorFoodPrice=S.RumorFoodPrice;
        for(const auto& O:S.NodeTypeOverrides)
            if(O.BoardSeed==Seed && O.NodeID==Node.NodeID)
            {
                if(Node.NodeType==EBoardNodeType::Travel && O.FoodGain>=0) Node.FoodGain=O.FoodGain;
                if(Node.NodeType==EBoardNodeType::Rumor && Node.bLocalInn && O.RumorFoodPrice>=0) Node.RumorFoodPrice=O.RumorFoodPrice;
            }
    }
    AssignEnvironmentalMetadata(Graph);
    if (bGenerateFolklore) AssignFolklore(Graph,S,Seed);
    return true;
}

void FBoardRunRules::Initialize(FBoardRunState& State, const UBoardNavigationSettings& S, int32 Seed, int32 Start)
{
    State = {};
    State.RulesVersion = Version; State.Seed = Seed; State.NodeID = Start;
    // This is the certification horizon. PrepareBoard replaces it with a tight deadline.
    State.InitialDeadline = State.CurrentDeadline = S.HardMaximumDays * TimeUnitsPerDay;
    State.Resources = {FMath::Max(0,S.StartingBani), FMath::Max(0,S.StartingFood)};
    State.bArcadeWeather=S.bArcadeWeather;
    GenerateStartingInventory(State);
    State.ArrivedNodeIDs.Add(Start);
    EnsureForecast(State,S,S.HardMaximumDays);
}

void FBoardRunRules::EnsureForecast(FBoardRunState& State, const UBoardNavigationSettings& S, int32 ThroughDay)
{
    if(State.bArcadeWeather) { EnsureArcadeForecast(State,S,ThroughDay); return; }
    // Append complete blocks; existing weather is never rerolled by a grant or an assessment.
    for (int32 Day=State.DailyWeather.Num(); Day<=ThroughDay; Day+=5)
    {
        TArray<const FBoardWeatherCluster*> Candidates;
        for (const auto& Cluster:S.WeatherClusters)
            if (Cluster.DifficultyBand==FMath::Min(2,Day/5)) Candidates.Add(&Cluster);
        if(Candidates.IsEmpty()) return;
        FRandomStream Random(DeriveSeed(State.Seed,0x57454154u,Day/5));
        State.DailyWeather.Append(Candidates[Random.RandHelper(Candidates.Num())]->Days);
    }
}

bool FBoardRunRules::FindCheapestRoute(const FBoardNavigationGraph& Graph, const UBoardNavigationSettings& S,
    const FBoardRunState& Initial, TArray<int32>& Route, int32& Cost, FString& Error, TArray<int32>* PaidRumors)
{
    Route.Reset(); Cost=MAX_int32;
    if(PaidRumors) PaidRumors->Reset();
    if (!Graph.Nodes.IsValidIndex(Initial.NodeID) || !Graph.Nodes.IsValidIndex(Graph.Finish)
        || Graph.Links.Num()!=Graph.Nodes.Num() || Graph.Nodes.Num()>512)
    { Error=TEXT("Invalid or oversized certification graph."); return false; }
    int32 States=0,BestElapsed=MAX_int32;
    bool Exceeded=false,Found=false;
    TArray<int32> Path,PayPath;
    TFunction<void(int32,const FBoardRunState&)> Visit;
    Visit=[&](int32 ID,const FBoardRunState& Current)
    {
        if(++States>100000 || Path.Num()>2*Graph.Nodes.Num()) { Exceeded=true; return; }
        if(Current.Status==EBoardRunStatus::Expired || Exceeded) return;
        if(Current.PendingRumorNodeID!=INDEX_NONE)
        {
            // Both explicit legal decisions are simulated with the runtime transaction.
            if(CanPayRumor(Current))
            {
                auto Paid=Current; ResolveRumor(Paid,true);
                PayPath.Add(ID); Visit(ID,Paid); PayPath.Pop(EAllowShrinking::No);
            }
            auto Declined=Current; ResolveRumor(Declined,false); Visit(ID,Declined);
            return;
        }
        if(ID==Graph.Finish)
        {
            if(Current.Status==EBoardRunStatus::Succeeded &&
                (Current.ElapsedTimeUnits<BestElapsed || (Current.ElapsedTimeUnits==BestElapsed && Path.Num()<Route.Num())))
            {
                Found=true; BestElapsed=Current.ElapsedTimeUnits; Route=Path;
                if(PaidRumors) *PaidRumors=PayPath;
            }
            return;
        }
        if(Current.Status!=EBoardRunStatus::InProgress || Current.ElapsedTimeUnits>=BestElapsed) return;
        TArray<int32> NextIDs;
        for(const auto& Link:Graph.Links[ID]) NextIDs.Add(Link.Destination);
        NextIDs.Sort();
        for(int32 NextID:NextIDs)
        {
            if(!Graph.Nodes.IsValidIndex(NextID)) { Exceeded=true; return; }
            const bool bRevisit=Current.ArrivedNodeIDs.Contains(NextID);
            // A forced retreat preserves visited history. The paid re-entry is legal,
            // gives no rewards and must remain visible to the existing route assessor.
            if(bRevisit && !Current.FolkloreHistory.ContainsByPredicate([&](const auto& R)
                {return R.NodeID==NextID && R.RetreatNodeID==ID;})) continue;
            const auto& Node=Graph.Nodes[NextID];
            auto Next=Current;
            ProjectMove(Next,S,Node,bRevisit);
            if(Next.MovesCompleted==Current.MovesCompleted) continue;
            Path.Add(NextID); Visit(Next.NodeID,Next); Path.Pop(EAllowShrinking::No);
        }
    };
    Visit(Initial.NodeID,Initial);
    if(Exceeded) { Error=TEXT("Route certification exceeded its bounded search; board was rejected."); return false; }
    if(!Found) { Error=TEXT("No route can finish within the maximum journey horizon."); return false; }
    Cost=BestElapsed-Initial.ElapsedTimeUnits;
    Error.Reset(); return true;
}

bool FBoardRunRules::PrepareBoard(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& S,
    int32 Seed, FBoardRunState& State, FString& Error)
{
    if(!Validate(S,Error)) return false;
    FBoardRunState Initial;
    // Generation certificate deliberately assumes no equipment. Runtime assessments
    // use the active state's equipment and its resulting departure phases/weather.
    Initialize(Initial,S,Seed,Graph.Start);
    for(int32 Attempt=0;Attempt<=BudgetAssignmentAttempts+1;++Attempt)
    {
        if(!AssignNodes(Graph,S,Seed,Attempt)) { Error=TEXT("Invalid forward graph during board certification."); return false; }
        Initial.GraveyardNodeSeeds.Reset();
        if(S.bArcadePacing)
        {
            Initial.GraveyardNodeSeeds.Init(INDEX_NONE,Graph.Nodes.Num()); TSet<int32> Layouts;
            for(const auto& N:Graph.Nodes) if(N.NodeType==EBoardNodeType::Graveyard)
            {
                const int32 Base=EncounterSeed(Seed,N.NodeID); int32 Candidate=Base;
                for(int32 Salt=0;Layouts.Contains(GraveyardLayoutForSeed(Candidate)) && Salt<64;++Salt)
                    Candidate=DeriveSeed(Base,0x4c41594fu,Salt);
                if(Layouts.Contains(GraveyardLayoutForSeed(Candidate))) {Error=TEXT("Could not assign distinct Graveyard layouts within the bounded seed search.");return false;}
                Layouts.Add(GraveyardLayoutForSeed(Candidate));Initial.GraveyardNodeSeeds[N.NodeID]=Candidate;
            }
        }
        Initial.FolkloreAssignments.Reset();
        for(const auto& N:Graph.Nodes) Initial.FolkloreAssignments.Add(N.FolklorePresence);
        TArray<int32> Route,PaidRumors; int32 Cost;
        if(!FindCheapestRoute(Graph,S,Initial,Route,Cost,Error,&PaidRumors))
        {
            if(Error.StartsWith(TEXT("Route certification exceeded"))) return false;
            continue;
        }
        const int32 AverageMove=FMath::DivideAndRoundUp(Cost,Route.Num());
        const int32 Budget=Cost+S.BudgetLeewayMoves*AverageMove;
        // A short, affordable shortcut is an easy board, not an unwinnable one.
        // Preserve the exact optimal-cost-plus-leeway budget; never pad it with hidden time.
        if((!S.bArcadePacing && Budget<S.MinimumJourneyDays*TimeUnitsPerDay) || Budget>S.HardMaximumDays*TimeUnitsPerDay) continue;
        State=Initial;
        State.InitialDeadline=State.CurrentDeadline=Budget;
        State.OptimalRouteCost=Cost;
        State.LeewayTimeUnits=Budget-Cost;
        State.TerrainAssignmentAttempt=Attempt;
        // Initial already contains the assignments used by the certificate.
        State.CertifiedRoute=MoveTemp(Route);
        State.CertifiedRumorPayNodeIDs=MoveTemp(PaidRumors);
        auto Proof=State;
        bool Connected=true;
        for(int32 ID:State.CertifiedRoute)
        {
            if(!Graph.Links[Proof.NodeID].ContainsByPredicate([ID](const auto& L){return L.Destination==ID;})) {Connected=false;break;}
            ProjectMove(Proof,S,Graph.Nodes[ID],true);
            if(Proof.PendingRumorNodeID!=INDEX_NONE) ResolveRumor(Proof,State.CertifiedRumorPayNodeIDs.Contains(ID));
        }
        if(!Connected || Proof.Status!=EBoardRunStatus::Succeeded || Proof.ElapsedTimeUnits!=Cost)
            {Error=TEXT("Certificate failed authoritative replay under its final deadline.");return false;}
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
    Turn.TimeUnitsRemaining = FMath::Max(0, State.CurrentDeadline - State.ElapsedTimeUnits);
    Turn.TotalPhasesRemaining = FMath::DivideAndRoundUp(Turn.TimeUnitsRemaining,TimeUnitsPerPhase);
    Turn.DaysRemaining = FMath::DivideAndRoundUp(Turn.TimeUnitsRemaining,TimeUnitsPerDay);
    Turn.TurnsRemaining = FMath::DivideAndRoundUp(FMath::Min(Turn.TimeUnitsRemaining,
        TimeUnitsPerDay-State.ElapsedTimeUnits%TimeUnitsPerDay),TimeUnitsPerPhase);
    Turn.TimeUnitsUntilNextPhase=FMath::Min(Turn.TimeUnitsRemaining,TimeUnitsPerPhase-State.ElapsedTimeUnits%TimeUnitsPerPhase);
    const int32 Day = State.ElapsedTimeUnits / TimeUnitsPerDay;
    Turn.Weather = State.DailyWeather.IsValidIndex(Day) ? State.DailyWeather[Day] : EBoardWeather::Clear;
    return Turn;
}

int32 FBoardRunRules::TravelEquipmentReduction(EBoardTerrain Terrain, EBoardWeather Weather,
    const FBoardTravelEquipment& Equipment, FString& Explanation)
{
    Explanation.Reset();
    if (Terrain == EBoardTerrain::Rest) return 0;
    int32 Reduction = 0;
    if (Equipment.bBoots && Weather == EBoardWeather::Rain
        && (Terrain == EBoardTerrain::Forest || Terrain == EBoardTerrain::Marshland))
    {
        ++Reduction;
        Explanation += TEXT("Rain + Forest/Marshland + Boots: -1 base time. ");
    }
    if (Equipment.bStaff && (Terrain == EBoardTerrain::FarmFields
        || Terrain == EBoardTerrain::Hills || Terrain == EBoardTerrain::Marshland))
    {
        const bool bDouble = Equipment.bBoots && Weather == EBoardWeather::Rain && Terrain == EBoardTerrain::Marshland;
        Reduction += bDouble ? 2 : 1;
        Explanation += bDouble ? TEXT("Rain + Marshland + Boots + Staff: Staff -2 base time. ")
            : TEXT("Farm/Hills/Marshland + Staff: -1 base time. ");
    }
    if (Equipment.bLantern && Weather == EBoardWeather::HeavyFog)
    {
        ++Reduction;
        Explanation += TEXT("Heavy Fog + Lantern: -1 base time. ");
    }
    return Reduction;
}

FBoardMoveQuote FBoardRunRules::QuoteMove(const FBoardRunState& State, const UBoardNavigationSettings& S, EBoardTerrain Terrain)
{
    FBoardMoveQuote Result;
    Result.EquipmentSnapshot = State.GetTravelEquipment();
    Result.EquippedItemsSnapshot = State.EquippedItems;
    if(Terrain==EBoardTerrain::Rest)
    { Result.AuthoredBaseTimeCost=1; Result.BaseTimeCost=1; Result.TimeCost=1; return Result; }
    const auto* Row = S.TerrainCosts.FindByPredicate([Terrain](const auto& R) { return R.Terrain == Terrain; });
    if (!Row) return Result;
    const auto Turn = GetTurn(State);
    Result.AuthoredBaseTimeCost=Row->At(Turn.Weather,static_cast<int32>(Turn.Phase));
    Result.EquipmentReduction=TravelEquipmentReduction(Terrain,Turn.Weather,
        Result.EquipmentSnapshot,Result.EquipmentExplanation);
    Result.BaseTimeCost=FMath::Max(1,Result.AuthoredBaseTimeCost-Result.EquipmentReduction);
    const int32 RequiredFood=Result.BaseTimeCost*FoodPerBaseTimeUnit;
    const bool Hungry=State.Resources.Food<RequiredFood;
    Result.TimeCost=Result.BaseTimeCost*(Hungry ? 2 : 1);
    Result.FoodCost=Hungry ? 0 : RequiredFood;
    Result.FolkloreTimeCost=FMath::Max(0,State.PendingFolkloreTime);
    Result.TimeCost+=Result.FolkloreTimeCost;
    return Result;
}

FBoardMovementRecord FBoardRunRules::ProjectMove(FBoardRunState& State,const UBoardNavigationSettings& S,
    const FBoardNavigationNode& N,bool bAllowRevisit)
{
    const auto Q=QuoteMove(State,S,N.Terrain); const auto Turn=GetTurn(State);
    FBoardMovementRecord D; D.Origin=State.NodeID; D.Destination=N.NodeID; D.Terrain=N.Terrain;
    D.Weather=Turn.Weather; D.Phase=Turn.Phase; D.DepartureDay=Turn.TravelDay;
    D.ElapsedBefore=State.ElapsedTimeUnits; D.BaseTime=Q.BaseTimeCost;
    D.AuthoredBaseTime=Q.AuthoredBaseTimeCost; D.EquipmentReduction=Q.EquipmentReduction;
    D.EquipmentSnapshot=Q.EquipmentSnapshot; D.EquippedItemsSnapshot=Q.EquippedItemsSnapshot;
    D.EquipmentExplanation=Q.EquipmentExplanation; D.QuotedTime=Q.TimeCost;
    D.HungerPenalty=Q.TimeCost-Q.FolkloreTimeCost-Q.BaseTimeCost;
    D.FolkloreTimeCost=Q.FolkloreTimeCost; D.FoodSpent=Q.FoodCost;
    D.ArrivalFood=QuoteArrivalFood(State,N,Q.TimeCost,Q.FoodCost);
    const int32 Moves=State.MovesCompleted;
    Arrive(State,S,N,Q.TimeCost,Q.FoodCost,bAllowRevisit);
    if(State.MovesCompleted!=Moves)
    {
        ResolveFolklore(State,S,N,D);
        if(State.NodeID==N.NodeID) AdvanceWeatherStage(State,N);
    }
    return D;
}

void FBoardRunRules::Arrive(FBoardRunState& State, const UBoardNavigationSettings& S,
    const FBoardNavigationNode& Node, int32 Cost, int32 CommittedFoodCost, bool bAllowRevisit)
{
    if (State.Status != EBoardRunStatus::InProgress || Cost <= 0 || State.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending || State.PendingRumorNodeID!=INDEX_NONE || (!bAllowRevisit && State.ArrivedNodeIDs.Contains(Node.NodeID))) return;
    const bool bRevisit=State.ArrivedNodeIDs.Contains(Node.NodeID);
    const int32 FoodCost=CommittedFoodCost>=0 ? CommittedFoodCost : QuoteMove(State,S,Node.Terrain).FoodCost;
    const auto ArrivalFood=QuoteArrivalFood(State,Node,Cost,FoodCost);
    const int32 Remaining = FMath::Max(0, State.CurrentDeadline - State.ElapsedTimeUnits);
    State.ElapsedTimeUnits += FMath::Min(Cost,Remaining);
    // Freeze crossed days using the stage known at departure, before any arrival/retreat.
    if(State.bArcadeWeather) EnsureForecast(State,S,State.ElapsedTimeUnits/TimeUnitsPerDay);
    State.NodeID = Node.NodeID;
    State.VillagerShopNodeID=INDEX_NONE;
    State.ActiveLocalInnNodeID=Node.bLocalInn ? Node.NodeID : INDEX_NONE;
    State.VillagerFoodOfferNodeID=INDEX_NONE;
    State.VillagerFoodOfferAmount=0;
    State.VillagerBaniReward=0;
    ++State.MovesCompleted;
    State.ArrivedNodeIDs.AddUnique(Node.NodeID);
    if (Node.Terrain != EBoardTerrain::Rest) State.PendingFolkloreTime=0;
    State.Resources.Food = FMath::Max(0,State.Resources.Food-FoodCost);
    if (Cost > Remaining || (!Node.bIsFinish && Cost == Remaining)) State.Status = EBoardRunStatus::Expired;
    else if (Node.bIsFinish) State.Status = EBoardRunStatus::Succeeded;
    if(State.Status!=EBoardRunStatus::InProgress || bRevisit) return;
    State.Resources.Food=static_cast<int32>(FMath::Clamp<int64>(int64(State.Resources.Food)+ArrivalFood.FoodDelta,0,MAX_int32));
    if(Node.NodeType==EBoardNodeType::Rumor)
    {
        if(!Node.bLocalInn)
        {
            FRandomStream OfferRandom(DeriveSeed(State.Seed,0x56494c46u,Node.NodeID));
            if(OfferRandom.RandHelper(100)<25)
            {
                State.VillagerFoodOfferNodeID=Node.NodeID;
                State.VillagerFoodOfferAmount=2+OfferRandom.RandHelper(3);
                State.VillagerBaniReward=2+OfferRandom.RandHelper(4);
            }
        }
        State.LastRumorResult={}; State.LastRumorResult.NodeID=Node.NodeID;
        if(Node.RumorFoodPrice==0)
        {
            State.LastRumorResult.bResolved=true;
            State.LastRumorResult.bInformationGained=true;
            State.KnownRumorNodeIDs.AddUnique(Node.NodeID);
            State.VillagerShopNodeID=Node.bLocalInn ? Node.NodeID : INDEX_NONE;
        }
        else
        {
            State.PendingRumorNodeID=Node.NodeID;
            State.PendingRumorFoodPrice=Node.RumorFoodPrice;
        }
    }
}

bool FBoardRunRules::CanPayRumor(const FBoardRunState& State)
{
    return State.Status==EBoardRunStatus::InProgress && State.PendingRumorNodeID!=INDEX_NONE
        && State.PendingRumorFoodPrice>0 && State.Resources.Bani>=State.PendingRumorFoodPrice;
}

bool FBoardRunRules::ResolveRumor(FBoardRunState& State, bool bPay)
{
    if(State.Status!=EBoardRunStatus::InProgress || State.PendingRumorNodeID==INDEX_NONE
        || (bPay && !CanPayRumor(State))) return false;
    auto& Result=State.LastRumorResult;
    Result={}; Result.NodeID=State.PendingRumorNodeID; Result.bResolved=true;
    Result.bInformationGained=bPay;
    if(bPay)
    {
        Result.BaniSpent=State.PendingRumorFoodPrice;
        State.Resources.Bani-=Result.BaniSpent;
        State.KnownRumorNodeIDs.AddUnique(Result.NodeID);
    }
    else
    {
        Result.TimeSpent=1;
        ++State.ElapsedTimeUnits;
        if(State.bArcadeWeather) FreezeArcadeDays(State);
        if(State.ElapsedTimeUnits>=State.CurrentDeadline) State.Status=EBoardRunStatus::Expired;
    }
    FBoardRunEvent Event;
    Event.Type=bPay ? EBoardRunEventType::RumorPaid : EBoardRunEventType::RumorDeclined;
    Event.SourceEventID=FString::Printf(TEXT("rumor/%d"),Result.NodeID);
    Event.NodeID=Result.NodeID; Event.Amount=bPay ? Result.BaniSpent : 1;
    Event.BaniDelta=bPay ? -Result.BaniSpent : 0;
    Event.ElapsedTimeUnits=State.ElapsedTimeUnits; Event.FoodAfter=State.Resources.Food;
    RecordEvent(State,MoveTemp(Event));
    State.PendingRumorNodeID=INDEX_NONE; State.PendingRumorFoodPrice=0;
    if(State.Status==EBoardRunStatus::InProgress)
        State.VillagerShopNodeID=State.ActiveLocalInnNodeID==Result.NodeID ? Result.NodeID : INDEX_NONE;
    return true;
}

bool FBoardRunRules::TryGrantAdditionalDays(FBoardRunState& State, const UBoardNavigationSettings& S,
    int32 Days, const FString& SourceEventID)
{
    // Technical ceiling bounds forecast allocation and integer arithmetic, not journey balancing.
    constexpr int32 MaximumCalendarDays=36500;
    if(State.Status!=EBoardRunStatus::InProgress || Days<=0 || SourceEventID.TrimStartAndEnd().IsEmpty()
        || SourceEventID.Len()>256 || static_cast<int64>(State.CurrentDeadline)+static_cast<int64>(Days)*TimeUnitsPerDay>MaximumCalendarDays*TimeUnitsPerDay
        || State.EventHistory.ContainsByPredicate([&](const auto& E)
            {return E.Type==EBoardRunEventType::AdditionalDays && E.SourceEventID==SourceEventID;})) return false;
    const int32 Added=Days*TimeUnitsPerDay;
    State.EarnedTimeExtension+=Added;
    State.CurrentDeadline=State.InitialDeadline+State.EarnedTimeExtension;
    EnsureForecast(State,S,State.CurrentDeadline/TimeUnitsPerDay);
    FBoardRunEvent Event;
    Event.Type=EBoardRunEventType::AdditionalDays; Event.SourceEventID=SourceEventID;
    Event.NodeID=State.NodeID; Event.Amount=Added; Event.ElapsedTimeUnits=State.ElapsedTimeUnits;
    Event.FoodAfter=State.Resources.Food; RecordEvent(State,MoveTemp(Event));
    return true;
}

FBoardRouteAssessment FBoardRunRules::AssessRemaining(const FBoardNavigationGraph& Graph,
    const UBoardNavigationSettings& S, const FBoardRunState& State)
{
    FBoardRouteAssessment Result;
    Result.RemainingTime=FMath::Max(0,State.CurrentDeadline-State.ElapsedTimeUnits);
    if(State.Status==EBoardRunStatus::Expired) return Result;
    if(State.Status==EBoardRunStatus::Succeeded)
    { Result.bEvaluationSucceeded=true; Result.CheapestRemainingTime=0; Result.TimeSlack=Result.RemainingTime;
      Result.CanFinishWithoutRecovery=true; return Result; }
    auto Projection=State;
    if(Projection.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending)
        Projection.RecoveryOffer.Status=EBoardRecoveryOfferStatus::Declined;
    TArray<int32> ActualRoute,ActualPayments; int32 ActualCost; FString ActualError;
    if(FindCheapestRoute(Graph,S,Projection,ActualRoute,ActualCost,ActualError,&ActualPayments))
    {
        auto Finished=Projection;
        if(Finished.PendingRumorNodeID!=INDEX_NONE) ResolveRumor(Finished,ActualPayments.Contains(Finished.NodeID));
        for(int32 ID:ActualRoute)
        {
            ProjectMove(Finished,S,Graph.Nodes[ID],true);
            if(Finished.PendingRumorNodeID!=INDEX_NONE) ResolveRumor(Finished,ActualPayments.Contains(ID));
        }
        Result.bEvaluationSucceeded=true; Result.CheapestRemainingTime=ActualCost;
        Result.TimeSlack=Finished.CurrentDeadline-Finished.ElapsedTimeUnits;
        Result.CanFinishWithoutRecovery=Finished.Status==EBoardRunStatus::Succeeded;
        return Result;
    }
    int32 MaxCost=1;
    for(const auto& Row:S.TerrainCosts) for(int32 W=0;W<3;++W) for(int32 P=0;P<4;++P)
        MaxCost=FMath::Max(MaxCost,Row.At(static_cast<EBoardWeather>(W),P));
    // A bounded horizon sufficient for every forward route, including a decline per node.
    const int64 Horizon=static_cast<int64>(State.ElapsedTimeUnits)+(2*MaxCost+3LL)*(2LL*Graph.Nodes.Num()+1);
    if(Horizon>MAX_int32 || Graph.Nodes.Num()>512) return Result;
    Projection.CurrentDeadline=static_cast<int32>(Horizon);
    Projection.InitialDeadline=Projection.CurrentDeadline-Projection.EarnedTimeExtension;
    EnsureForecast(Projection,S,Projection.CurrentDeadline/TimeUnitsPerDay);
    TArray<int32> Route; FString Error; int32 Cost;
    if(!FindCheapestRoute(Graph,S,Projection,Route,Cost,Error)) return Result;
    Result.bEvaluationSucceeded=true; Result.CheapestRemainingTime=Cost;
    Result.TimeSlack=Result.RemainingTime-Cost;
    Result.CanFinishWithoutRecovery=Result.TimeSlack>=0;
    Result.TimeDeficit=FMath::Max(0,-Result.TimeSlack);
    return Result;
}

FBoardRecoveryAssessment FBoardRunRules::AssessRecovery(const FBoardRunState& State, const FBoardRouteAssessment& Route)
{
    FBoardRecoveryAssessment Result;
    int32 Seed=DeriveSeed(State.Seed,0x5245434fu,State.NodeID);
    for(int32 Value:{State.RulesVersion,State.TerrainAssignmentAttempt,State.MovesCompleted,
        State.InitialDeadline,State.EarnedTimeExtension,State.ElapsedTimeUnits,State.Resources.Food,State.Resources.Bani,State.CurrentDeadline,
        State.PendingRumorNodeID,State.PendingRumorFoodPrice,State.EventHistory.Num()}) Seed=DeriveSeed(Seed,0x53544154u,Value);
    for(int32 ID:State.ArrivedNodeIDs) Seed=DeriveSeed(Seed,0x56495349u,ID);
    for(int32 ID:State.KnownRumorNodeIDs) Seed=DeriveSeed(Seed,0x4b4e4f57u,ID);
    for(const auto& Event:State.EventHistory)
    {
        Seed=DeriveSeed(Seed,0x45564e54u,static_cast<int32>(Event.Type));
        Seed=DeriveSeed(Seed,0x414d4e54u,Event.Amount);
        Seed=DeriveSeed(Seed,0x4e4f4445u,Event.NodeID);
        Seed=DeriveSeed(Seed,0x54494d45u,Event.ElapsedTimeUnits);
        Seed=DeriveSeed(Seed,0x464f4f44u,Event.FoodAfter);
        for(TCHAR Character:Event.SourceEventID) Seed=DeriveSeed(Seed,0x534f5552u,static_cast<int32>(Character));
    }
    Result.DecisionSeed=Seed;
    if(Route.bEvaluationSucceeded)
    {
        const int32 TypicalMove=FMath::DivideAndRoundUp(State.OptimalRouteCost,FMath::Max(1,State.CertifiedRoute.Num()));
        Result.Pressure=!Route.CanFinishWithoutRecovery ? EBoardRecoveryPressure::NeedsRecovery :
            Route.TimeSlack<=FMath::Max(1,TypicalMove) ? EBoardRecoveryPressure::LowSlack : EBoardRecoveryPressure::Healthy;
    }
    return Result;
}

void FBoardRunRules::RecordMovement(FBoardRunState& State,const FBoardMovementRecord& Record)
{
    FBoardRunEvent Event;Event.Type=EBoardRunEventType::Movement;Event.NodeID=Record.Destination;
    Event.SourceEventID=FString::Printf(TEXT("move/%d"),State.MovesCompleted);
    Event.Amount=State.MovementHistory.Num();Event.ElapsedTimeUnits=State.ElapsedTimeUnits;
    Event.FoodAfter=State.Resources.Food;State.MovementHistory.Add(Record);RecordEvent(State,MoveTemp(Event));
}
void FBoardRunRules::RecordEncounterEntry(FBoardRunState& State)
{
    if(State.Status!=EBoardRunStatus::InProgress || State.EncounterNodeIDs.Contains(State.NodeID)) return;
    State.EncounterNodeIDs.Add(State.NodeID);
    FBoardRunEvent Event;Event.Type=EBoardRunEventType::EncounterEntered;Event.NodeID=State.NodeID;
    Event.SourceEventID=FString::Printf(TEXT("graveyard/%d"),State.NodeID);
    Event.ElapsedTimeUnits=State.ElapsedTimeUnits;Event.FoodAfter=State.Resources.Food;RecordEvent(State,MoveTemp(Event));
}
void FBoardRunRules::RecordEvent(FBoardRunState& State, FBoardRunEvent Event)
{
    Event.Sequence=State.NextTransactionSequence++;
    State.EventHistory.Add(MoveTemp(Event));
}

bool FBoardRunRules::TryOfferRecovery(FBoardRunState& State, const FBoardNavigationGraph& Graph,
    const UBoardNavigationSettings& S)
{
    if(State.Status!=EBoardRunStatus::InProgress || State.ElapsedTimeUnits>=State.CurrentDeadline
        || State.PendingRumorNodeID!=INDEX_NONE || State.RecoveryOffer.Status!=EBoardRecoveryOfferStatus::NotOffered
        || !Graph.Nodes.IsValidIndex(State.NodeID) || !Graph.Links.IsValidIndex(State.NodeID)
        || State.NodeID==Graph.Start || State.NodeID==Graph.Finish || Graph.Nodes[State.NodeID].bIsFinish
        || Graph.Links[State.NodeID].IsEmpty() || !State.ArrivedNodeIDs.Contains(State.NodeID)
        || State.RecoveryDecisionNodeIDs.Contains(State.NodeID)) return false;
    const auto Assessment=AssessRecovery(State,AssessRemaining(Graph,S,State));
    State.RecoveryDecisionNodeIDs.Add(State.NodeID);
    if(Assessment.Pressure==EBoardRecoveryPressure::Unknown) return false;
    const auto* Weight=S.RecoveryWeights.FindByPredicate([&](const auto& W){return W.Pressure==Assessment.Pressure;});
    if(!Weight || Weight->ChancePercent<=0) return false;
    const int32 Seed=DeriveSeed(Assessment.DecisionSeed,0x4f464652u,State.NodeID);
    FRandomStream Random(Seed);
    const int32 Roll=Random.RandHelper(100);
    if(Roll>=Weight->ChancePercent) return false;
    auto& Offer=State.RecoveryOffer;
    Offer.Status=EBoardRecoveryOfferStatus::Pending; Offer.NodeID=State.NodeID;
    Offer.FoodPrice=S.RecoveryFoodPrice; Offer.DecisionSeed=Seed; Offer.Roll=Roll;
    Offer.SourceEventID=FString::Printf(TEXT("recovery/traveller/%d"),State.Seed);
    FBoardRunEvent Event; Event.Type=EBoardRunEventType::RecoveryOffered; Event.SourceEventID=Offer.SourceEventID;
    Event.NodeID=State.NodeID; Event.Amount=Offer.FoodPrice; Event.ElapsedTimeUnits=State.ElapsedTimeUnits;
    Event.FoodAfter=State.Resources.Food; RecordEvent(State,MoveTemp(Event));
    return true;
}

bool FBoardRunRules::CanAcceptRecovery(const FBoardRunState& State)
{
    return State.Status==EBoardRunStatus::InProgress && State.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        && State.RecoveryOffer.FoodPrice>0 && State.Resources.Food>=State.RecoveryOffer.FoodPrice;
}

bool FBoardRunRules::ResolveRecovery(FBoardRunState& State, const UBoardNavigationSettings& S, bool bAccept)
{
    if(State.Status!=EBoardRunStatus::InProgress || State.RecoveryOffer.Status!=EBoardRecoveryOfferStatus::Pending
        || (bAccept && !CanAcceptRecovery(State))) return false;
    auto Next=State; // All-or-nothing: failed/duplicate grant cannot eat Food.
    if(bAccept)
    {
        Next.Resources.Food-=Next.RecoveryOffer.FoodPrice;
        if(!TryGrantAdditionalDays(Next,S,1,Next.RecoveryOffer.SourceEventID)) return false;
    }
    Next.RecoveryOffer.Status=bAccept ? EBoardRecoveryOfferStatus::Accepted : EBoardRecoveryOfferStatus::Declined;
    FBoardRunEvent Event; Event.Type=bAccept ? EBoardRunEventType::RecoveryAccepted : EBoardRunEventType::RecoveryDeclined;
    Event.SourceEventID=Next.RecoveryOffer.SourceEventID; Event.NodeID=Next.NodeID;
    Event.Amount=bAccept ? Next.RecoveryOffer.FoodPrice : 0;
    Event.ElapsedTimeUnits=Next.ElapsedTimeUnits; Event.FoodAfter=Next.Resources.Food;
    RecordEvent(Next,MoveTemp(Event)); State=MoveTemp(Next);
    return true;
}
