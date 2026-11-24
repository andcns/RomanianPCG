#include "BoardRunPresentation.h"

namespace
{
struct FVillagerLesson { const TCHAR* Title; const TCHAR* Text; };
// Authored game-rule tutorials, not randomly generated folklore claims.
const FVillagerLesson VillagerLessons[]={
    {TEXT("Grandma's garlic"),
     TEXT("My grandmother always tucked garlic into her coat at dusk. Said the restless dead won't steal a morsel from you if you keep some close at the burial grounds.")},
    {TEXT("The old crossroads"),
     TEXT("If you find yourself at a crossroads after dark, mind the Iele. My aunt swore a sprig of pelin kept her from being led astray. Best have it on you.")},
    {TEXT("Fog in the woods"),
     TEXT("There's a reason we don't wander the forest when the fog rolls in late in the day. They say Muma Padurii can hold you up for hours. An iron cross might see you through.")},
    {TEXT("Two old protections"),
     TEXT("Some folk won't go near an old burial ground or crossroads at night without both garlic and pelin. They say wearing the two together can even bring a little blessing.")},
    {TEXT("Keep it close"),
     TEXT("You can carry all sorts of charms in that bag, but they won't do much buried at the bottom. Put on the two you need before setting off.")},
    {TEXT("Old warnings"),
     TEXT("My father always said to keep an eye on crossroads and burial grounds come evening, and to steer clear of foggy woods late in the day. Better safe than sorry.")}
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
