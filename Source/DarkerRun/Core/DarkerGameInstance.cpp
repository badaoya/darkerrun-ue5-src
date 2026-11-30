#include "Core/DarkerGameInstance.h"
#include "Algo/Find.h"
#include "Core/DarkerSaveGame.h"
#include "Extraction/DarkerSaveSlots.h"
#include "Game/DarkerAudio.h"
#include "Items/DarkerCraftingCatalog.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

FName DarkerMaps::Package(EDarkerMap Map)
{
    switch (Map)
    {
    case EDarkerMap::Hideout: return TEXT("/Game/Hideout/Maps/Hideout");
    case EDarkerMap::DepthsBelow: return TEXT("/Game/DepthsBelow/Maps/Map_Main");
    case EDarkerMap::ChurchVillage: return TEXT("/Game/Medieval/Scene/FC_Map_Medieval");
    case EDarkerMap::Multistory: return TEXT("/Game/MultistoryDungeons/Scenes/First-Person_Demo_V2");
    case EDarkerMap::Prison: return TEXT("/Game/Prison/L_level/L_prison");
    default: return NAME_None;
    }
}

EDarkerMap DarkerMaps::Identify(const FString& PackageName)
{
    const FString Level = UWorld::RemovePIEPrefix(FPackageName::GetShortName(PackageName));
    for (const EDarkerMap Map : {EDarkerMap::Hideout, EDarkerMap::DepthsBelow, EDarkerMap::ChurchVillage,
        EDarkerMap::Multistory, EDarkerMap::Prison})
    {
        if (Level == FPackageName::GetShortName(Package(Map).ToString()))
            return Map;
    }
    return EDarkerMap::Unknown;
}

bool DarkerMaps::IsOpen(EDarkerMap Map)
{
    return Map == EDarkerMap::DepthsBelow || Map == EDarkerMap::ChurchVillage
        || Map == EDarkerMap::Multistory || Map == EDarkerMap::Prison;
}

void UDarkerGameInstance::Init()
{
    Super::Init();
    const TCHAR* Command = FCommandLine::Get();
#if !UE_BUILD_SHIPPING
    bLegacyQA = FParse::Param(Command, TEXT("DarkerM1QA"));
    const bool bM2QA = FParse::Param(Command, TEXT("DarkerM2QA"));
    const bool bM3QA = FParse::Param(Command, TEXT("DarkerM3QA"));
    const bool bM4QA = FParse::Param(Command, TEXT("DarkerM4QA"));
    const bool bM7QA = FParse::Param(Command, TEXT("DarkerM7QA"));
    if (FParse::Param(Command, TEXT("DarkerM8QA")))
    {
        FString Profile;
        if (FParse::Value(Command, TEXT("M8Profile="), Profile)
            && Profile.StartsWith(TEXT("m8-")) && FPaths::GetCleanFilename(Profile) == Profile
            && FPaths::MakeValidFileName(Profile) == Profile)
            SaveDirectory = FPaths::ProjectSavedDir() / TEXT("M8/Profiles") / Profile;
        else bTransient = true;
    }
    else if (bM7QA)
    {
        FString Profile;
        if (FParse::Value(Command, TEXT("M7Profile="), Profile)
            && Profile.StartsWith(TEXT("m7-")) && FPaths::GetCleanFilename(Profile) == Profile
            && FPaths::MakeValidFileName(Profile) == Profile)
            SaveDirectory = FPaths::ProjectDir() / TEXT("Saved/M7/Profiles") / Profile;
        else bTransient = true;
    }
    else if (bM2QA || bM3QA || bM4QA)
    {
        // A QA launch may never fall through to the production save directory.
        FString Profile;
        const TCHAR* ProfileArgument = bM4QA ? TEXT("M4Profile=") : (bM3QA ? TEXT("M3Profile=") : TEXT("M2Profile="));
        const TCHAR* Prefix = bM4QA ? TEXT("m4-") : (bM3QA ? TEXT("m3-") : TEXT("m2-"));
        if (FParse::Value(Command, ProfileArgument, Profile)
            && FPaths::GetCleanFilename(Profile) == Profile && Profile.StartsWith(Prefix)
            && FPaths::MakeValidFileName(Profile) == Profile)
            SaveDirectory = FPaths::ProjectDir()
                / (bM4QA ? TEXT("Saved/M4/Profiles") : (bM3QA ? TEXT("Saved/M3/Profiles") : TEXT("Saved/M2/Profiles"))) / Profile;
        else
            bTransient = true;
    }
#endif
    bTransient = bTransient || bLegacyQA || FParse::Param(Command, TEXT("DarkerTransientSave"));
    if (SaveDirectory.IsEmpty())
        SaveDirectory = FPaths::ProjectSavedDir() / TEXT("SaveGames");

    const FDarkerSaveSlots Slots(SaveDirectory);
    bool bMigrated = false;
    if (!bTransient)
        Progress = Slots.ReadLatest(&bMigrated);
    if (Progress)
    {
        bCanWriteProgress = true;
        if (bMigrated)
        {
            FString Error;
            if (!Commit(CopyProgress(), Error))
                UE_LOG(LogTemp, Warning, TEXT("M6 migration could not publish; source generation retained: %s"), *Error);
        }
        UE_LOG(LogTemp, Display, TEXT("M2 save loaded generation=%lld tier=%d"), Progress->Generation, Progress->HideoutTier);
        return;
    }

    if (!bTransient && Slots.HasGenerationFiles())
    {
        Progress = NewObject<UDarkerSaveGame>(this);
        UE_LOG(LogTemp, Warning, TEXT("DarkerRun has no intact M2 generation. Existing slots are preserved."));
        return;
    }

    const bool bLegacyExists = !bTransient && IFileManager::Get().FileExists(*Slots.LegacyPath());
    if (bLegacyExists)
        Progress = Slots.ReadLegacy();
    bCanWriteProgress = Progress != nullptr;
    if (!Progress)
    {
        Progress = NewObject<UDarkerSaveGame>(this);
        bCanWriteProgress = !bLegacyExists && Progress->InitializeInventoryFromLegacy();
    }
    if (!bLegacyExists && !bLegacyQA && !FParse::Param(Command, TEXT("DarkerM2QA")) && bCanWriteProgress)
        Progress->Inventory.Stash.Insert(DarkerItems::Create(TEXT("t2_battle_axe")));

    if (bCanWriteProgress && !bTransient)
    {
        FString Error;
        if (!Commit(CopyProgress(), Error))
            UE_LOG(LogTemp, Warning, TEXT("M2 initial save: %s"), *Error);
    }
}

