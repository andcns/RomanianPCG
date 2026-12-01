#include "BoardRunRules.h"
#include "BoardNavigationGraph.h"
#include "BoardNavigationSettings.h"
#include "BoardEnvironmentTags.h"
#include "Math/RandomStream.h"

bool FBoardRunRules::IsFolkloreEligible(const FBoardNavigationNode& N)
{
    return !N.bIsFinish && N.Terrain!=EBoardTerrain::Rest
        && (N.NodeType==EBoardNodeType::Travel || N.NodeType==EBoardNodeType::Graveyard);
}

void FBoardRunRules::AssignFolklore(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& S, int32 Seed)
{
    using namespace BoardEnvironmentTags;
    for (auto& N : Graph.Nodes)
    {
        auto& P=N.FolklorePresence;
        P={}; P.NodeID=N.NodeID; P.AssignmentSeed=DeriveSeed(Seed,0x4c4f5245u,N.NodeID);
        // Separate feature stream. Never add burial metadata to every terrain/node.
        FRandomStream Feature(DeriveSeed(Seed,0x4255524cu,N.NodeID));
        if (N.NodeType==EBoardNodeType::Travel && N.NodeID!=Graph.Start && !N.bIsFinish
            && (N.Terrain==EBoardTerrain::Forest || N.Terrain==EBoardTerrain::Marshland)
            && Feature.RandHelper(100)<S.TravelBurialGroundChancePercent)
            N.EnvironmentalTags.AddTag(BurialGround);
        for (const auto& O : S.NodeTypeOverrides)
            if (O.BoardSeed==Seed && O.NodeID==N.NodeID) N.EnvironmentalTags.AppendTags(O.EnvironmentalTags);
        if (N.NodeID==Graph.Start || !IsFolkloreEligible(N)) continue;
        // One isolated stream per entity AND Gameplay NodeID; adding a rule cannot shift another roll.
        const auto Present=[&](uint32 Domain)
        {
            FRandomStream Random(DeriveSeed(P.AssignmentSeed,Domain,N.NodeID));
            const float Scale=S.bArcadePacing ? (ProgressionStage(N.RouteProgress)==0 ? .2f : ProgressionStage(N.RouteProgress)==1 ? 1.f : 1.8f) : 1.f;
            return N.NodeType==EBoardNodeType::Graveyard || Random.RandHelper(100)<FMath::Clamp(FMath::RoundToInt(S.TravelFolkloreChancePercent*Scale),0,100);
        };
        P.bStrigoi=N.EnvironmentalTags.HasTagExact(BurialGround) && Present(0x53545249u);
        P.bIele=N.bAtCrossroads && Present(0x49454c45u);
        P.bMuma=N.EnvironmentalTags.HasTagExact(Forest) && Present(0x4d554d41u);
    }
}

