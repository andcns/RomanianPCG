#include "BoardRunRules.h"
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "Math/RandomStream.h"

int32 FBoardRunRules::GraveyardLayoutForSeed(int32 Seed)
{
    // Existing BP_GraveyardBiomeGenerator consumes one stream sample, then chooses one of eight layouts.
    // A native/editor integration test checks this contract against the unmodified Blueprint.
    FRandomStream Random(Seed); Random.GetFraction(); return Random.RandHelper(8);
}
int32 FBoardRunRules::ProgressionStage(float P) { return P<1.f/3 ? 0 : P<2.f/3 ? 1 : 2; }
void FBoardRunRules::AdvanceWeatherStage(FBoardRunState& R,const FBoardNavigationNode& N)
{ if(R.bArcadeWeather) R.PendingWeatherStage=FMath::Max(R.PendingWeatherStage,ProgressionStage(N.RouteProgress)); }

void FBoardRunRules::ApplyArcadeRoles(FBoardNavigationGraph& G,const UBoardNavigationSettings& S,int32 Seed)
{
    TArray<int32> IDs;TArray<TArray<int32>> Parents;Parents.SetNum(G.Nodes.Num());
    for(const auto& N:G.Nodes){IDs.Add(N.NodeID);for(const auto& L:G.Links[N.NodeID])Parents[L.Destination].Add(N.NodeID);}
    IDs.Sort([&](int32 A,int32 B){return G.Nodes[A].RouteProgress<G.Nodes[B].RouteProgress;});
    TArray<int32> Depth;Depth.Init(0,G.Nodes.Num());
    for(int32 ID:IDs) for(const auto& L:G.Links[ID]) Depth[L.Destination]=FMath::Max(Depth[L.Destination],Depth[ID]+1);
    const int32 KnowledgeDepth=2+DeriveSeed(Seed,0x4c454152u,0)%2;
    const float PaidCut=.44f+(DeriveSeed(Seed,0x50524550u,0)%10)*.01f;
    TSet<int32> Authored;
    for(const auto& O:S.NodeTypeOverrides) if(O.BoardSeed==Seed) Authored.Add(O.NodeID);
    TSet<int32> Knowledge;
    for(int32 ID:IDs)
    {
        auto& N=G.Nodes[ID];if(ID==G.Start || ID==G.Finish || Authored.Contains(ID))continue;
        const bool FreeCut=Depth[ID]>=KnowledgeDepth && Parents[ID].ContainsByPredicate([&](int32 P){return Depth[P]<KnowledgeDepth;});
        const bool MiddleCut=N.RouteProgress>=PaidCut && Parents[ID].ContainsByPredicate([&](int32 P){return G.Nodes[P].RouteProgress<PaidCut;});
        if(FreeCut || MiddleCut)
        {
            N.NodeType=EBoardNodeType::Rumor; Knowledge.Add(ID);
            if(FreeCut) {N.Terrain=EBoardTerrain::FarmFields;N.bFreeKnowledge=true;}
        }
    }
    // Placement, not a surprise runtime refusal: at most two encounter nodes on the entire graph.
    TArray<int32> Chosen;
    for(int32 ID:IDs) if(G.Nodes[ID].NodeType==EBoardNodeType::Graveyard && Authored.Contains(ID)) Chosen.Add(ID);
    for(int32 Band:{1,2})
    {
        if(Chosen.Num()>=2 || !S.bEnableGraveyardEncounter || S.ArcadeNodeWeights[1].Z+S.ArcadeNodeWeights[2].Z<=0) break;
        TArray<int32> Candidates;
        for(int32 ID:IDs) if(ID!=G.Start && ID!=G.Finish && !Authored.Contains(ID) && !Knowledge.Contains(ID)
            && ProgressionStage(G.Nodes[ID].RouteProgress)==Band && !Chosen.Contains(ID)) Candidates.Add(ID);
        Candidates.Sort([&](int32 A,int32 B)
        {
            const bool PA=G.Nodes[A].NodeType==EBoardNodeType::Graveyard,PB=G.Nodes[B].NodeType==EBoardNodeType::Graveyard;
            if(PA!=PB)return PA;
            return DeriveSeed(Seed,0x47524156u,A)<DeriveSeed(Seed,0x47524156u,B);
        });
        if(!Candidates.IsEmpty()) Chosen.Add(Candidates[0]);
    }
    for(auto& N:G.Nodes)
    {
        if(Chosen.Contains(N.NodeID)) {N.NodeType=EBoardNodeType::Graveyard;if(N.Terrain==EBoardTerrain::Rest)N.Terrain=EBoardTerrain::FarmFields;}
        else if(N.NodeType==EBoardNodeType::Graveyard) N.NodeType=EBoardNodeType::Travel;
    }

    // Thin the candidate villagers after reserving the existing Graveyard locations.
    // A small allowance per graph third replaces stacking random rolls and whole knowledge cuts.
    TSet<int32> VillagerCandidates;
    int32 StageNodes[3]={}, FixedEncounters[3]={};
    for(auto& N:G.Nodes)
    {
        const int32 Band=ProgressionStage(N.RouteProgress);
        ++StageNodes[Band];
        if(Authored.Contains(N.NodeID) || N.NodeType==EBoardNodeType::Graveyard)
        {
            FixedEncounters[Band]+=N.NodeType!=EBoardNodeType::Travel;
            continue; // Explicit authoring overrides retain their existing precedence.
        }
        if(N.NodeType==EBoardNodeType::Rumor)
        {
            VillagerCandidates.Add(N.NodeID);
            N.NodeType=EBoardNodeType::Travel;
        }
        N.bFreeKnowledge=false;
    }
    const auto Capacity=[&](int32 Band)
    {
        // Travel is a strict majority, except a tiny opening may tie to retain its lesson.
        const int32 NonTravelLimit=FMath::Max(Band==0 && StageNodes[Band]>1 ? 1 : 0,(StageNodes[Band]-1)/2);
        return FMath::Max(0,NonTravelLimit-FixedEncounters[Band]);
    };
    const int32 EarlyBudget=FMath::Min(2+DeriveSeed(Seed,0x56494c45u,0)%2,Capacity(0));
    const int32 MiddleRoll=DeriveSeed(Seed,0x56494c4du,0)%100;
    const int32 MiddleBudget=FMath::Min(MiddleRoll<50 ? 1 : MiddleRoll<85 ? 2 : 3,Capacity(1));
    TArray<int32> Early;
    const auto CanPlace=[&](int32 ID,int32 Band)
    {
        return ID!=G.Start && ID!=G.Finish && !Authored.Contains(ID)
            && G.Nodes[ID].NodeType!=EBoardNodeType::Graveyard
            && ProgressionStage(G.Nodes[ID].RouteProgress)==Band;
    };
    // Prefer the original 2/3-move free lesson. If a shortcut crosses into Middle,
    // move the complete lesson frontier earlier instead of adding free Middle villagers.
    for(int32 CutDepth:{KnowledgeDepth,5-KnowledgeDepth,1})
    {
        TArray<int32> Frontier;
        bool Fits=true;
        for(int32 ID:IDs)
        {
            if(Depth[ID]<CutDepth || !Parents[ID].ContainsByPredicate([&](int32 P){return Depth[P]<CutDepth;})) continue;
            if(!CanPlace(ID,0)) {Fits=false;break;}
            Frontier.Add(ID);
        }
        if(Fits && !Frontier.IsEmpty() && Frontier.Num()<=EarlyBudget)
        {
            Early=MoveTemp(Frontier);
            break;
        }
    }
    for(int32 Band:{0,1})
    {
        TArray<int32> Candidates;
        for(int32 ID:IDs) if(CanPlace(ID,Band) && !Early.Contains(ID)) Candidates.Add(ID);
        Candidates.Sort([&](int32 A,int32 B)
        {
            const auto Preferred=[&](int32 ID)
            {
                return Band==0 ? VillagerCandidates.Contains(ID) :
                    G.Nodes[ID].RouteProgress>=PaidCut && Parents[ID].ContainsByPredicate(
                        [&](int32 P){return G.Nodes[P].RouteProgress<PaidCut;});
            };
            const bool PA=Preferred(A),PB=Preferred(B);
            if(PA!=PB) return PA;
            const int32 HA=DeriveSeed(Seed,0x56494c50u+Band,A),HB=DeriveSeed(Seed,0x56494c50u+Band,B);
            return HA==HB ? A<B : HA<HB;
        });
        TArray<int32> Selected=Band==0 ? Early : TArray<int32>{};
        const int32 Budget=Band==0 ? EarlyBudget : MiddleBudget;
        for(int32 ID:Candidates)
        {
            if(Selected.Num()>=Budget) break;
            Selected.Add(ID);
        }
        for(int32 ID:Selected)
        {
            auto& N=G.Nodes[ID];
            N.NodeType=EBoardNodeType::Rumor;
            N.bFreeKnowledge=Band==0;
            if(Band==0 || N.Terrain==EBoardTerrain::Rest) N.Terrain=EBoardTerrain::FarmFields;
        }
    }
    // Late has no generated villagers: preparation must happen before the final third.
}

