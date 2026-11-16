#include "BoardRunPresentation.h"

namespace
{
struct FVillagerLesson { const TCHAR* Title; const TCHAR* Text; };
// Authored game-rule tutorials, not randomly generated folklore claims.
const FVillagerLesson VillagerLessons[]={
    {TEXT("Garlic and burial grounds"),
     TEXT("Equipped Garlic stops Strigoi taking 1 Food at burial grounds in the Evening.")},
    {TEXT("Pelin and crossroads"),
     TEXT("Equip Pelin at crossroads in the Evening to stop Iele sending you back.")},
    {TEXT("Iron Cross and foggy forests"),
     TEXT("Equip an Iron Cross in Forest during Heavy Fog in the Afternoon or Evening to prevent Muma's delay.")},
    {TEXT("Garlic and Pelin together"),
     TEXT("Equip Garlic and Pelin together for +1 Food and +1 deadline day when Strigoi and Iele are both active.")},
    {TEXT("Prepare before you leave"),
     TEXT("Only equipped items help. Choose your two items before travelling.")},
    {TEXT("Places and conditions"),
     TEXT("Travel stops may hold folklore; Encounters guarantee eligible folklore. Rest, villagers and merchants are safe.")}
};
int32 VillagerLessonIndex(const FBoardRunState& State,int32 NodeID)
{
    TArray<int32> FreeLessons;
    for(int32 ID:State.KnownRumorNodeIDs)
        if(!State.EventHistory.ContainsByPredicate([&](const auto& E){return E.NodeID==ID && E.Type==EBoardRunEventType::RumorPaid;}))
            FreeLessons.Add(ID);
    const int32 KnownIndex=FreeLessons.IndexOfByKey(NodeID);
    return (KnownIndex==INDEX_NONE ? FreeLessons.Num() : KnownIndex)%UE_ARRAY_COUNT(VillagerLessons);
}
}

FString FBoardRunPresentation::VillagerTutorialTitle(const FBoardRunState& State,int32 NodeID)
{ return VillagerLessons[VillagerLessonIndex(State,NodeID)].Title; }
FString FBoardRunPresentation::VillagerTutorialText(const FBoardRunState& State,int32 NodeID)
{ return VillagerLessons[VillagerLessonIndex(State,NodeID)].Text; }

FString FBoardRunPresentation::PaidVillagerText(const FBoardRunState& State,int32 NodeID)
{
    if(const auto* Advice=State.PaidVillagerAdvice.FindByPredicate([&](const auto& A){return A.NodeID==NodeID;})) return Advice->Text;
    return TEXT("No local route report was recorded for this visit.");
}
