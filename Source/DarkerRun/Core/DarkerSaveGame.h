#pragma once

#include "CoreMinimal.h"
#include "Extraction/DarkerRunTypes.h"
#include "GameFramework/SaveGame.h"
#include "DarkerSaveGame.generated.h"

UCLASS()
class DARKERRUN_API UDarkerSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    // Legacy A/B saves omitted this field when it matched the original class default.
    UPROPERTY(SaveGame) int32 SaveVersion = 2;
    UPROPERTY(SaveGame) int64 Generation = 0;
    UPROPERTY(SaveGame) FGuid Revision;
    UPROPERTY(SaveGame) int32 HideoutTier = 1;
    UPROPERTY(SaveGame) int32 Gold = 100;
    UPROPERTY(SaveGame) int32 Sigils = 0;
    UPROPERTY(SaveGame) TArray<FString> SettledRunIds;
    UPROPERTY(SaveGame) FDarkerInventoryState Inventory;
    UPROPERTY(SaveGame) FDarkerActiveRun ActiveRun;
    UPROPERTY(SaveGame) FDarkerRunReceipt LastReceipt;
    UPROPERTY(SaveGame) TArray<FName> UnlockedWhetblades;
    UPROPERTY(SaveGame) TArray<FName> UnlockedBossBlueprints;

    bool InitializeInventoryFromLegacy();
    bool MigrateToCurrent();
    void UpdateStatistics();
    bool Validate() const;
    int32 PlayerMaxHealth() const;
    bool ApplyHideoutUpgrade(FString& Error);
    static FIntPoint UpgradeCost(int32 Tier);
    FIntPoint GetSafePouchDimensions() const;
    static FIntPoint GetSafePouchDimensions(int32 Tier);
};
