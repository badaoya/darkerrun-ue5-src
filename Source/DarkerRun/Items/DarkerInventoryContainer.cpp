#include "Items/DarkerInventoryContainer.h"
#include "Items/DarkerCraftingCatalog.h"

namespace
{
bool InRect(FIntPoint P, FIntPoint Origin, FIntPoint Size)
{
    return P.X >= Origin.X && P.Y >= Origin.Y && P.X < Origin.X + Size.X && P.Y < Origin.Y + Size.Y;
}

bool IsLockedOffHandCell(const FDarkerInventoryContainer& Container, FIntPoint Cell)
{
    return Container.bEquipment && FDarkerInventoryContainer::CellToSlot(Cell.X) == EDarkerEquipSlot::OffHand
        && Container.IsOffHandLocked();
}

constexpr EDarkerContainer Containers[] = {EDarkerContainer::Backpack, EDarkerContainer::Pouch,
    EDarkerContainer::Stash, EDarkerContainer::Equipment, EDarkerContainer::Loot};
constexpr EDarkerEquipSlot Slots[] = {EDarkerEquipSlot::MainHand, EDarkerEquipSlot::OffHand,
    EDarkerEquipSlot::Head, EDarkerEquipSlot::Chest, EDarkerEquipSlot::Hands, EDarkerEquipSlot::Legs,
    EDarkerEquipSlot::Talisman1, EDarkerEquipSlot::Talisman2};
}

FIntPoint FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot Slot)
{
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Slots); ++Index)
        if (Slots[Index] == Slot) return FIntPoint(Index, 0);
    return FIntPoint(INDEX_NONE, 0);
}

EDarkerEquipSlot FDarkerInventoryContainer::CellToSlot(int32 Cell)
{
    return Cell >= 0 && Cell < UE_ARRAY_COUNT(Slots) ? Slots[Cell] : EDarkerEquipSlot::None;
}

bool FDarkerInventoryContainer::CanEquipInSlot(const FDarkerItemDefinition& Item, EDarkerEquipSlot Slot) const
{
    if (Slot == EDarkerEquipSlot::Talisman1 || Slot == EDarkerEquipSlot::Talisman2)
        return Item.Category == EDarkerItemCategory::Talisman && Count(Item.ItemId) == 0;
    return Slot != EDarkerEquipSlot::None && Item.EquipSlot == Slot;
}

bool FDarkerInventoryContainer::IsOffHandLocked() const
{
    const auto* Main = AtSlot(EDarkerEquipSlot::MainHand);
    const auto* Definition = Main ? DarkerItems::Find(Main->Item.ItemId) : nullptr;
    return Definition && Definition->bTwoHanded;
}

FIntPoint FDarkerGridEntry::Size(bool bEquipment) const
{
    const auto* Definition = DarkerItems::Find(Item.ItemId);
    if (bEquipment || !Definition)
        return FIntPoint(1, 1);
    const FIntPoint Native = Definition->GridSize;
    return bRotated ? FIntPoint(Native.Y, Native.X) : Native;
}

const FDarkerGridEntry* FDarkerInventoryContainer::Find(const FGuid& Id) const
{
    return Entries.FindByPredicate([&](const FDarkerGridEntry& Entry) { return Entry.Item.InstanceId == Id; });
}

const FDarkerGridEntry* FDarkerInventoryContainer::At(FIntPoint Cell) const
{
    return Entries.FindByPredicate([&](const FDarkerGridEntry& Entry)
    {
        return InRect(Cell, Entry.Cell, Entry.Size(bEquipment));
    });
}

bool FDarkerInventoryContainer::CanPlace(const FDarkerGridEntry& Entry) const
{
    const auto& Item = Entry.Item;
    const auto* Definition = DarkerItems::Find(Item.ItemId);
    if (!Definition || !Item.InstanceId.IsValid() || Item.StackCount < 1 || Item.StackCount > Definition->MaxStack
        || Find(Item.InstanceId) || !InRect(Entry.Cell, FIntPoint::ZeroValue, Dimensions))
        return false;
    if (Item.UpgradeLevel < 0 || Item.UpgradeLevel > 5
        || (Item.UpgradeLevel && Definition->Category != EDarkerItemCategory::Weapon)
        || static_cast<uint8>(Item.Infusion) > static_cast<uint8>(EDarkerInfusion::Frost)
        || (Item.Infusion != EDarkerInfusion::Standard && !Definition->bCanInfuse))
        return false;
    if (bEquipment && (!CanEquipInSlot(*Definition, CellToSlot(Entry.Cell.X))
        || Entry.bRotated || Item.StackCount != 1))
        return false;

    const FIntPoint Size = Entry.Size(bEquipment);
    if (Size.X > Dimensions.X - Entry.Cell.X || Size.Y > Dimensions.Y - Entry.Cell.Y)
        return false;
    for (int32 Y = 0; Y < Size.Y; ++Y)
        for (int32 X = 0; X < Size.X; ++X)
            if (At(Entry.Cell + FIntPoint(X, Y)))
                return false;
    return true;
}

