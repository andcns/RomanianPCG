#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BoardAudioSettings.generated.h"

class UAudioComponent;

UENUM()
enum class EBoardAudioCategory : uint8 { Sfx, Music, Ambience };

struct FBoardRegisteredAudio
{
    TWeakObjectPtr<UAudioComponent> Component;
    EBoardAudioCategory Category=EBoardAudioCategory::Sfx;
    float AuthoredVolume=1.f;
};

UCLASS()
class UBoardAudioSettings : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    float GetVolume(EBoardAudioCategory Category) const;
    void SetVolume(EBoardAudioCategory Category,float Value);
    // Register active, controllable sounds with their original authored volume.
    void RegisterComponent(UAudioComponent* Component,EBoardAudioCategory Category,float AuthoredVolume);
    void UpdateAuthoredVolume(UAudioComponent* Component,float AuthoredVolume);
private:
    float SfxVolume=1.f, MusicVolume=1.f, AmbienceVolume=1.f;
    TArray<FBoardRegisteredAudio> Registered;
    void RefreshActiveComponents(EBoardAudioCategory Category);
};