UDarkerSaveGame* UDarkerGameInstance::CopyProgress()
{
    auto* Candidate = DuplicateObject<UDarkerSaveGame>(Progress, this);
    Candidate->Inventory.SelectedCorpse = Progress->Inventory.SelectedCorpse;
    return Candidate;
}

bool UDarkerGameInstance::Commit(UDarkerSaveGame* Candidate, FString& Error)
{
    if (!bCanWriteProgress || !Candidate || Progress->Generation == MAX_int64)
    {
        Error = TEXT("存档不可写，操作已取消。");
        return false;
    }
    Candidate->UpdateStatistics();
    if (Candidate->ActiveRun.IsActive())
        Candidate->ActiveRun.Health = FMath::Min(Candidate->ActiveRun.Health, Candidate->PlayerMaxHealth());
    Candidate->Generation = Progress->Generation + 1;
    Candidate->Revision = FGuid::NewGuid();
    if (!Candidate->Validate() || (!bTransient
        && !FDarkerSaveSlots(SaveDirectory).Write(*Candidate, Progress->Generation, Progress->Revision)))
    {
        Error = TEXT("无法验证存档，操作未提交。请重试。");
        return false;
    }
    Progress = Candidate;
    Error.Reset();
    return true;
}

const FDarkerInventoryState& UDarkerGameInstance::GetInventory() const { return Progress->Inventory; }
int32 UDarkerGameInstance::GetSavedHideoutTier() const { return FMath::Clamp(Progress->HideoutTier, 1, 3); }
int32 UDarkerGameInstance::GetHideoutTier() const { return PreviewTier ? PreviewTier : GetSavedHideoutTier(); }
FIntPoint UDarkerGameInstance::GetSafePouchDimensions() const { return UDarkerSaveGame::GetSafePouchDimensions(GetHideoutTier()); }

void UDarkerGameInstance::SetPreviewTier(int32 Tier)
{
    if (CurrentMap == EDarkerMap::Hideout)
        PreviewTier = FMath::Clamp(Tier, 0, 3);
}