bool FDarkerInventoryContainer::Insert(const FDarkerItemInstance& Item, bool bPreferRotated)
{
    const auto* Definition = DarkerItems::Find(Item.ItemId);
    if (!Definition || !Item.InstanceId.IsValid() || Find(Item.InstanceId)
        || Item.StackCount < 1 || Item.StackCount > Definition->MaxStack)
        return false;
    auto Candidate = *this;
    FDarkerGridEntry Entry;
    Entry.Item = Item;
    if (bEquipment)
    {
        if (Definition->EquipSlot == EDarkerEquipSlot::OffHand && IsOffHandLocked())
            return false;
        auto Slot = Definition->EquipSlot;
        if (Slot == EDarkerEquipSlot::Talisman1 && AtSlot(Slot))
            Slot = EDarkerEquipSlot::Talisman2;
        Entry.Cell = SlotToCell(Slot);
        if (!Candidate.CanPlace(Entry))
            return false;
        Entries.Add(Entry);
        return true;
    }

    for (auto& Existing : Candidate.Entries)
    {
        if (Existing.Item.CanStackWith(Item))
        {
            const int32 Transfer = FMath::Min(Definition->MaxStack - Existing.Item.StackCount, Entry.Item.StackCount);
            Existing.Item.StackCount += Transfer;
            Entry.Item.StackCount -= Transfer;
            if (Entry.Item.StackCount == 0)
            {
                *this = MoveTemp(Candidate);
                return true;
            }
        }
    }

    for (const bool bRotated : {bPreferRotated, !bPreferRotated})
    {
        Entry.bRotated = bRotated;
        for (int32 Y = 0; Y < Dimensions.Y; ++Y)
        {
            for (int32 X = 0; X < Dimensions.X; ++X)
            {
                Entry.Cell = FIntPoint(X, Y);
                if (Candidate.CanPlace(Entry))
                {
                    Candidate.Entries.Add(Entry);
                    *this = MoveTemp(Candidate);
                    return true;
                }
            }
        }
    }
    return false;
}

int32 FDarkerInventoryContainer::Count(FName Id) const
{
    int32 Total = 0;
    for (const auto& Entry : Entries)
        if (Entry.Item.ItemId == Id)
            Total += Entry.Item.StackCount;
    return Total;
}

float FDarkerInventoryContainer::Weight() const
{
    float Total = 0.f;
    for (const auto& Entry : Entries)
        if (const auto* Definition = DarkerItems::Find(Entry.Item.ItemId))
            Total += (Definition->WeightKg + DarkerCrafting::Infusion(Entry.Item.Infusion).WeightDelta) * Entry.Item.StackCount;
    return Total;
}

int32 FDarkerInventoryContainer::Consume(FName Id, int32 Count)
{
    int32 Remaining = Count;
    for (int32 Index = Entries.Num() - 1; Index >= 0 && Remaining > 0; --Index)
    {
        auto& Item = Entries[Index].Item;
        if (Item.ItemId != Id)
            continue;
        const int32 Take = FMath::Min(Item.StackCount, Remaining);
        Item.StackCount -= Take;
        Remaining -= Take;
        if (Item.StackCount == 0)
            Entries.RemoveAt(Index);
    }
    if (Remaining != Count)
        ++Version;
    return Count - Remaining;
}

const FDarkerInventoryContainer& FDarkerInventoryState::Get(EDarkerContainer Kind) const
{
    switch (Kind)
    {
    case EDarkerContainer::Pouch: return Pouch;
    case EDarkerContainer::Stash: return Stash;
    case EDarkerContainer::Equipment: return Equipment;
    case EDarkerContainer::Loot:
        if (const auto* Corpse = Corpses.Find(SelectedCorpse)) return Corpse->Contents;
        return Loot;
    default: return Backpack;
    }
}

