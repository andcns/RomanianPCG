#pragma once

#include "CoreMinimal.h"

// Transient, deterministic four-note bell puzzle. The encounter seed is the
// sole input; no new run state or random generator is introduced.
// Note IDs: 0=Forward, 1=Back, 2=Left, 3=Right.
struct FGraveyardBellSequence
{
    static constexpr int32 NoteCount=4;
    TArray<uint8> Notes;
    int32 Progress=0;
    bool bSolved=false;

    void Reset(int32 EncounterSeed)
    {
        FRandomStream Random(EncounterSeed ^ 0x4B454C4C);
        Notes.Reset(NoteCount);
        for(int32 Index=0;Index<NoteCount;++Index)
        {
            uint8 Note=static_cast<uint8>(Random.RandRange(0,3));
            // Adjacent repeated notes are easy to mistake for a single strike.
            if(Index>0 && Note==Notes.Last())
                Note=static_cast<uint8>((Note+1+Random.RandRange(0,2))%4);
            Notes.Add(Note);
        }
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