void UDarkerGameInstance::EnterMap(EDarkerMap Map)
{
    CurrentMap = Map;
    PreviewTier = 0;
    ReturnResult = Map == EDarkerMap::Hideout ? Progress->LastReceipt.Result : EDarkerReturn::None;
    if (bLegacyQA && Map == EDarkerMap::Hideout)
        ReturnResult = LegacyReturnResult;
}

bool UDarkerGameInstance::IsExpedition() const
{
    return Progress->ActiveRun.IsActive() && CurrentMap == Progress->ActiveRun.Map;
}

bool UDarkerGameInstance::BeginRun(EDarkerMap Map, FString& Error)
{
    if (CurrentMap != EDarkerMap::Hideout || !DarkerMaps::IsOpen(Map) || Progress->ActiveRun.IsActive()
        || Progress->LastReceipt.bPending)
    {
        Error = TEXT("无法开启新探险，请先处理当前战局或结算。");
        return false;
    }
    auto* Candidate = CopyProgress();
    Candidate->ActiveRun.RunId = FGuid::NewGuid();
    Candidate->ActiveRun.Map = Map;
    Candidate->ActiveRun.Before = Candidate->Inventory;
    Candidate->ActiveRun.Health = Candidate->PlayerMaxHealth();
    Candidate->Inventory.SeedLoot();
    if (Map == EDarkerMap::Multistory || Map == EDarkerMap::Prison)
    {
        auto& Chest = Candidate->Inventory.Loot;
        Chest.Entries.Reset();
        Chest.Insert(DarkerItems::Create(TEXT("reliquary_silver")));
        Chest.Insert(DarkerItems::Create(TEXT("cons_bandage"), Map == EDarkerMap::Prison ? 3 : 2));
        Chest.Insert(DarkerItems::Create(TEXT("mat_iron_ore"), Map == EDarkerMap::Prison ? 3 : 2));
    }
    return Commit(Candidate, Error);
}

bool UDarkerGameInstance::SettleRun(FGuid Id, EDarkerReturn Result, FString& Error)
{
    const FString RunKey = Id.ToString();
    if (Id.IsValid() && Progress->SettledRunIds.Contains(RunKey))
    {
        Error = TEXT("本次探险已结算。");
        return false;
    }
    if (!IsExpedition() || Id != Progress->ActiveRun.RunId
        || (Result != EDarkerReturn::Victory && Result != EDarkerReturn::Defeat))
    {
        Error = TEXT("无法结算，战局编号无效。");
        return false;
    }

    auto* Candidate = CopyProgress();
    auto& Items = Candidate->Inventory;
    auto& Receipt = Candidate->LastReceipt;
    Receipt = FDarkerRunReceipt();
    Receipt.RunId = Id;
    Receipt.Result = Result;
    Receipt.bPending = true;

    if (Result == EDarkerReturn::Victory)
    {
        if (Items.HasEquippedTalisman(TEXT("tali_greed_scarab")))
        {
            static const FName GoldId(TEXT("currency_gold"));
            const int32 Earned = Items.CountOwned(GoldId) - Candidate->ActiveRun.Before.CountOwned(GoldId);
            int32 Bonus = FMath::Max(0, Earned / 5);
            while (Bonus > 0)
            {
                const auto Gold = DarkerItems::Create(GoldId, FMath::Min(Bonus, DarkerItems::Find(GoldId)->MaxStack));
                if (!Items.Backpack.Insert(Gold) && !Items.Pouch.Insert(Gold))
                    break;
                Bonus -= Gold.StackCount;
            }
        }
        TArray<FDarkerGridEntry> Remainder;
        for (const auto& Entry : Items.Backpack.Entries)
        {
            Receipt.BroughtBack.Add(Entry.Item);
            if (!Items.Stash.Insert(Entry.Item, Entry.bRotated))
                Remainder.Add(Entry);
        }
        Receipt.BackpackRemainder = Remainder.Num();
        if (Receipt.BroughtBack.Num() != Receipt.BackpackRemainder)
        {
            Items.Backpack.Entries = MoveTemp(Remainder);
            ++Items.Backpack.Version;
            ++Items.Stash.Version;
        }
        for (const auto& Entry : Items.Pouch.Entries)
            Receipt.BroughtBack.Add(Entry.Item);
        for (const auto& Item : Receipt.BroughtBack)
        {
            const auto* Definition = DarkerItems::Find(Item.ItemId);
            Receipt.SealedCount += Definition->Category == EDarkerItemCategory::Reliquary ? Item.StackCount : 0;
            Receipt.TotalValue += Definition->Value * Item.StackCount;
        }
    }
    else
    {
        for (auto* Container : {&Items.Equipment, &Items.Backpack})
        {
            for (const auto& Entry : Container->Entries)
                Receipt.Lost.Add(Entry.Item);
            if (!Container->Entries.IsEmpty())
            {
                Container->Entries.Reset();
                ++Container->Version;
            }
        }
        for (const auto& Entry : Items.Pouch.Entries)
            Receipt.Protected.Add(Entry.Item);
    }
    if (!Items.Loot.Entries.IsEmpty())
    {
        Items.Loot.Entries.Reset();
        ++Items.Loot.Version;
    }
    Items.Corpses.Reset();
    Items.SelectedCorpse = NAME_None;
    Candidate->SettledRunIds.Add(RunKey);
    Candidate->ActiveRun = FDarkerActiveRun();
    if (!Commit(Candidate, Error))
        return false;
    UE_LOG(LogTemp, Display, TEXT("M2 settled RunID=%s result=%d generation=%lld"), *RunKey, int32(Result), Progress->Generation);
    return true;
}

