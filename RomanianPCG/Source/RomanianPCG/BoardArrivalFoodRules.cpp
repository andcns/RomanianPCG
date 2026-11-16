#include "BoardRunRules.h"
#include "BoardEnvironmentTags.h"

FBoardArrivalFoodOutcome FBoardRunRules::QuoteArrivalFood(const FBoardRunState& Departure,
    const FBoardNavigationNode& N,int32 CommittedTime,int32 CommittedFood)
{
    FBoardArrivalFoodOutcome R; R.OriginalReward=FMath::Max(0,N.FoodGain);
    R.bFarm=N.Terrain==EBoardTerrain::FarmFields || N.EnvironmentalTags.HasTagExact(BoardEnvironmentTags::Farm);
    const auto Turn=GetTurn(Departure); R.bMorning=Turn.Phase==EBoardTimePhase::Morning;
    R.bMartisorEquipped=Departure.EquippedItems.Contains(EBoardItem::Martisor);
    const int32 Remaining=FMath::Max(0,Departure.CurrentDeadline-Departure.ElapsedTimeUnits);
    if(Departure.ArrivedNodeIDs.Contains(N.NodeID) || Departure.Status!=EBoardRunStatus::InProgress
        || N.bIsFinish || CommittedTime<=0 || CommittedTime>=Remaining)
    {
        R.bSkipped=true;
        R.Reason=Departure.ArrivedNodeIDs.Contains(N.NodeID) ? TEXT("Food outcome already resolved at this node; no repeat.")
            : TEXT("Arrival Food skipped: terminal run outcome.");
        return R;
    }
    const int32 AfterTravel=FMath::Max(0,Departure.Resources.Food-FMath::Max(0,CommittedFood));
    int64 Gain=R.OriginalReward;
    if(R.bFarm && R.bMorning)
    {
        if(R.bMartisorEquipped)
        {
            if(R.OriginalReward>0) { R.Bonus=1; ++Gain; }
        }
        else
        {
            Gain=0; R.bRewardBlocked=R.OriginalReward>0;
            if(R.OriginalReward==0) R.Penalty=FMath::Min(1,AfterTravel);
        }
    }
    const int32 AfterArrival=static_cast<int32>(FMath::Clamp<int64>(int64(AfterTravel)+Gain-R.Penalty,0,MAX_int32));
    R.FoodDelta=AfterArrival-AfterTravel;
    if(R.bFarm && R.bMorning && R.bMartisorEquipped)
        R.Reason=R.OriginalReward>0
            ? FString::Printf(TEXT("Farm + Morning + Martisor: Base reward +%d, bonus +1, gained %d Food."),R.OriginalReward,R.FoodDelta)
            : TEXT("Farm + Morning + Martisor: No reward; prevented -1 Food, Food change 0.");
    else if(R.bFarm && R.bMorning)
        R.Reason=R.OriginalReward>0
            ? FString::Printf(TEXT("Farm + Morning, no Martisor: Base reward +%d blocked, gained 0 Food."),R.OriginalReward)
            : FString::Printf(TEXT("Farm + Morning, no Martisor: No reward, lost %d Food%s."),R.Penalty,R.Penalty==0 ? TEXT(" (floor zero)") : TEXT(""));
    else if(R.bFarm)
    {
        const TCHAR* Phases[]={TEXT("Morning"),TEXT("Noon"),TEXT("Afternoon"),TEXT("Evening")};
        R.Reason=FString::Printf(TEXT("Farm + %s: Martisor inactive, normal Food reward +%d; gained %d Food."),
            Phases[static_cast<int32>(Turn.Phase)],R.OriginalReward,R.FoodDelta);
    }
    else if(R.OriginalReward>0) R.Reason=FString::Printf(TEXT("Normal Food reward +%d; gained %d Food."),R.OriginalReward,R.FoodDelta);
    return R;
}
