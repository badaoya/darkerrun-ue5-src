#pragma once

#include "Items/DarkerItemCatalog.h"
#include "DarkerInventoryContainer.generated.h"

UENUM()
enum class EDarkerContainer : uint8 { Backpack, Pouch, Stash, Equipment, Loot };

USTRUCT()
struct FDarkerGridEntry
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FDarkerItemInstance Item;
    UPROPERTY(SaveGame) FIntPoint Cell = FIntPoint::ZeroValue;
    UPROPERTY(SaveGame) bool bRotated = false;

    FIntPoint Size(bool bEquipment = false) const;
};

USTRUCT()
struct FDarkerInventoryContainer
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FIntPoint Dimensions = FIntPoint(1, 1);
    UPROPERTY(SaveGame) TArray<FDarkerGridEntry> Entries;
    UPROPERTY(SaveGame) int64 Version = 0;
    UPROPERTY(SaveGame) bool bEquipment = false;

    FDarkerInventoryContainer() = default;
    explicit FDarkerInventoryContainer(FIntPoint InSize, bool bInEquipment = false)
        : Dimensions(InSize), bEquipment(bInEquipment) {}

    const FDarkerGridEntry* Find(const FGuid& Id) const;
    const FDarkerGridEntry* At(FIntPoint Cell) const;
    const FDarkerGridEntry* AtSlot(EDarkerEquipSlot Slot) const { return At(SlotToCell(Slot)); }
    static FIntPoint SlotToCell(EDarkerEquipSlot Slot);
    static EDarkerEquipSlot CellToSlot(int32 Cell);
    bool CanEquipInSlot(const FDarkerItemDefinition& Item, EDarkerEquipSlot Slot) const;
    bool IsOffHandLocked() const;
    bool CanPlace(const FDarkerGridEntry& Entry) const;
    bool Insert(const FDarkerItemInstance& Item, bool bPreferRotated = false);
    int32 Count(FName Id) const;
    float Weight() const;
    int32 Consume(FName Id, int32 Count);
};

USTRUCT()
struct FDarkerCorpseLoot
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;
    UPROPERTY(SaveGame) FDarkerInventoryContainer Contents = FDarkerInventoryContainer(FIntPoint(6, 4));
};

USTRUCT()
struct FDarkerInventoryState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FDarkerInventoryContainer Backpack = FDarkerInventoryContainer(FIntPoint(6, 5));
    UPROPERTY(SaveGame) FDarkerInventoryContainer Pouch = FDarkerInventoryContainer(FIntPoint(2, 2));
    UPROPERTY(SaveGame) FDarkerInventoryContainer Stash = FDarkerInventoryContainer(FIntPoint(10, 10));
    UPROPERTY(SaveGame) FDarkerInventoryContainer Equipment = FDarkerInventoryContainer(FIntPoint(8, 1), true);
    UPROPERTY(SaveGame) FDarkerInventoryContainer Loot = FDarkerInventoryContainer(FIntPoint(6, 4));
    UPROPERTY(SaveGame) TMap<FName, FDarkerCorpseLoot> Corpses;
    FName SelectedCorpse;

    const FDarkerInventoryContainer& Get(EDarkerContainer Kind) const;
    FDarkerInventoryContainer& Get(EDarkerContainer Kind);
    bool Move(EDarkerContainer From, EDarkerContainer To, FGuid Id, FIntPoint Cell, bool bRotated, FString& Error);
    bool QuickMove(EDarkerContainer From, EDarkerContainer To, FGuid Id, FString& Error);
    bool ResolveReliquary(EDarkerContainer From, FGuid Id, bool bFieldBreak, bool bExpedition, FString& Error);
    bool IsValid(FIntPoint PouchDimensions) const;
    bool HasMainHand() const;
    bool HasOffHand() const;
    float CarriedWeight() const;
    float MovementMultiplier() const;
    float DodgeMultiplier() const;
    bool HasEquippedTalisman(FName Id) const;
    int32 CountOwned(FName Id) const;
    int32 ConsumeOwned(FName Id, int32 Count);
    bool AddStarter(FString& Error);
    void SeedLoot();
};