bool UDarkerGameInstance::AcknowledgeReceipt(FString& Error)
{
    if (!Progress->LastReceipt.bPending)
        return true;
    auto* Candidate = CopyProgress();
    Candidate->LastReceipt.bPending = false;
    return Commit(Candidate, Error);
}

bool UDarkerGameInstance::RecordHealth(int32 Health, FString& Error)
{
    if (!IsExpedition() || Health < 1 || Health > Progress->PlayerMaxHealth())
        return false;
    if (Health == Progress->ActiveRun.Health)
        return true;
    auto* Candidate = CopyProgress();
    Candidate->ActiveRun.Health = Health;
    return Commit(Candidate, Error);
}

bool UDarkerGameInstance::UseBandage(EDarkerContainer From, FGuid Id, int32 Health, FString& Error)
{
    const auto* Entry = Progress->Inventory.Get(From).Find(Id);
    if (!Entry || Entry->Item.ItemId != TEXT("cons_bandage"))
    {
        Error = TEXT("未找到随身绷带。");
        return false;
    }
    return ConsumeSupply(From, Id, Health, Error);
}

bool UDarkerGameInstance::ConsumeSupply(EDarkerContainer From, FGuid Id, int32 Health, FString& Error)
{
    if (!IsExpedition() || (From != EDarkerContainer::Backpack && From != EDarkerContainer::Pouch) || Health <= 0)
    {
        Error = TEXT("仅可在探险中使用随身补给。");
        return false;
    }
    auto* Candidate = CopyProgress();
    auto& Container = Candidate->Inventory.Get(From);
    const auto* Entry = Container.Find(Id);
    const FName Item = Entry ? Entry->Item.ItemId : NAME_None;
    const int32 Heal = Item == TEXT("cons_bandage") ? 30 : Item == TEXT("cons_crimson_flask") ? 70 : 0;
    static const TSet<FName> OtherSupplies = {TEXT("cons_blood_salve"), TEXT("cons_bolus_bleed"),
        TEXT("cons_bolus_frost"), TEXT("cons_bolus_rot"), TEXT("cons_grease_blood"),
        TEXT("cons_grease_frost"), TEXT("cons_grease_fire")};
    if (!Heal && !OtherSupplies.Contains(Item))
    {
        Error = TEXT("这件物品无法直接使用。");
        return false;
    }
    if (Heal && Health >= Candidate->PlayerMaxHealth())
    {
        Error = TEXT("生命已满。");
        return false;
    }
    const int32 Index = Entry - Container.Entries.GetData();
    if (--Container.Entries[Index].Item.StackCount == 0)
        Container.Entries.RemoveAt(Index);
    ++Container.Version;
    Candidate->ActiveRun.Health = FMath::Min(Candidate->PlayerMaxHealth(), Health + Heal);
    return Commit(Candidate, Error);
}

