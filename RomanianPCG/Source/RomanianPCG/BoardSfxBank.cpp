#include "BoardSfxBank.h"
#include "BoardAudioSettings.h"
#include "Engine/GameInstance.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
UBoardAudioSettings* GetAudioSettings(const UObject* Context)
{
    const UWorld* World=Context ? Context->GetWorld() : nullptr;
    UGameInstance* Game=World ? World->GetGameInstance() : nullptr;
    return Game ? Game->GetSubsystem<UBoardAudioSettings>() : nullptr;
}
EBoardAudioCategory CategoryForCue(FName Cue)
{
    const FString Name=Cue.ToString();
    return Name.StartsWith(TEXT("Ambience")) || Name.StartsWith(TEXT("BiomeWind"))
        || Name.StartsWith(TEXT("BiomeCrickets")) || Name.StartsWith(TEXT("BiomeDay"))
        || Name.StartsWith(TEXT("BiomeNight")) || Cue==TEXT("Rain") || Cue==TEXT("InnAmbience")
        ? EBoardAudioCategory::Ambience : EBoardAudioCategory::Sfx;
}
}


UBoardSfxBank::UBoardSfxBank()
{
    const TPair<FName, const TCHAR*> Files[] = {
        {TEXT("UIAccept"),TEXT("SFX_UI_Click")},
        {TEXT("UIHover"),TEXT("SFX_UI_Hover")},
        {TEXT("UIReject"),TEXT("SFX_UI_Reject")},
        {TEXT("BackpackOpen"),TEXT("SFX_BackpackOpen")},
        {TEXT("BackpackClose"),TEXT("SFX_BackpackClose")},
        {TEXT("BaniEarned"),TEXT("SFX_BaniEarned")},
        {TEXT("BaniSpent"),TEXT("SFX_BaniSpent")},
        {TEXT("Defeat"),TEXT("SFX_DefeatJingle")},
        {TEXT("FoodEarned"),TEXT("SFX_FoodEarned")},
        {TEXT("FoodSpent"),TEXT("SFX_FoodSpent")},
        {TEXT("FoodLow"),TEXT("SFX_FoodLow")},
        {TEXT("ItemEquipped"),TEXT("SFX_ItemEquipped")},
        {TEXT("ItemPurchased"),TEXT("SFX_ItemPurchased")},
        {TEXT("TimeLow"),TEXT("SFX_LowTimeLeft")},
        {TEXT("NodeArrival"),TEXT("SFX_NodeArrival")},
        {TEXT("ArrivalFarm"),TEXT("SFX_ArrivalFarm")},
        {TEXT("ArrivalFarm2"),TEXT("SFX_ArrivalFarm2")},
        {TEXT("ArrivalFarm3"),TEXT("SFX_ArrivalFarm3")},
        {TEXT("InnAmbience"),TEXT("SFX_ArrivalLocalInn")},
        {TEXT("ArrivalForest2"),TEXT("SFX_ArrivalForest2")},
        {TEXT("ArrivalHills2"),TEXT("SFX_ArrivalHills2")},
        {TEXT("ArrivalMarshland2"),TEXT("SFX_ArrivalMarshland2")},
        {TEXT("ArrivalForest"),TEXT("SFX_ArrivalForest")},
        {TEXT("ArrivalGraveyard"),TEXT("SFX_ArrivalGraveyard")},
        {TEXT("ArrivalHills"),TEXT("SFX_ArrivalHills")},
        {TEXT("ArrivalRest"),TEXT("SFX_ArrivalRest2")},
        {TEXT("ArrivalMarshland"),TEXT("SFX_ArrivalMarshland")},
        {TEXT("ArrivalVillager"),TEXT("SFX_ArrivalVillager")},
        {TEXT("TravelFootsteps"),TEXT("SFX_TravelStart_Footsteps")},
        {TEXT("PlayerFootsteps"),TEXT("SFX_Player_Footsteps")},
        {TEXT("BiomeFootstep1"),TEXT("SFX_Playet_Footstep1")},
        {TEXT("BiomeFootstep2"),TEXT("SFX_Playet_Footstep2")},
        {TEXT("BiomeFootstep3"),TEXT("SFX_Playet_Footstep3")},
        {TEXT("BiomeDay"),TEXT("SFX_ENV_Biome_GraveyardDay")},
        {TEXT("BiomeNight"),TEXT("SFX_ENV_Biome_GraveyardNight")},
        {TEXT("BiomeCrickets"),TEXT("SFX_OS_Crickets")},
        {TEXT("BiomeWindCemetery"),TEXT("SFX_OS_WindCemetery")},
        {TEXT("BiomeWindLight"),TEXT("SFX_OS_WindLight")},
        {TEXT("BiomeWindMedium"),TEXT("SFX_OS_WindMedium")},
        {TEXT("BiomeWindHarsh"),TEXT("SFX_OS_WindHarsh")},
        {TEXT("BiomeWindMax"),TEXT("SFX_OS_WindMax")},
        {TEXT("TimeSpent"),TEXT("SFX_TimeDown")},
        {TEXT("Rooster"),TEXT("SFX_Rooster")},
        {TEXT("AmbienceDay"),TEXT("SFX_ENV_CountrysideAmbienceDay")},
        {TEXT("AmbienceNight"),TEXT("SFX_ENV_CountrySideAmbienceNight")},
        {TEXT("AmbienceDay2"),TEXT("SFX_ENV_CountrysideAmbienceDay2")},
        {TEXT("AmbienceNight2"),TEXT("SFX_ENV_CountrySideAmbienceNight2")},
        {TEXT("Rain"),TEXT("SFX_ENV_Rain")},
        {TEXT("Victory"),TEXT("SFX_VictoryJingle")},
    };
    for (const auto& Entry : Files)
    {
        const FString Path = FString::Printf(TEXT("/Game/RomanianPCG/Audio/SFX/%s.%s"), Entry.Value, Entry.Value);
        ConstructorHelpers::FObjectFinder<USoundBase> Asset(*Path);
        if (Asset.Succeeded()) Cues.Add(Entry.Key, Asset.Object);
    }
}

