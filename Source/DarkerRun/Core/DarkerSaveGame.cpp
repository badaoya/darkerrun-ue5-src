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
    SaveVersion = 2;
    UpdateStatistics();
    return true;
}

void UDarkerSaveGame::UpdateStatistics()
{
    Gold = Inventory.CountOwned(TEXT("currency_gold"));
    Sigils = Inventory.CountOwned(TEXT("sigil_hearth")) + Inventory.CountOwned(TEXT("sigil_ward"));
}

bool UDarkerSaveGame::Validate() const
{
    if (SaveVersion != 2 || HideoutTier < 1 || HideoutTier > 3 || !Inventory.IsValid(GetSafePouchDimensions()))
        return false;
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
    return 100 + DarkerCrafting::EquipmentBonuses(Inventory).BonusHealth;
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