bool UDarkerGameInstance::CanAccess(EDarkerContainer Kind) const
{
    if (Kind == EDarkerContainer::Loot)
        return IsExpedition();
    if (Kind == EDarkerContainer::Stash)
        return CurrentMap == EDarkerMap::Hideout && !Progress->ActiveRun.IsActive();
    return CurrentMap == EDarkerMap::Hideout || IsExpedition();
}

void UDarkerGameInstance::SelectCorpse(FName Id)
{
    Progress->Inventory.SelectedCorpse = Id;
}

bool UDarkerGameInstance::RecordCorpse(FName Id, const FDarkerCorpseLoot& Loot, FString& Error)
{
    if (!IsExpedition() || Id.IsNone()) return false;
    if (Progress->Inventory.Corpses.Contains(Id)) return true;
    auto* Candidate = CopyProgress();
    Candidate->Inventory.Corpses.Add(Id, Loot);
    return Commit(Candidate, Error);
}

bool UDarkerGameInstance::MoveItem(EDarkerContainer From, EDarkerContainer To, FGuid Id, FIntPoint Cell,
    bool bRotated, FString& Error)
{
    if (!CanAccess(From) || !CanAccess(To))
    {
        Error = TEXT("当前无法访问这个容器。");
        return false;
    }
    auto* Candidate = CopyProgress();
    return Candidate->Inventory.Move(From, To, Id, Cell, bRotated, Error) && Commit(Candidate, Error);
}

bool UDarkerGameInstance::QuickMove(EDarkerContainer From, EDarkerContainer To, FGuid Id, FString& Error)
{
    if (!CanAccess(From) || !CanAccess(To))
    {
        Error = TEXT("当前无法访问这个容器。");
        return false;
    }
    auto* Candidate = CopyProgress();
    return Candidate->Inventory.QuickMove(From, To, Id, Error) && Commit(Candidate, Error);
}

bool UDarkerGameInstance::OpenReliquary(EDarkerContainer From, FGuid Id, FString& Error)
{
    if (!CanAccess(From))
    {
        Error = TEXT("当前无法操作这个封匣。");
        return false;
    }
    if (!IsExpedition() && Progress->ActiveRun.IsActive())
    {
        Error = TEXT("当前战局尚未结算，无法在营地开启封匣。");
        return false;
    }
    auto* Candidate = CopyProgress();
    const bool bField = IsExpedition();
    if (!Candidate->Inventory.ResolveReliquary(From, Id, bField, bField, Error) || !Commit(Candidate, Error))
        return false;
    DarkerAudio::Play(this, bField ? TEXT("Reliquary_Break") : TEXT("Reliquary_Open"));
    return true;
}

bool UDarkerGameInstance::ClaimStarter(FString& Error)
{
    if (CurrentMap != EDarkerMap::Hideout || Progress->ActiveRun.IsActive())
    {
        Error = TEXT("请在营地领取保底装备。");
        return false;
    }
    auto* Candidate = CopyProgress();
    return Candidate->Inventory.AddStarter(Error) && Commit(Candidate, Error);
}

bool UDarkerGameInstance::UpgradeHideout(FString& Error)
{
    if (CurrentMap != EDarkerMap::Hideout || Progress->ActiveRun.IsActive())
    {
        Error = TEXT("当前无法升级营地。");
        return false;
    }
    auto* Candidate = CopyProgress();
    if (!Candidate->ApplyHideoutUpgrade(Error) || !Commit(Candidate, Error))
        return false;
    PreviewTier = 0;
    DarkerAudio::Play(this, TEXT("Camp_Upgrade"));
    return true;
}

bool UDarkerGameInstance::ForgeItem(FName Product, FString& Error)
{
    auto* Candidate = CopyForgeProgress(Error);
    if (!Candidate || !DarkerCrafting::Forge(Candidate->Inventory, Candidate->HideoutTier, Product, Error)
        || !Commit(Candidate, Error))
        return false;
    DarkerAudio::Play(this, TEXT("Forge_Hit"));
    return true;
}

