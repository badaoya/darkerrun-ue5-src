#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "DarkerSaveGame.generated.h"

UCLASS()
class DARKERRUN_API UDarkerSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 SaveVersion = 1;
    UPROPERTY(SaveGame) int32 HideoutTier = 1;
    UPROPERTY(SaveGame) int32 Gold = 100;
    UPROPERTY(SaveGame) int32 Sigils = 0;
    UPROPERTY(SaveGame) TArray<FString> SettledRunIds;

    FIntPoint GetSafePouchDimensions() const;
    static FIntPoint GetSafePouchDimensions(int32 Tier);
};
