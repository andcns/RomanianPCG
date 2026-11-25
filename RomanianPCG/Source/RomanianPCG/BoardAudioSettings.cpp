#include "BoardAudioSettings.h"
#include "Components/AudioComponent.h"
#include "Misc/ConfigCacheIni.h"

void UBoardAudioSettings::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    GConfig->GetFloat(TEXT("ARRH.Audio"),TEXT("Sfx"),SfxVolume,GGameUserSettingsIni);
    GConfig->GetFloat(TEXT("ARRH.Audio"),TEXT("Music"),MusicVolume,GGameUserSettingsIni);
    GConfig->GetFloat(TEXT("ARRH.Audio"),TEXT("Ambience"),AmbienceVolume,GGameUserSettingsIni);
    SfxVolume=FMath::Clamp(SfxVolume,0.f,1.f);
    MusicVolume=FMath::Clamp(MusicVolume,0.f,1.f);
    AmbienceVolume=FMath::Clamp(AmbienceVolume,0.f,1.f);
}
float UBoardAudioSettings::GetVolume(EBoardAudioCategory Category) const
{
    switch(Category)
    {
    case EBoardAudioCategory::Music:return MusicVolume;
    case EBoardAudioCategory::Ambience:return AmbienceVolume;
    default:return SfxVolume;
    }
}
void UBoardAudioSettings::SetVolume(EBoardAudioCategory Category,float Value)
{
    Value=FMath::Clamp(Value,0.f,1.f);
    const TCHAR* Name=TEXT("Sfx");
    switch(Category)
    {
    case EBoardAudioCategory::Music:MusicVolume=Value;Name=TEXT("Music");break;
    case EBoardAudioCategory::Ambience:AmbienceVolume=Value;Name=TEXT("Ambience");break;
    default:SfxVolume=Value;break;
    }
    GConfig->SetFloat(TEXT("ARRH.Audio"),Name,Value,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
    RefreshActiveComponents(Category);
}
void UBoardAudioSettings::RegisterComponent(UAudioComponent* Component,EBoardAudioCategory Category,float AuthoredVolume)
{
    if(!Component) return;
    Registered.RemoveAll([](const FBoardRegisteredAudio& Entry){return !Entry.Component.IsValid();});
    for(FBoardRegisteredAudio& Entry:Registered)
        if(Entry.Component.Get()==Component)
        {
            Entry.Category=Category;
            Entry.AuthoredVolume=AuthoredVolume;
            return;
        }
    FBoardRegisteredAudio Entry;
    Entry.Component=Component;
    Entry.Category=Category;
    Entry.AuthoredVolume=AuthoredVolume;
    Registered.Add(Entry);
}
void UBoardAudioSettings::UpdateAuthoredVolume(UAudioComponent* Component,float AuthoredVolume)
{
    for(FBoardRegisteredAudio& Entry:Registered)
        if(Entry.Component.Get()==Component)
        {
            Entry.AuthoredVolume=AuthoredVolume;
            return;
        }
}
void UBoardAudioSettings::RefreshActiveComponents(EBoardAudioCategory Category)
{
    Registered.RemoveAll([](const FBoardRegisteredAudio& Entry){return !Entry.Component.IsValid();});
    const float UserVolume=GetVolume(Category);
    for(const FBoardRegisteredAudio& Entry:Registered)
        if(Entry.Category==Category && Entry.Component.IsValid())
            Entry.Component->SetVolumeMultiplier(Entry.AuthoredVolume*UserVolume);
}