namespace
{
FDarkerGridEntry* FindOwnedEntry(FDarkerInventoryState& Inventory, FGuid Id, FDarkerInventoryContainer*& Container)
{
    for (auto* Owned : {&Inventory.Stash, &Inventory.Backpack, &Inventory.Pouch, &Inventory.Equipment})
        if (auto* Entry = Owned->Entries.FindByPredicate([Id](const auto& Entry) { return Entry.Item.InstanceId == Id; }))
        {
            Container = Owned;
            return Entry;
        }
    return nullptr;
}

bool PayForgeCost(FDarkerInventoryState& Inventory, FName Id, int32 Count)
{
    const int32 FromStash = Inventory.Stash.Consume(Id, Count);
    return FromStash + Inventory.Backpack.Consume(Id, Count - FromStash) == Count;
}

bool DeliverForgedWeapon(FDarkerInventoryState& Inventory, FName Weapon, FString& Error)
{
    const auto Item = DarkerItems::Create(Weapon);
    for (auto* Container : {&Inventory.Stash, &Inventory.Backpack})
        if (Container->Insert(Item))
        {
            ++Container->Version;
            return true;
        }
    Error = TEXT("仓库和背包空间不足。");
    return false;
}
}

UDarkerSaveGame* UDarkerGameInstance::CopyForgeProgress(FString& Error)
{
    if (CurrentMap == EDarkerMap::Hideout && !Progress->ActiveRun.IsActive())
        return CopyProgress();
    Error = TEXT("请在营地打造装备。");
    return nullptr;
}

bool UDarkerGameInstance::UpgradeItem(FGuid InstanceId, FString& OutError)
{
    auto* Candidate = CopyForgeProgress(OutError);
    if (!Candidate) return false;
    auto& Inventory = Candidate->Inventory;
    FDarkerInventoryContainer* Container = nullptr;
    auto* Entry = FindOwnedEntry(Inventory, InstanceId, Container);
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    const auto* Level = Entry ? DarkerCrafting::Upgrade(Entry->Item.UpgradeLevel + 1) : nullptr;
    if (!Definition || Definition->Category != EDarkerItemCategory::Weapon || !Level || Candidate->HideoutTier < Level->Tier)
    {
        OutError = TEXT("武器或营地等级不满足强化条件。");
        return false;
    }
    const int32 Gold = DarkerCrafting::UpgradeGoldCost(*Level,
        Candidate->UnlockedWhetblades.Contains(TEXT("whetblade_somber")));
    // Cost removal can invalidate pointers into the weapon's container.
    if (!PayForgeCost(Inventory, Level->Stone, Level->StoneCount) || !PayForgeCost(Inventory, TEXT("currency_gold"), Gold))
    {
        OutError = TEXT("锻造石或金币不足。");
        return false;
    }
    ++FindOwnedEntry(Inventory, InstanceId, Container)->Item.UpgradeLevel;
    ++Container->Version;
    return Commit(Candidate, OutError);
}

bool UDarkerGameInstance::InfuseItem(FGuid InstanceId, EDarkerInfusion NewInfusion, FString& OutError)
{
    auto* Candidate = CopyForgeProgress(OutError);
    if (!Candidate) return false;
    auto& Inventory = Candidate->Inventory;
    FDarkerInventoryContainer* Container = nullptr;
    auto* Entry = FindOwnedEntry(Inventory, InstanceId, Container);
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    const auto& Rule = DarkerCrafting::Infusion(NewInfusion);
    if (!Definition || !Definition->bCanInfuse || Entry->Item.Infusion == NewInfusion || NewInfusion > EDarkerInfusion::Frost
        || Candidate->HideoutTier < Rule.Tier || (!Rule.Whetblade.IsNone() && !Candidate->UnlockedWhetblades.Contains(Rule.Whetblade)))
    {
        OutError = TEXT("当前武器、砥石或营地等级不满足质变条件。");
        return false;
    }
    if (!PayForgeCost(Inventory, TEXT("mat_iron_ore"), DarkerCrafting::InfusionOreCost)
        || !PayForgeCost(Inventory, TEXT("currency_gold"), DarkerCrafting::InfusionGoldCost))
    {
        OutError = FString::Printf(TEXT("质变需要 %d 铁矿和 %d 金币。"), DarkerCrafting::InfusionOreCost, DarkerCrafting::InfusionGoldCost);
        return false;
    }
    FindOwnedEntry(Inventory, InstanceId, Container)->Item.Infusion = NewInfusion;
    ++Container->Version;
    return Commit(Candidate, OutError);
}