FDarkerInventoryContainer& FDarkerInventoryState::Get(EDarkerContainer Kind)
{
    return const_cast<FDarkerInventoryContainer&>(static_cast<const FDarkerInventoryState&>(*this).Get(Kind));
}

bool FDarkerInventoryState::Move(EDarkerContainer From, EDarkerContainer To, FGuid Id, FIntPoint Cell,
    bool bRotated, FString& Error)
{
    FDarkerInventoryState Candidate = *this;
    auto& Source = Candidate.Get(From);
    auto& Destination = Candidate.Get(To);
    const auto* Original = Source.Find(Id);
    if (!Original)
    {
        Error = TEXT("物品已移动，请重新选择。");
        return false;
    }
    if (IsLockedOffHandCell(Source, Original->Cell) || IsLockedOffHandCell(Destination, Cell))
    {
        Error = TEXT("双手武器已锁定副手槽。");
        return false;
    }
    FDarkerGridEntry Entry = *Original;
    Source.Entries.RemoveAt(Original - Source.Entries.GetData());
    const auto* Target = Destination.At(Cell);
    if (Target && !Destination.bEquipment && Entry.Item.CanStackWith(Target->Item))
    {
        auto& Stack = Destination.Entries[Target - Destination.Entries.GetData()].Item;
        const int32 Transfer = FMath::Min(DarkerItems::Find(Stack.ItemId)->MaxStack - Stack.StackCount, Entry.Item.StackCount);
        if (Transfer <= 0)
        {
            Error = TEXT("目标堆叠已满。");
            return false;
        }
        Stack.StackCount += Transfer;
        Entry.Item.StackCount -= Transfer;
        if (Entry.Item.StackCount > 0)
            Source.Entries.Add(Entry);
    }
    else
    {
        Entry.Cell = Cell;
        Entry.bRotated = bRotated && !Destination.bEquipment;
        if (!Destination.CanPlace(Entry))
        {
            Error = TEXT("目标位置空间不足，或物品与装备槽不匹配。");
            return false;
        }
        Destination.Entries.Add(Entry);
    }
    ++Source.Version;
    if (From != To)
        ++Destination.Version;
    *this = MoveTemp(Candidate);
    Error.Reset();
    return true;
}

bool FDarkerInventoryState::QuickMove(EDarkerContainer From, EDarkerContainer To, FGuid Id, FString& Error)
{
    FDarkerInventoryState Candidate = *this;
    auto& Source = Candidate.Get(From);
    auto& Destination = Candidate.Get(To);
    const auto* Entry = Source.Find(Id);
    if (Entry && IsLockedOffHandCell(Source, Entry->Cell))
    {
        Error = TEXT("双手武器已锁定副手槽。");
        return false;
    }
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    if (From != To && To == EDarkerContainer::Equipment && Definition && Definition->EquipSlot != EDarkerEquipSlot::None)
    {
        if (Definition->Category == EDarkerItemCategory::Talisman && Destination.Count(Definition->ItemId) != 0)
        {
            Error = TEXT("同一护符只能装备一枚。");
            return false;
        }
        const FDarkerItemInstance NewEquipment = Entry->Item;
        Source.Entries.RemoveAt(Entry - Source.Entries.GetData());
        auto Slot = Definition->EquipSlot;
        if (Slot == EDarkerEquipSlot::Talisman1 && Destination.AtSlot(Slot))
            Slot = EDarkerEquipSlot::Talisman2;
        const FIntPoint EquipCell = FDarkerInventoryContainer::SlotToCell(Slot);
        if (const auto* Existing = Destination.At(EquipCell))
        {
            if (!Source.Insert(Existing->Item))
            {
                if (From != EDarkerContainer::Stash || !Candidate.Backpack.Insert(Existing->Item))
                {
                    Error = TEXT("没有足够空间放下原来的装备。");
                    return false;
                }
                ++Candidate.Backpack.Version;
            }
            Destination.Entries.RemoveAt(Existing - Destination.Entries.GetData());
        }
        const FDarkerGridEntry Equipped{NewEquipment, EquipCell, false};
        if ((Slot == EDarkerEquipSlot::OffHand && Destination.IsOffHandLocked()) || !Destination.CanPlace(Equipped))
        {
            Error = TEXT("装备槽不可用。");
            return false;
        }
        Destination.Entries.Add(Equipped);
        ++Source.Version;
        ++Destination.Version;
        *this = MoveTemp(Candidate);
        Error.Reset();
        return true;
    }
    if (From == To || !Entry || !Destination.Insert(Entry->Item, Entry->bRotated))
    {
        Error = Entry ? TEXT("目标容器空间不足。") : TEXT("物品已移动，请重新选择。");
        return false;
    }
    Source.Entries.RemoveAt(Entry - Source.Entries.GetData());
    ++Source.Version;
    ++Destination.Version;
    *this = MoveTemp(Candidate);
    Error.Reset();
    return true;
}

