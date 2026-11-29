#include "Items/DarkerInventoryContainer.h"

namespace
{
bool InRect(FIntPoint P, FIntPoint Origin, FIntPoint Size)
{
    return P.X >= Origin.X && P.Y >= Origin.Y && P.X < Origin.X + Size.X && P.Y < Origin.Y + Size.Y;
}

constexpr EDarkerContainer Containers[] = {EDarkerContainer::Backpack, EDarkerContainer::Pouch,
    EDarkerContainer::Stash, EDarkerContainer::Equipment, EDarkerContainer::Loot};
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
    if (bEquipment && (Definition->EquipSlot != static_cast<EDarkerEquipSlot>(Entry.Cell.X + 1)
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
        Entry.Cell = FIntPoint(static_cast<int32>(Definition->EquipSlot) - 1, 0);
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
            Total += Definition->WeightKg * Entry.Item.StackCount;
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
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    if (From != To && To == EDarkerContainer::Equipment && Definition && Definition->EquipSlot != EDarkerEquipSlot::None)
    {
        const FDarkerItemInstance NewEquipment = Entry->Item;
        Source.Entries.RemoveAt(Entry - Source.Entries.GetData());
        const FIntPoint EquipCell(static_cast<int32>(Definition->EquipSlot) - 1, 0);
        if (const auto* Existing = Destination.At(EquipCell))
        {
            if (!Source.Insert(Existing->Item))
            {
                Error = TEXT("没有足够空间放下原来的装备。");
                return false;
            }
            Destination.Entries.RemoveAt(Existing - Destination.Entries.GetData());
        }
        if (!Destination.Insert(NewEquipment))
        {
            Error = TEXT("装备槽不可用。");
            return false;
        }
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
    Source.Entries.RemoveAt(Entry - Source.Entries.GetData());
    for (const auto& Yield : bFieldBreak ? Definition->FieldBreakOutputs : Definition->HideoutOpenOutputs)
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
        || Stash.Dimensions != FIntPoint(10,10) || Equipment.Dimensions != FIntPoint(3,1)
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
                Definition && Definition->EquipSlot == EDarkerEquipSlot::OffHand)
                return true;
    return false;
}

float FDarkerInventoryState::CarriedWeight() const { return Equipment.Weight() + Backpack.Weight() + Pouch.Weight(); }
float FDarkerInventoryState::SlowdownPercent() const { return FMath::Clamp(CarriedWeight() - 12.f, 0.f, 12.f); }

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
