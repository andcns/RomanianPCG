#pragma once

#include "CoreMinimal.h"

// Transient, deterministic four-note bell puzzle. The encounter seed is the
// sole input; no new run state or random generator is introduced.
// Direction IDs: 0=Forward, 1=Back, 2=Left, 3=Right.
// Notes[0..3] maps each authored audio note A,B,C,D to a direction.
struct FGraveyardBellSequence
{
    static constexpr int32 NoteCount=4;
    TArray<uint8> Notes;
    int32 Progress=0;
    bool bSolved=false;

    void Reset(int32 EncounterSeed)
    {
        FRandomStream Random(EncounterSeed ^ 0x4B454C4C);
        Notes={0,1,2,3};
        // Shuffle the directions assigned to the four distinct authored notes.
        // The crypt recording is A-B-C-D; matching it requires these directions.
        for(int32 Index=NoteCount-1;Index>0;--Index)
            Notes.Swap(Index,Random.RandRange(0,Index));
        Progress=0;
        bSolved=false;
    }

    // Returns true only on the final correct strike. A mistake restarts the
    // sequence (or accepts its first note immediately), allowing quick retries.
    bool Strike(uint8 Note)
    {
        if(bSolved || Notes.Num()!=NoteCount || Note>3) return false;
        Progress=Note==Notes[Progress] ? Progress+1 : Note==Notes[0] ? 1 : 0;
        if(Progress==NoteCount)
        {
            bSolved=true;
            return true;
        }
        return false;
    }
};