bool FDarkerInventoryState::ResolveReliquary(EDarkerContainer From, FGuid Id, bool bFieldBreak,
    bool bExpedition, FString& Error)
{
    if (bFieldBreak != bExpedition || From == EDarkerContainer::Loot
        || From == EDarkerContainer::Equipment || (bExpedition && From == EDarkerContainer::Stash))
    {
        Error = TEXT("当前地点或容器无法开启这个封匣。");
        return false;
    }
    FDarkerInventoryState Candidate = *this;
    auto& Source = Candidate.Get(From);
    const auto* Entry = Source.Find(Id);
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    if (!Definition || Definition->Category != EDarkerItemCategory::Reliquary)
    {
        Error = TEXT("未找到可操作的封匣。");
        return false;
    }
    auto& Destination = bExpedition ? Candidate.Backpack : Candidate.Stash;
    auto Yields = bFieldBreak ? Definition->FieldBreakOutputs : DarkerItems::HideoutOpenOutputs(*Definition, Entry->Item.TableVersion);
    if (!bFieldBreak && Entry->Item.TableVersion >= 2 && Entry->Item.ReliquaryTier >= 2)
    {
        static const FName Silver[] = {TEXT("tali_crag_dagger"), TEXT("tali_curved_counter"),
            TEXT("tali_feather_charm"), TEXT("tali_troll_blood"), TEXT("tali_greed_scarab")};
        static const FName Gold[] = {TEXT("tali_blood_exult"), TEXT("tali_frost_heart"),
            TEXT("tali_greatshield"), TEXT("tali_warrior_shard"), TEXT("treasure_gold_platter")};
        const auto& Pool = Entry->Item.ReliquaryTier == 2 ? Silver : Gold;
        FRandomStream Roll(HashCombine(GetTypeHash(Entry->Item.ReliquarySeed), GetTypeHash(Entry->Item.TableVersion)));
        Yields.Add({Pool[Roll.RandRange(0, UE_ARRAY_COUNT(Pool) - 1)], 1});
    }
    Source.Entries.RemoveAt(Entry - Source.Entries.GetData());
    for (const auto& Yield : Yields)
    {
        if (!Destination.Insert(DarkerItems::Create(Yield.ItemId, Yield.Count)))
        {
            Error = bFieldBreak ? TEXT("背包空间不足，无法强拆。") : TEXT("仓库空间不足，无法开匣。");
            return false;
        }
    }
    ++Source.Version;
    if (&Source != &Destination)
        ++Destination.Version;
    *this = MoveTemp(Candidate);
    Error.Reset();
    return true;
}

bool FDarkerInventoryState::IsValid(FIntPoint PouchDimensions) const
{
    if (Backpack.Dimensions != FIntPoint(6,5) || Pouch.Dimensions != PouchDimensions
        || Stash.Dimensions != FIntPoint(10,10) || Equipment.Dimensions != FIntPoint(8,1)
        || Loot.Dimensions != FIntPoint(6,4))
        return false;
    TSet<FGuid> Ids;
    auto ValidateContainer = [&Ids](const FDarkerInventoryContainer& Source, bool bSlots)
    {
        if (Source.bEquipment != bSlots || Source.Version < 0)
            return false;
        FDarkerInventoryContainer Validated(Source.Dimensions, bSlots);
        for (const auto& Entry : Source.Entries)
        {
            if (Ids.Contains(Entry.Item.InstanceId) || !Validated.CanPlace(Entry))
                return false;
            Ids.Add(Entry.Item.InstanceId);
            Validated.Entries.Add(Entry);
        }
        return true;
    };
    for (const auto Kind : Containers)
    {
        const auto& Source = Kind == EDarkerContainer::Loot ? Loot : Get(Kind);
        if (!ValidateContainer(Source, Kind == EDarkerContainer::Equipment)) return false;
    }
    for (const auto& Corpse : Corpses)
        if (Corpse.Key.IsNone() || Corpse.Value.Location.ContainsNaN() || Corpse.Value.Contents.Dimensions != Loot.Dimensions
            || !ValidateContainer(Corpse.Value.Contents, false)) return false;
    return true;
}

