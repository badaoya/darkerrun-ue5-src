#pragma once

#include "Items/DarkerInventoryContainer.h"
#include "DarkerRunTypes.generated.h"

UENUM()
enum class EDarkerMap : uint8 { Hideout, DepthsBelow, ChurchVillage, Multistory, Prison, Unknown };

UENUM()
enum class EDarkerReturn : uint8 { None, Victory, Defeat };

USTRUCT()
struct FDarkerActiveRun
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid RunId;
    UPROPERTY(SaveGame) EDarkerMap Map = EDarkerMap::Unknown;
    UPROPERTY(SaveGame) FDarkerInventoryState Before;
    UPROPERTY(SaveGame) int32 Health = 100;

    bool IsActive() const { return RunId.IsValid(); }
};

USTRUCT()
struct FDarkerRunReceipt
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid RunId;
    UPROPERTY(SaveGame) EDarkerReturn Result = EDarkerReturn::None;
    UPROPERTY(SaveGame) bool bPending = false;
    UPROPERTY(SaveGame) TArray<FDarkerItemInstance> BroughtBack;
    UPROPERTY(SaveGame) TArray<FDarkerItemInstance> Lost;
    UPROPERTY(SaveGame) TArray<FDarkerItemInstance> Protected;
    UPROPERTY(SaveGame) int32 SealedCount = 0;
    UPROPERTY(SaveGame) int32 TotalValue = 0;
    UPROPERTY(SaveGame) int32 BackpackRemainder = 0;
};
