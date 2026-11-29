#include "Game/DarkerAudio.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
USoundBase* FindCue(const TCHAR* Cue)
{
    return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/DuelAudio/SFX/%s.%s"), Cue, Cue));
}
}

void DarkerAudio::Play(const UObject* Context, const TCHAR* Cue, bool bAcrossTravel)
{
    if (!Context->GetWorld()) return;
    if (auto* Audio = FindCue(Cue))
        UGameplayStatics::SpawnSound2D(Context, Audio, 1.f, 1.f, 0.f, nullptr, bAcrossTravel);
}

void DarkerAudio::PlayAt(const UObject* Context, const TCHAR* Cue, FVector Point)
{
    if (auto* Audio = FindCue(Cue))
        UGameplayStatics::PlaySoundAtLocation(Context, Audio, Point);
}