bool UDarkerGameInstance::SacrificeWhetblade(FGuid InstanceId, FString& OutError)
{
    auto* Candidate = CopyForgeProgress(OutError);
    if (!Candidate) return false;
    FDarkerInventoryContainer* Container = nullptr;
    const auto* Entry = FindOwnedEntry(Candidate->Inventory, InstanceId, Container);
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    if (!Definition || Definition->Category != EDarkerItemCategory::Whetblade
        || Candidate->UnlockedWhetblades.Contains(Definition->ItemId))
    {
        OutError = TEXT("未找到尚未解锁的砥石。");
        return false;
    }
    Candidate->UnlockedWhetblades.Add(Definition->ItemId);
    Container->Entries.RemoveAt(Entry - Container->Entries.GetData());
    ++Container->Version;
    return Commit(Candidate, OutError);
}

bool UDarkerGameInstance::SacrificeRemembrance(FGuid InstanceId, FString& OutError)
{
    auto* Candidate = CopyForgeProgress(OutError);
    if (!Candidate) return false;
    FDarkerInventoryContainer* Container = nullptr;
    const auto* Entry = FindOwnedEntry(Candidate->Inventory, InstanceId, Container);
    const auto* Blueprint = Entry ? Algo::FindBy(DarkerCrafting::BossBlueprints(), Entry->Item.ItemId,
        &FDarkerBossBlueprint::Remembrance) : nullptr;
    if (!Blueprint || Candidate->UnlockedBossBlueprints.Contains(Blueprint->Weapon))
    {
        OutError = TEXT("未找到尚未解锁的首领追忆。");
        return false;
    }
    Container->Entries.RemoveAt(Entry - Container->Entries.GetData());
    ++Container->Version;
    Candidate->UnlockedBossBlueprints.Add(Blueprint->Weapon);
    return DeliverForgedWeapon(Candidate->Inventory, Blueprint->Weapon, OutError) && Commit(Candidate, OutError);
}

bool UDarkerGameInstance::RecastBossWeapon(FName WeaponId, FString& OutError)
{
    auto* Candidate = CopyForgeProgress(OutError);
    if (!Candidate) return false;
    const auto* Blueprint = Algo::FindBy(DarkerCrafting::BossBlueprints(), WeaponId, &FDarkerBossBlueprint::Weapon);
    if (!Blueprint || !Candidate->UnlockedBossBlueprints.Contains(WeaponId))
    {
        OutError = TEXT("首领武器图纸尚未解锁。");
        return false;
    }
    auto& Inventory = Candidate->Inventory;
    if (!PayForgeCost(Inventory, TEXT("mat_iron_ore"), Blueprint->Ore)
        || !PayForgeCost(Inventory, TEXT("currency_gold"), Blueprint->Gold)
        || !PayForgeCost(Inventory, Blueprint->Stone, Blueprint->StoneCount))
    {
        OutError = TEXT("重铸材料不足。");
        return false;
    }
    return DeliverForgedWeapon(Inventory, WeaponId, OutError) && Commit(Candidate, OutError);
}

#if !UE_BUILD_SHIPPING
bool UDarkerGameInstance::SeedM4QA(FString& Error)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("DarkerM4QA")) || CurrentMap != EDarkerMap::Hideout
        || Progress->ActiveRun.IsActive() || Progress->Generation > 1)
        return false;
    auto* Candidate = CopyProgress();
    auto& Stash = Candidate->Inventory.Stash;
    for (const auto& Material : TArray<FDarkerItemYield>{{TEXT("currency_gold"), 950}, {TEXT("currency_gold"), 950},
        {TEXT("sigil_hearth"), 9}, {TEXT("sigil_ward"), 5}, {TEXT("mat_iron_ore"), 20},
        {TEXT("mat_iron_ore"), 20}, {TEXT("mat_iron_ore"), 20}, {TEXT("mat_iron_ore"), 20}})
        if (!Stash.Insert(DarkerItems::Create(Material.ItemId, Material.Count))) return false;
    Candidate->Inventory.Backpack.Insert(DarkerItems::Create(TEXT("cons_bandage"), 5));
    Candidate->Inventory.Backpack.Insert(DarkerItems::Create(TEXT("cons_bandage"), 5));
    ++Stash.Version;
    ++Candidate->Inventory.Backpack.Version;
    return Commit(Candidate, Error);
}

