#include "GraveyardBellSequence.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGraveyardBellSequenceTest,
    "RomanianPCG.Graveyard.BellSequence.DeterministicFourNotes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGraveyardBellSequenceTest::RunTest(const FString&)
{
    for(int32 Seed=0;Seed<8;++Seed)
    {
        FGraveyardBellSequence A,B;
        A.Reset(Seed*103+17);
        B.Reset(Seed*103+17);
        TestEqual(TEXT("Four notes per clue"),A.Notes.Num(),4);
        TestTrue(TEXT("Same encounter seed gives same directions"),A.Notes==B.Notes);
        TSet<uint8> Unique;
        for(uint8 Note:A.Notes) Unique.Add(Note);
        TestEqual(TEXT("Every authored note is mapped to one direction"),Unique.Num(),4);
        const uint8 Wrong=static_cast<uint8>((A.Notes[0]+1)%4);
        TestFalse(TEXT("Wrong first strike does not solve"),A.Strike(Wrong));
        TestEqual(TEXT("Wrong first strike resets progress"),A.Progress,0);
        for(int32 Index=0;Index<4;++Index)
        {
            const bool bSolvedNow=A.Strike(A.Notes[Index]);
            TestEqual(TEXT("Only final note completes puzzle"),bSolvedNow,Index==3);
        }
        TestTrue(TEXT("Correct order unlocks exactly once"),A.bSolved);
        TestFalse(TEXT("Further strikes cannot trigger reward again"),A.Strike(A.Notes[0]));
        A.Reset(Seed*103+17);
        TestFalse(TEXT("Entering a new encounter resets success"),A.bSolved);
    }
    return true;
}
#endif
