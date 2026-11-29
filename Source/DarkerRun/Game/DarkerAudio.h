#pragma once

#include "CoreMinimal.h"

namespace DarkerAudio
{
    void Play(const UObject* Context, const TCHAR* Cue, bool bAcrossTravel = false);
    void PlayAt(const UObject* Context, const TCHAR* Cue, FVector Point);
}