bool UDarkerGameInstance::SeedM7QA(FString& Error)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("DarkerM7QA")) || CurrentMap != EDarkerMap::Hideout
        || Progress->ActiveRun.IsActive() || Progress->Generation > 1)
        return false;
    auto* Candidate = CopyProgress();
    auto& Inventory = Candidate->Inventory;
    if (const auto* Main = Inventory.Equipment.AtSlot(EDarkerEquipSlot::MainHand);
        Main && !Inventory.QuickMove(EDarkerContainer::Equipment, EDarkerContainer::Stash, Main->Item.InstanceId, Error))
        return false;
    auto Weapon = DarkerItems::Create(TEXT("t2_blood_curved"));
    Weapon.Infusion = EDarkerInfusion::Frost;
    if (!Inventory.Equipment.Insert(Weapon)) return false;
    ++Inventory.Equipment.Version;
    return Commit(Candidate, Error);
}
bool UDarkerGameInstance::SeedM8QA(FString& Error)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("DarkerM8QA")) || CurrentMap != EDarkerMap::Hideout
        || Progress->ActiveRun.IsActive() || Progress->Generation > 1)
    {
        Error = TEXT("M8 fixture requires a fresh QA profile in Hideout.");
        return false;
    }
    auto* Candidate = CopyProgress();
    auto& Inventory = Candidate->Inventory;
    Inventory.Equipment.Entries.Reset();
    auto Weapon = DarkerItems::Create(TEXT("t2_blood_curved"));
    if (FParse::Param(FCommandLine::Get(), TEXT("M8Combat")))
    {
        Weapon.UpgradeLevel = 3;
        Weapon.Infusion = EDarkerInfusion::Blood;
        Candidate->HideoutTier = 3;
        Inventory.Pouch.Dimensions = Candidate->GetSafePouchDimensions();
    }
    if (!Inventory.Equipment.Insert(Weapon)) return false;
    const FName Gear[] = {TEXT("t1_round_shield"), TEXT("t2_helm"), TEXT("t3_lord_plate"), TEXT("t2_gauntlets"),
        TEXT("t2_greaves"), TEXT("tali_warrior_shard"), TEXT("tali_troll_blood")};
    for (const auto Id : Gear)
        if (!Inventory.Equipment.Insert(DarkerItems::Create(Id))) return false;
    const FDarkerItemYield Stock[] = {
        {TEXT("currency_gold"), 900}, {TEXT("currency_gold"), 900}, {TEXT("currency_gold"), 900},
        {TEXT("sigil_hearth"), 8}, {TEXT("sigil_ward"), 3}, {TEXT("mat_iron_ore"), 20}, {TEXT("mat_iron_ore"), 20},
        {TEXT("stone_1"), 8}, {TEXT("stone_2"), 8}, {TEXT("stone_3"), 8}, {TEXT("rem_tomb_knight"), 1}, {TEXT("rem_blood_prelate"), 1},
        {TEXT("whetblade_iron"), 1}, {TEXT("whetblade_blood"), 1}, {TEXT("whetblade_frost"), 1}, {TEXT("whetblade_somber"), 1},
        {TEXT("reliquary_gold"), 1}, {TEXT("boss_blood_mask"), 1}, {TEXT("treasure_ghost_crown"), 1},
    };
    for (const auto& Stack : Stock)
        if (!Inventory.Stash.Insert(DarkerItems::Create(Stack.ItemId, Stack.Count)))
        {
            Error = FString::Printf(TEXT("M8 stock does not fit: %s"), *Stack.ItemId.ToString());
            return false;
        }
    if (!Inventory.Backpack.Insert(DarkerItems::Create(TEXT("cons_crimson_flask"), 3))
        || !Inventory.Backpack.Insert(DarkerItems::Create(TEXT("reliquary_iron")))
        || !Inventory.Backpack.Insert(DarkerItems::Create(TEXT("t1_buckler")))
        || !Inventory.Pouch.Insert(DarkerItems::Create(TEXT("stone_2"), 2)))
        return false;
    ++Inventory.Equipment.Version;
    ++Inventory.Backpack.Version;
    ++Inventory.Stash.Version;
    ++Inventory.Pouch.Version;
    return Commit(Candidate, Error);
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
void UDarkerGameInstance::InitTransientForTest(UDarkerSaveGame* Loaded)
{
    bTransient = true;
    bCanWriteProgress = true;
    Progress = Loaded ? Loaded : NewObject<UDarkerSaveGame>(this);
    if (!Loaded) Progress->InitializeInventoryFromLegacy();
    CurrentMap = EDarkerMap::Hideout;
}
#endif
