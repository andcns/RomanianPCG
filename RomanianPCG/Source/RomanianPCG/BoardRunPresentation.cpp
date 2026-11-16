#include "BoardRunPresentation.h"
#include "BoardRunRules.h"

namespace
{
const TCHAR* Terrains[]={TEXT("Rest"),TEXT("Farm Fields"),TEXT("Hills"),TEXT("Mountain Path"),TEXT("Marshland"),TEXT("Forest")};
const TCHAR* Weathers[]={TEXT("Clear"),TEXT("Rain"),TEXT("Heavy Fog")};
const TCHAR* Phases[]={TEXT("Morning"),TEXT("Noon"),TEXT("Afternoon"),TEXT("Evening")};
}
FString FBoardRunPresentation::WeatherStatus(EBoardWeather Weather)
{
    const int32 Index = static_cast<int32>(Weather);
    return FString::Printf(TEXT("Weather: %s"), Index >= 0 && Index < UE_ARRAY_COUNT(Weathers) ? Weathers[Index] : TEXT("Unknown"));
}
FString FBoardRunPresentation::RemainingTime(int32 TimeUnits)
{
    const int32 Remaining = FMath::Max(0, TimeUnits);
    const int32 Days = Remaining / FBoardRunRules::TimeUnitsPerDay;
    const int32 Hours = (Remaining % FBoardRunRules::TimeUnitsPerDay) * (24 / FBoardRunRules::TimeUnitsPerDay);
    return FString::Printf(TEXT("%d %s %d %s left"), Days, Days == 1 ? TEXT("day") : TEXT("days"),
        Hours, Hours == 1 ? TEXT("hour") : TEXT("hours"));
}
FString FBoardRunPresentation::TravelCost(const FBoardMoveQuote& Quote)
{
    return FString::Printf(TEXT("Travel: %d hours | %d Food"),
        Quote.TimeCost * (24 / FBoardRunRules::TimeUnitsPerDay), Quote.FoodCost);
}
FString FBoardRunPresentation::RouteStatus(EBoardTerrain Terrain, const FBoardMoveQuote& Quote)
{
    if(Terrain==EBoardTerrain::Rest) return TEXT("[Rest] Rest - short journey, no Food required.");
    return Quote.TimeCost-Quote.FolkloreTimeCost>Quote.BaseTimeCost
        ? TEXT("[!] Insufficient Food - travel will take longer.\nTravel is still possible.")
        : TEXT("[Supplies] Supplies sufficient");
}
FString FBoardRunPresentation::MovementFeedback(const FBoardMovementRecord& Move)
{
    FString Text;
    if(Move.Terrain==EBoardTerrain::Rest) Text=TEXT("Reached a resting place. No Food spent travelling.");
    else if(Move.HungerPenalty>0) Text=TEXT("Insufficient supplies. Travelling hungry took longer.");
    else Text=TEXT("Journey completed.");
    if(Move.FolkloreTimeCost>0) Text+=FString::Printf(TEXT(" Muma delay: +%d time units after hunger."),Move.FolkloreTimeCost);
    if(!Move.ArrivalFood.Reason.IsEmpty()) Text+=TEXT(" ")+Move.ArrivalFood.Reason;
    else if(Move.FoodReward>0) Text+=FString::Printf(TEXT(" Found supplies: +%d Food."),Move.FoodReward);
    return Text;
}
FString FBoardRunPresentation::JourneyReport(const FBoardRunState& S)
{
    const TCHAR* Result=S.Status==EBoardRunStatus::Succeeded ? TEXT("Win - Finish reached") :
        S.Status==EBoardRunStatus::Expired ? TEXT("Loss - the deadline expired") : TEXT("Journey in progress");
    FString Text=FString::Printf(TEXT("%s\nSeed: %d\nTime used: %d units\nInitial deadline: %d units\nAdditional days earned: %d\nFinal deadline: %d units\nRemaining time: %d units\nFood: %d | Bani: %d\nNodes visited (including Start): %d | Graveyard entries: %d\nVillager advice learned: %d\n\nJourney record\n"),
        Result,S.Seed,S.ElapsedTimeUnits,S.InitialDeadline,S.EarnedTimeExtension/12,S.CurrentDeadline,
        FMath::Max(0,S.CurrentDeadline-S.ElapsedTimeUnits),S.Resources.Food,S.Resources.Bani,
        S.ArrivedNodeIDs.Num(),S.EncounterNodeIDs.Num(),S.KnownRumorNodeIDs.Num());
    bool bRecoverySeen=false;
    int32 Paid=0,Declined=0;
    for(const auto& E:S.EventHistory)
    {
        switch(E.Type)
        {
        case EBoardRunEventType::Movement:
            if(S.MovementHistory.IsValidIndex(E.Amount))
            {
                const auto& M=S.MovementHistory[E.Amount];
                Text+=FString::Printf(TEXT("\nRoad %d -> %d | %s\nDeparture: day %d, %s, %s\nBase time %d; hunger penalty +%d; quoted time %d; time charged %d; movement Food spent %d; supplies found +%d.\n"),
                    M.Origin,M.Destination,Terrains[static_cast<int32>(M.Terrain)],M.DepartureDay,
                    Phases[static_cast<int32>(M.Phase)],Weathers[static_cast<int32>(M.Weather)],M.BaseTime,
                    M.HungerPenalty,M.QuotedTime,M.TimeCharged,M.FoodSpent,M.FoodReward);
                if(!M.ArrivalFood.Reason.IsEmpty()) Text+=M.ArrivalFood.Reason+TEXT("\n");
                if(M.FolkloreTimeCost>0) Text+=FString::Printf(TEXT("Post-hunger folklore delay +%d time units.\n"),M.FolkloreTimeCost);
                if(S.KnownRumorNodeIDs.Contains(M.Destination) && !S.EventHistory.ContainsByPredicate([&](const auto& Other){return Other.Type==EBoardRunEventType::RumorPaid && Other.NodeID==M.Destination;}))
                    Text+=TEXT("Free villager advice learned; no exchange Food or conversation time spent.\n");
            }
            break;
        case EBoardRunEventType::FolkloreResolved:
            if (const auto* R=S.FolkloreHistory.FindByPredicate([&](const auto& F){return F.NodeID==E.NodeID;}))
                Text+=FString::Printf(TEXT("Folklore at %d: %s\n"),E.NodeID,*R->Reason);
            break;
        case EBoardRunEventType::ForcedRetreat:
            Text+=FString::Printf(TEXT("Iele retreat from %d to %d: 0 time, 0 Food; no arrival reactivation.\n"),E.NodeID,E.Amount); break;
        case EBoardRunEventType::RumorPaid:
            ++Paid; Text+=FString::Printf(TEXT("Villager interaction at %d: shared %d Food; learned local travel advice; no extra conversation time.\n"),E.NodeID,E.Amount); break;
        case EBoardRunEventType::RumorDeclined:
            ++Declined; Text+=FString::Printf(TEXT("Villager interaction at %d: left; conversation cost %d time unit; no advice learned.\n"),E.NodeID,E.Amount); break;
        case EBoardRunEventType::AdditionalDays:
            Text+=FString::Printf(TEXT("Time extension: +%d units.\n"),E.Amount); break;
        case EBoardRunEventType::EncounterEntered:
            Text+=FString::Printf(TEXT("Entered the Graveyard at node %d. No additional puzzle consequence was applied.\n"),E.NodeID); break;
        case EBoardRunEventType::RecoveryOffered:
            bRecoverySeen=true; Text+=TEXT("A Traveller's Offer appeared.\n"); break;
        case EBoardRunEventType::RecoveryAccepted:
            Text+=FString::Printf(TEXT("Accepted the traveller's offer: surrendered %d Food for one additional day.\n"),E.Amount); break;
        case EBoardRunEventType::RecoveryDeclined:
            Text+=TEXT("Declined the traveller's offer; no Food or time spent.\n"); break;
        case EBoardRunEventType::ResourceAdjustment:
            Text+=FString::Printf(TEXT("Supplies changed: Food %+d; Bani %+d.\n"),E.Amount,E.BaniDelta); break;
        default: break;
        }
    }
    Text+=FString::Printf(TEXT("\nPaid villager interactions: %d | Left without advice: %d\n"),Paid,Declined);
    if(!bRecoverySeen) Text+=TEXT("No traveller's offer was encountered.\n");
    if(!S.KnownRumorNodeIDs.IsEmpty())
    {
        Text+=TEXT("Advice learned from villagers:\n");
        for(int32 ID:S.KnownRumorNodeIDs)
        {
            if(S.EventHistory.ContainsByPredicate([&](const auto& E){return E.NodeID==ID && E.Type==EBoardRunEventType::RumorPaid;}))
                Text+=FString::Printf(TEXT("Node %d - Travel advice\n%s\n"),ID,*PaidVillagerText(S,ID));
            else Text+=FString::Printf(TEXT("Node %d - %s\n%s\n"),ID,*VillagerTutorialTitle(S,ID),*VillagerTutorialText(S,ID));
        }
    }
    return Text;
}
