#pragma once

#include "CoreMinimal.h"

class UDarkerSaveGame;

class FDarkerSaveSlots
{
public:
    explicit FDarkerSaveSlots(FString InDirectory) : Directory(MoveTemp(InDirectory)) {}
    UDarkerSaveGame* ReadLatest(bool* bMigrated = nullptr) const;
    bool HasGenerationFiles() const;
    FString LegacyPath() const;
    UDarkerSaveGame* ReadLegacy() const;
    bool Write(UDarkerSaveGame& Save, int64 ExpectedGeneration, FGuid ExpectedRevision) const;

private:
    FString PathFor(int64 Generation) const;
    UDarkerSaveGame* Read(const FString& Path, int64 SlotParity, bool& bMigrated) const;
    FString Directory;
};
