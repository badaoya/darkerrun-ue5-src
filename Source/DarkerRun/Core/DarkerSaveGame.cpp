#include "Core/DarkerSaveGame.h"
#include "Core/DarkerGameInstance.h"
#include "Items/DarkerCraftingCatalog.h"

bool UDarkerSaveGame::InitializeInventoryFromLegacy()
{
    HideoutTier = FMath::Clamp(HideoutTier, 1, 3);
    Inventory.Pouch.Dimensions = GetSafePouchDimensions();
    auto Deposit = [this](FName Id, int32 Count)
    {
        auto& Stash = Inventory.Stash;
        while (Count > 0)
        {
            const int32 Batch = FMath::Min(Count, DarkerItems::Find(Id)->MaxStack);
            if (!Stash.Insert(DarkerItems::Create(Id, Batch)))
                return false;
            Count -= Batch;
        }
        return true;
    };
    FString Error;
    if (!Deposit(TEXT("currency_gold"), Gold) || !Deposit(TEXT("sigil_hearth"), Sigils)
        || !Inventory.AddStarter(Error)
        || !Inventory.Equipment.Insert(DarkerItems::Create(TEXT("t1_cloth_tunic"))))
        return false;
    // Populate the legacy inventory once, then use the same v2 conversion as a journaled save.
    const FIntPoint Chest = FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot::Chest);
    for (auto& Entry : Inventory.Equipment.Entries)
        if (Entry.Cell == Chest)
            Entry.Cell = FIntPoint(2, 0);
    Inventory.Equipment.Dimensions = FIntPoint(3, 1);
    SaveVersion = 2;
    UpdateStatistics();
    return MigrateToCurrent();
}

bool UDarkerSaveGame::MigrateToCurrent()
{
    if (SaveVersion == 1)
        return InitializeInventoryFromLegacy();
    if (SaveVersion == 3)
        return Validate();
    if (SaveVersion != 2)
        return false;

    auto TranslateAffixes = [](FDarkerItemInstance& Item)
    {
        for (auto& Affix : Item.Affixes)
            if (Affix.Id == TEXT("block_stamina_cost"))
                Affix.Id = TEXT("guard_poise_cost");
    };
    auto TranslateInventory = [&TranslateAffixes](FDarkerInventoryState& State)
    {
        auto& Equipment = State.Equipment;
        // UE omits dimensions equal to the old default. Such fields inherit the current 8x1 default.
        if (Equipment.Dimensions != FIntPoint(3, 1) && Equipment.Dimensions != FIntPoint(8, 1))
            return false;
        constexpr EDarkerEquipSlot LegacySlots[] = {
            EDarkerEquipSlot::MainHand, EDarkerEquipSlot::OffHand, EDarkerEquipSlot::Chest};
        for (auto& Entry : Equipment.Entries)
        {
            if (Entry.Cell.Y != 0 || Entry.Cell.X < 0 || Entry.Cell.X >= UE_ARRAY_COUNT(LegacySlots))
                return false;
            Entry.Cell = FDarkerInventoryContainer::SlotToCell(LegacySlots[Entry.Cell.X]);
        }
        Equipment.Dimensions = FIntPoint(8, 1);
        for (auto* Container : {&State.Backpack, &State.Pouch, &State.Stash, &Equipment, &State.Loot})
            for (auto& Entry : Container->Entries)
                TranslateAffixes(Entry.Item);
        for (auto& Corpse : State.Corpses)
            for (auto& Entry : Corpse.Value.Contents.Entries)
                TranslateAffixes(Entry.Item);
        return true;
    };
    if (!TranslateInventory(Inventory) || !TranslateInventory(ActiveRun.Before))
        return false;
    for (auto* Items : {&LastReceipt.BroughtBack, &LastReceipt.Lost, &LastReceipt.Protected})
        for (auto& Item : *Items)
            TranslateAffixes(Item);
    SaveVersion = 3;
    return Validate();
}

void UDarkerSaveGame::UpdateStatistics()
{
    Gold = Inventory.CountOwned(TEXT("currency_gold"));
    Sigils = Inventory.CountOwned(TEXT("sigil_hearth")) + Inventory.CountOwned(TEXT("sigil_ward"));
}