void UBoardSfxBank::Play(const UObject* WorldContext, FName Cue)
{
    if (!WorldContext) return;
    const UBoardSfxBank* Bank = GetDefault<UBoardSfxBank>();
    if (const TObjectPtr<USoundBase>* Sound = Bank->Cues.Find(Cue))
        if (*Sound)
        {
            // Frequent hover sounds should sit below clicks, alerts and arrivals.
            const float Volume=Cue==TEXT("UIHover") ? .65f : Cue==TEXT("UIAccept") ? .85f
                : Cue.ToString().StartsWith(TEXT("BiomeWind")) ? .82f : 1.f;
            const UBoardAudioSettings* Audio=GetAudioSettings(WorldContext);
            const float UserVolume=Audio ? Audio->GetVolume(CategoryForCue(Cue)) : 1.f;
            UGameplayStatics::PlaySound2D(WorldContext,Sound->Get(),Volume*UserVolume);
        }
}

UAudioComponent* UBoardSfxBank::PlayTracked(const UObject* WorldContext, FName Cue)
{
    if (!WorldContext) return nullptr;
    const UBoardSfxBank* Bank=GetDefault<UBoardSfxBank>();
    const TObjectPtr<USoundBase>* Sound=Bank->Cues.Find(Cue);
    if (!Sound || !*Sound) return nullptr;
    UBoardAudioSettings* Audio=GetAudioSettings(WorldContext);
    const EBoardAudioCategory Category=CategoryForCue(Cue);
    const float UserVolume=Audio ? Audio->GetVolume(Category) : 1.f;
    UAudioComponent* Component=UGameplayStatics::SpawnSound2D(WorldContext,Sound->Get(),UserVolume,1.f,0.f,nullptr,false,true);
    if(Audio) Audio->RegisterComponent(Component,Category,1.f);
    return Component;
}

UAudioComponent* UBoardSfxBank::StartLoop(const UObject* WorldContext, FName Cue, float Volume)
{
    if (!WorldContext) return nullptr;
    const UBoardSfxBank* Bank = GetDefault<UBoardSfxBank>();
    const TObjectPtr<USoundBase>* Found = Bank->Cues.Find(Cue);
    USoundWave* Wave = Found ? Cast<USoundWave>(Found->Get()) : nullptr;
    if (!Wave) return nullptr;
    UBoardAudioSettings* Audio=GetAudioSettings(WorldContext);
    Wave->bLooping = true;
    UAudioComponent* Component=UGameplayStatics::SpawnSound2D(WorldContext,Wave,
        Volume*(Audio ? Audio->GetVolume(EBoardAudioCategory::Ambience) : 1.f),1.f,0.f,nullptr,true,true);
    if(Audio) Audio->RegisterComponent(Component,EBoardAudioCategory::Ambience,Volume);
    return Component;
}

UAudioComponent* UBoardSfxBank::StartFootsteps(const UObject* WorldContext)
{
    if (!WorldContext) return nullptr;
    const UBoardSfxBank* Bank = GetDefault<UBoardSfxBank>();
    const TObjectPtr<USoundBase>* Found = Bank->Cues.Find(TEXT("TravelFootsteps"));
    USoundWave* Footsteps = Found ? Cast<USoundWave>(Found->Get()) : nullptr;
    if (!Footsteps) return nullptr;
    // Loop only while the board pawn is moving. The controller stops the audio component at arrival.
    UBoardAudioSettings* Audio=GetAudioSettings(WorldContext);
    Footsteps->bLooping = true;
    constexpr float AuthoredVolume=.55f;
    UAudioComponent* Component=UGameplayStatics::SpawnSound2D(WorldContext,Footsteps,
        AuthoredVolume*(Audio ? Audio->GetVolume(EBoardAudioCategory::Sfx) : 1.f),1.f,0.f,nullptr,true,true);
    if(Audio) Audio->RegisterComponent(Component,EBoardAudioCategory::Sfx,AuthoredVolume);
    return Component;
}