void FBoardRunRules::EnsureArcadeForecast(FBoardRunState& R,const UBoardNavigationSettings& S,int32 ThroughDay)
{
    TArray<EBoardWeather>* Tracks[]={&R.EarlyWeatherTrack,&R.MiddleWeatherTrack,&R.LateWeatherTrack};
    ThroughDay=FMath::Max(ThroughDay,R.ElapsedTimeUnits/TimeUnitsPerDay);
    for(int32 Band=0;Band<3;++Band)
    {
        auto& Track=*Tracks[Band];
        const auto* Locked=R.Seed==S.TutorialSeed ? S.TutorialWeatherTracks.FindByPredicate([Band](const auto& T){return T.DifficultyBand==Band;}) : nullptr;
        for(int32 Day=Track.Num();Day<=ThroughDay;++Day)
        {
            EBoardWeather W;
            if(Locked && Locked->Days.IsValidIndex(Day)) W=Locked->Days[Day];
            else
            {
                FRandomStream Random(DeriveSeed(R.Seed,0x41524357u+Band,Day));
                const FVector Weights=S.ArcadeWeatherWeights[Band];double Roll=Random.FRand()*(Weights.X+Weights.Y+Weights.Z);
                W=Roll<Weights.X ? EBoardWeather::Clear : Roll<Weights.X+Weights.Y ? EBoardWeather::Rain : EBoardWeather::HeavyFog;
                // A deterministic authored relief rule, independent of player resources or performance.
                if(Day==0 || (Day>=2 && Track[Day-1]!=EBoardWeather::Clear && Track[Day-2]!=EBoardWeather::Clear)) W=EBoardWeather::Clear;
            }
            Track.Add(W);
        }
    }
    FreezeArcadeDays(R);
}
void FBoardRunRules::FreezeArcadeDays(FBoardRunState& R)
{
    TArray<EBoardWeather>* Tracks[]={&R.EarlyWeatherTrack,&R.MiddleWeatherTrack,&R.LateWeatherTrack};
    const int32 CurrentDay=R.ElapsedTimeUnits/TimeUnitsPerDay;
    for(int32 Day=R.DailyWeather.Num();Day<=CurrentDay;++Day)
    {
        const auto& Track=*Tracks[FMath::Clamp(R.PendingWeatherStage,0,2)];
        if(!ensureMsgf(Track.IsValidIndex(Day),TEXT("Arcade weather track was not prepared through the committed day."))) return;
        auto W=Track[Day];
        if(Day>=2 && R.DailyWeather[Day-1]!=EBoardWeather::Clear && R.DailyWeather[Day-2]!=EBoardWeather::Clear) W=EBoardWeather::Clear;
        R.DailyWeather.Add(W);
    }
}
