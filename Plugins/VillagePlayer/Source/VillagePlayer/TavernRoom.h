#pragma once

#include "CoreMinimal.h"

class UWorld;

struct FTavernRoom
{
    static FTransform StartTransform();
    static FVector DepartureLocation();
    static void Furnish(UWorld* World);
};