void FBoardRunRules::ResolveFolklore(FBoardRunState& State, const UBoardNavigationSettings& S,
    const FBoardNavigationNode& N, const FBoardMovementRecord& D)
{
    using namespace BoardEnvironmentTags;
    // Terminal run outcomes retain priority. Only the valid committed destination can resolve.
    if (State.Status!=EBoardRunStatus::InProgress || State.NodeID!=N.NodeID || D.Destination!=N.NodeID
        || !State.ArrivedNodeIDs.Contains(N.NodeID)
        || State.FolkloreHistory.ContainsByPredicate([&](const auto& R){return R.NodeID==N.NodeID;})) return;
    const auto* P=State.FolkloreAssignments.FindByPredicate([&](const auto& A){return A.NodeID==N.NodeID;});
    if (!P || !IsFolkloreEligible(N)) return;
    FBoardFolkloreResult R; R.NodeID=N.NodeID; R.Presence=*P;
    const bool Evening=D.Phase==EBoardTimePhase::Evening;
    R.bStrigoiActive=P->bStrigoi && Evening && N.EnvironmentalTags.HasTagExact(BurialGround);
    R.bIeleActive=P->bIele && Evening && N.bAtCrossroads;
    R.bMumaActive=P->bMuma && N.EnvironmentalTags.HasTagExact(Forest) && D.Weather==EBoardWeather::HeavyFog
        && (D.Phase==EBoardTimePhase::Afternoon || Evening);
    const bool Garlic=D.EquippedItemsSnapshot.Contains(EBoardItem::Garlic);
    const bool Pelin=D.EquippedItemsSnapshot.Contains(EBoardItem::Pelin);
    const bool Cross=D.EquippedItemsSnapshot.Contains(EBoardItem::IronCross);
    const int32 FoodBefore=State.Resources.Food;
    // One selected rule: overlap/blessing > Strigoi > Iele > Muma. Protection does not fall through.
    if (R.bStrigoiActive && R.bIeleActive && Garlic && Pelin)
    {
        const FString ID=FString::Printf(TEXT("folklore/blessing/%d"),N.NodeID);
        if (TryGrantAdditionalDays(State,S,1,ID))
        {
            State.Resources.Food=static_cast<int32>(FMath::Min<int64>(MAX_int32,static_cast<int64>(State.Resources.Food)+1));
            R.Reason=TEXT("Strigoi + Iele active: BurialGround + Crossroads + departure Evening; Garlic + Pelin: +1 Food, +1 deadline day once; clock unchanged.");
        }
        else R.Reason=TEXT("Strigoi + Iele: Garlic + Pelin protected; deadline extension rejected (duplicate ID or calendar ceiling); no partial reward.");
    }
    else if (R.bStrigoiActive)
    {
        if (!Garlic) State.Resources.Food=FMath::Max(0,State.Resources.Food-1);
        R.Reason=Garlic ? TEXT("Strigoi active: BurialGround + departure Evening; Garlic protects: 0 Food penalty.")
            : TEXT("Strigoi active: BurialGround + departure Evening; no Garlic: -1 Food, floor zero, after travel debit.");
        if (R.bIeleActive) R.Reason+=TEXT(" Iele suppressed by Strigoi priority; no retreat.");
    }
    else if (R.bIeleActive)
    {
        if (Pelin) R.Reason=TEXT("Iele active: at Crossroads + departure Evening; Pelin protects: no retreat.");
        else if (D.Origin!=INDEX_NONE && State.ArrivedNodeIDs.Contains(D.Origin))
        {
            State.NodeID=D.Origin; R.RetreatNodeID=D.Origin;
            R.Reason=TEXT("Iele active: at Crossroads + departure Evening; no Pelin: retreat to previous Gameplay NodeID, 0 extra time, 0 Food; no reactivation.");
        }
        else R.Reason=TEXT("Iele retreat refused: missing valid committed previous Gameplay NodeID.");
    }
    else if (R.bMumaActive)
    {
        if (Cross) R.Reason=TEXT("Muma Padurii active: Forest + Heavy Fog + departure Afternoon/Evening; Iron Cross prevents pending delay.");
        else if (State.PendingFolkloreTime>0) R.Reason=TEXT("Muma Padurii active: delay already pending; nonstacking, existing delay retained.");
        else
        {
            State.PendingFolkloreTime=2;
            R.Reason=TEXT("Muma Padurii active: Forest + Heavy Fog + departure Afternoon/Evening; no Iron Cross: pending +2 folklore time on next valid non-Rest move AFTER hunger; nonstacking.");
        }
    }
    else R.Reason=TEXT("No active folklore. Strigoi needs seeded presence + BurialGround + departure Evening; Iele needs presence + at Crossroads + Evening; Muma needs presence + Forest + Heavy Fog + Afternoon/Evening. Presence unchanged.");
    if (R.bMumaActive && (R.bStrigoiActive || R.bIeleActive))
        R.Reason+=TEXT(" Muma suppressed by higher-priority Strigoi/Iele; one rule per arrival.");
    R.FoodDelta=State.Resources.Food-FoodBefore;
    State.FolkloreHistory.Add(R);
    FBoardRunEvent E; E.Type=EBoardRunEventType::FolkloreResolved; E.NodeID=N.NodeID;
    E.SourceEventID=FString::Printf(TEXT("folklore/%d"),N.NodeID); E.Amount=R.FoodDelta;
    E.ElapsedTimeUnits=State.ElapsedTimeUnits; E.FoodAfter=State.Resources.Food; RecordEvent(State,E);
    if (R.RetreatNodeID!=INDEX_NONE)
    {
        E.Type=EBoardRunEventType::ForcedRetreat; E.Amount=R.RetreatNodeID;
        E.SourceEventID+=TEXT("/retreat"); RecordEvent(State,E);
    }
}