bool FDarkerInventoryState::HasMainHand() const
{
    // A sword in an expanded pouch can be re-equipped, so it also counts as owned.
    for (const auto Kind : {EDarkerContainer::Equipment, EDarkerContainer::Stash, EDarkerContainer::Backpack, EDarkerContainer::Pouch})
        for (const auto& Entry : Get(Kind).Entries)
            if (const auto* Definition = DarkerItems::Find(Entry.Item.ItemId);
                Definition && Definition->EquipSlot == EDarkerEquipSlot::MainHand)
                return true;
    return false;
}

bool FDarkerInventoryState::HasOffHand() const
{
    for (const auto Kind : {EDarkerContainer::Equipment, EDarkerContainer::Stash, EDarkerContainer::Backpack, EDarkerContainer::Pouch})
        for (const auto& Entry : Get(Kind).Entries)
            if (const auto* Definition = DarkerItems::Find(Entry.Item.ItemId);
                Definition && Definition->bCanBlock)
                return true;
    return false;
}

float FDarkerInventoryState::CarriedWeight() const { return Equipment.Weight() + Backpack.Weight() + Pouch.Weight(); }
bool FDarkerInventoryState::HasEquippedTalisman(FName Id) const
{
    return Equipment.Count(Id) != 0;
}

float FDarkerInventoryState::MovementMultiplier() const
{
    const float Weight = CarriedWeight();
    if (Weight < 14.f) return HasEquippedTalisman(TEXT("tali_feather_charm")) ? 1.14f : 1.06f;
    return Weight > 24.f ? .90f : 1.f;
}

float FDarkerInventoryState::DodgeMultiplier() const
{
    const float Weight = CarriedWeight();
    return Weight < 14.f ? 1.20f : Weight > 24.f ? .78f : 1.f;
}

int32 FDarkerInventoryState::CountOwned(FName Id) const
{
    return Backpack.Count(Id) + Pouch.Count(Id) + Stash.Count(Id) + Equipment.Count(Id);
}

int32 FDarkerInventoryState::ConsumeOwned(FName Id, int32 Count)
{
    int32 Remaining = Count;
    for (const auto Kind : {EDarkerContainer::Stash, EDarkerContainer::Backpack, EDarkerContainer::Pouch})
        Remaining -= Get(Kind).Consume(Id, Remaining);
    return Count - Remaining;
}

bool FDarkerInventoryState::AddStarter(FString& Error)
{
    const bool bNeedSword = !HasMainHand();
    const bool bNeedShield = !HasOffHand();
    if (!bNeedSword)
    {
        Error = TEXT("已有主手武器，无法再次领取保底装备。");
        return false;
    }
    FDarkerInventoryState Candidate = *this;
    TArray<FName> Missing;
    Missing.Add(TEXT("t1_iron_sword"));
    if (bNeedShield)
        Missing.Add(TEXT("t1_round_shield"));
    for (const FName Id : Missing)
    {
        const auto Item = DarkerItems::Create(Id);
        if (Candidate.Equipment.Insert(Item))
            ++Candidate.Equipment.Version;
        else if (Candidate.Stash.Insert(Item))
            ++Candidate.Stash.Version;
        else if (Candidate.Backpack.Insert(Item))
            ++Candidate.Backpack.Version;
        else
        {
            Error = TEXT("装备槽、仓库和背包没有足够空间。");
            return false;
        }
    }
    *this = MoveTemp(Candidate);
    Error.Reset();
    return true;
}

void FDarkerInventoryState::SeedLoot()
{
    Corpses.Reset();
    SelectedCorpse = NAME_None;
    Loot.Entries.Reset();
    for (const TCHAR* Id : {TEXT("reliquary_iron"), TEXT("reliquary_silver"), TEXT("treasure_silver_chalice"), TEXT("cons_bandage")})
        Loot.Insert(DarkerItems::Create(Id));
    ++Loot.Version;
}
