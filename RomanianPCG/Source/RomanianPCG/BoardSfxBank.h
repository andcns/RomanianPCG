#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BoardSfxBank.generated.h"

class USoundBase;
class UAudioComponent;

// Hard-referenced, centralised one-shot SFX. Asset references are retained in cooked builds.
UCLASS()
class ROMANIANPCG_API UBoardSfxBank : public UObject
{
    GENERATED_BODY()
public:
    UBoardSfxBank();
    static void Play(const UObject* WorldContext, FName Cue);
    // Returns a controllable one-shot; the caller stops its previous arrival before replay.
    static UAudioComponent* PlayTracked(const UObject* WorldContext, FName Cue);
    static UAudioComponent* StartFootsteps(const UObject* WorldContext);
    static UAudioComponent* StartLoop(const UObject* WorldContext, FName Cue, float Volume = 0.12f);
private:
    UPROPERTY()
    TMap<FName, TObjectPtr<USoundBase>> Cues;
};