bool UDarkerSaveGame::Validate() const
{
    if (SaveVersion != 3 || HideoutTier < 1 || HideoutTier > 3 || !Inventory.IsValid(GetSafePouchDimensions()))
        return false;
    TSet<FName> SeenUnlocks;
    for (const FName Id : UnlockedWhetblades)
    {
        const auto* Definition = DarkerItems::Find(Id);
        if (!Definition || Definition->Category != EDarkerItemCategory::Whetblade || SeenUnlocks.Contains(Id))
            return false;
        SeenUnlocks.Add(Id);
    }
    for (const FName Id : UnlockedBossBlueprints)
    {
        const auto* Definition = DarkerItems::Find(Id);
        if (!Definition || !Definition->bBossWeapon || SeenUnlocks.Contains(Id))
            return false;
        SeenUnlocks.Add(Id);
    }
    if (Gold != Inventory.CountOwned(TEXT("currency_gold"))
        || Sigils != Inventory.CountOwned(TEXT("sigil_hearth")) + Inventory.CountOwned(TEXT("sigil_ward")))
        return false;
    if (LastReceipt.RunId.IsValid() != (LastReceipt.Result != EDarkerReturn::None)
        || (LastReceipt.RunId.IsValid() && !SettledRunIds.Contains(LastReceipt.RunId.ToString())))
        return false;
    if (!ActiveRun.IsActive())
        return Inventory.Loot.Entries.IsEmpty() && Inventory.Corpses.IsEmpty();
    return DarkerMaps::IsOpen(ActiveRun.Map)
        && !SettledRunIds.Contains(ActiveRun.RunId.ToString())
        && ActiveRun.Health > 0 && ActiveRun.Health <= PlayerMaxHealth()
        && ActiveRun.Before.IsValid(GetSafePouchDimensions());
}

int32 UDarkerSaveGame::PlayerMaxHealth() const
{
    return FMath::RoundToInt(DarkerCrafting::EquipmentBonuses(Inventory).MaxHealth);
}

FIntPoint UDarkerSaveGame::UpgradeCost(int32 Tier)
{
    if (Tier == 1)
        return FIntPoint(2, 200);
    if (Tier == 2)
        return FIntPoint(4, 500);
    return FIntPoint::ZeroValue;
}

bool UDarkerSaveGame::ApplyHideoutUpgrade(FString& Error)
{
    const FIntPoint Cost = UpgradeCost(HideoutTier);
    if (ActiveRun.IsActive() || Cost.X == 0)
    {
        Error = TEXT("当前无法升级营地。");
        return false;
    }
    if (Gold < Cost.Y || Sigils < Cost.X)
    {
        Error = TEXT("铭纹或金币不足。");
        return false;
    }
    auto Upgraded = Inventory;
    const int32 Hearth = Upgraded.ConsumeOwned(TEXT("sigil_hearth"), Cost.X);
    if (Upgraded.ConsumeOwned(TEXT("sigil_ward"), Cost.X - Hearth) + Hearth != Cost.X
        || Upgraded.ConsumeOwned(TEXT("currency_gold"), Cost.Y) != Cost.Y)
    {
        Error = TEXT("材料数量已变化，请重试。");
        return false;
    }
    ++HideoutTier;
    Upgraded.Pouch.Dimensions = GetSafePouchDimensions();
    ++Upgraded.Pouch.Version;
    Inventory = MoveTemp(Upgraded);
    UpdateStatistics();
    Error.Reset();
    return true;
}

FIntPoint UDarkerSaveGame::GetSafePouchDimensions() const
{
    return GetSafePouchDimensions(HideoutTier);
}

FIntPoint UDarkerSaveGame::GetSafePouchDimensions(int32 Tier)
{
    switch (FMath::Clamp(Tier, 1, 3))
    {
    case 1: return FIntPoint(2, 2);
    case 2: return FIntPoint(2, 3);
    default: return FIntPoint(3, 3);
    }
}
