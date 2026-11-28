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
FString FBoardRunPresentation::ArrivalFeedback(const FBoardRunState& S)
{
    if(S.MovementHistory.IsEmpty()) return {};
    const auto& M=S.MovementHistory.Last();
    FString Text=FString::Printf(TEXT("Travel: %d hours | Food spent: %d | Arrival Food: %+d | Food now: %d"),
        M.TimeCharged*2,M.FoodSpent,M.ArrivalFood.FoodDelta+M.FolkloreFoodDelta,S.Resources.Food);
    if(M.HungerPenalty>0) Text+=FString::Printf(TEXT("\nHungry travel: +%d hours; no travel Food spent."),M.HungerPenalty*2);
    if(M.FolkloreTimeCost>0) Text+=FString::Printf(TEXT("\nMuma delay used: +%d hours, after hunger."),M.FolkloreTimeCost*2);
    if(M.ArrivalFood.bFarm && M.ArrivalFood.bMorning && !M.ArrivalFood.bSkipped) Text+=TEXT("\n")+M.ArrivalFood.Reason;
    // Only a first arrival can show a new folklore outcome. Inactive diagnostics stay in logs.
    const auto* R=S.FolkloreHistory.FindByPredicate([&](const auto& F){return F.NodeID==M.Destination;});
    int32 Visits=0; for(const auto& V:S.MovementHistory) if(V.Destination==M.Destination) ++Visits;
    if(R && Visits==1)
    {
        const bool Garlic=M.EquippedItemsSnapshot.Contains(EBoardItem::Garlic),Pelin=M.EquippedItemsSnapshot.Contains(EBoardItem::Pelin);
        if(R->bStrigoiActive && R->bIeleActive && Garlic && Pelin)
            Text+=R->FoodDelta>0 ? TEXT("\nGarlic + Pelin blessing: +1 Food and +1 deadline day.") : TEXT("\nGarlic + Pelin protected you; no additional reward.");
        else if(R->bStrigoiActive) Text+=Garlic ? TEXT("\nStrigoi: Garlic protected your Food.") : FString::Printf(TEXT("\nStrigoi: %d Food."),R->FoodDelta);
        else if(R->bIeleActive) Text+=R->RetreatNodeID!=INDEX_NONE ? TEXT("\nIele sent you back. Re-entering costs another journey; the effect will not repeat.") : TEXT("\nIele: Pelin prevented a retreat.");
        else if(R->bMumaActive) Text+=M.EquippedItemsSnapshot.Contains(EBoardItem::IronCross) ? TEXT("\nMuma: Iron Cross prevented a delay.") : TEXT("\nMuma: next non-Rest journey takes 4 extra hours.");
    }
    return Text;
}
FString FBoardRunPresentation::JourneyReport(const FBoardRunState& S)
{
    const bool bHome=S.Status==EBoardRunStatus::Succeeded;
    FString Text=bHome
        ? TEXT("I made it back to my hosts. What a journey!\n")
        : S.Status==EBoardRunStatus::Expired
            ? TEXT("I ran out of time before reaching my hosts.\n")
            : TEXT("My journey is not over yet.\n");
    Text+=FString::Printf(TEXT("\nI visited %d places and passed through %d graveyards.\n"),
        S.ArrivedNodeIDs.Num(),S.EncounterNodeIDs.Num());
    Text+=FString::Printf(TEXT("I finished with %d Food and %d Bani.\n"),
        S.Resources.Food,S.Resources.Bani);
    if(S.EarnedTimeExtension>0)
        Text+=TEXT("A kind stranger helped me gain more time.\n");

    Text+=TEXT("\nNotes from the road\n");
    int32 Observations=0;
    int32 Others=0;
    for(const auto& E:S.EventHistory)
    {
        FString Note;
        switch(E.Type)
        {
        case EBoardRunEventType::Movement:
            if(S.MovementHistory.IsValidIndex(E.Amount))
            {
                const auto& M=S.MovementHistory[E.Amount];
                if(M.HungerPenalty>0) Note=TEXT("I travelled hungry. Every step took longer.");
                else if(M.FolkloreTimeCost>0) Note=TEXT("Something strange slowed me on the road.");
                else if(M.Terrain==EBoardTerrain::Rest) Note=TEXT("I found somewhere to rest.");
                else if(M.FoodReward>0) Note=TEXT("I found a little food along the way.");
                else Note=FString::Printf(TEXT("I crossed the %s in %s weather."),
                    Terrains[static_cast<int32>(M.Terrain)],Weathers[static_cast<int32>(M.Weather)]);
            }
            break;
        case EBoardRunEventType::FolkloreResolved:
            if(const auto* R=S.FolkloreHistory.FindByPredicate([&](const auto& F){return F.NodeID==E.NodeID;}))
                if(R->bStrigoiActive || R->bIeleActive || R->bMumaActive)
                    Note=TEXT("The old stories were not just stories.");
            break;
        case EBoardRunEventType::ForcedRetreat: Note=TEXT("The Iele sent me back the way I came."); break;
        case EBoardRunEventType::RumorPaid: Note=TEXT("I shared food with a villager and heard useful advice."); break;
        case EBoardRunEventType::RumorDeclined: Note=TEXT("I left a village without stopping to talk."); break;
        case EBoardRunEventType::EncounterEntered: Note=TEXT("I entered an old graveyard."); break;
        case EBoardRunEventType::RecoveryAccepted: Note=TEXT("I traded some food for another day."); break;
        case EBoardRunEventType::ItemPurchased:
            Note=FString::Printf(TEXT("I bought %s from a villager."),
                *UEnum::GetDisplayValueAsText(static_cast<EBoardItem>(E.Amount)).ToString());
            break;
        default: break;
        }
        if(Note.IsEmpty()) continue;
        if(Observations<8)
        {
            Text+=TEXT("- ")+Note+TEXT("\n");
            ++Observations;
        }
        else ++Others;
    }
    if(Others>0) Text+=FString::Printf(TEXT("...and %d more moments on the road.\n"),Others);
    if(Observations==0) Text+=TEXT("The road has been quiet so far.\n");
    return Text;
}
