#include "Items/DarkerCraftingCatalog.h"
#include "Algo/Find.h"
#include "Items/DarkerInventoryContainer.h"

namespace
{
const FName Ore(TEXT("mat_iron_ore"));
const FName RecipeGold(TEXT("currency_gold"));
const FName Damage(TEXT("attack_damage"));
const FName Poise(TEXT("poise_damage"));
const FName Block(TEXT("guard_poise_cost"));
const FName RecipeHealth(TEXT("max_health"));
const FName Hearth(TEXT("sigil_hearth"));
const FName Ward(TEXT("sigil_ward"));

FDarkerItemAffix Affix(FName Id, float Value)
{
    FDarkerItemAffix Result;
    Result.Id = Id;
    Result.Tier = 3;
    Result.Value = Value;
    return Result;
}
}

TConstArrayView<FDarkerRecipe> DarkerCrafting::Recipes()
{
    static const FDarkerRecipe Catalog[] = {
        {TEXT("t1_iron_sword"), 1, 2, 20, NAME_None, {}},
        {TEXT("t1_hand_axe"), 1, 2, 22, NAME_None, {}},
        {TEXT("t1_bandit_dagger"), 1, 2, 24, NAME_None, {}},
        {TEXT("t1_round_shield"), 1, 2, 15, NAME_None, {}},
        {TEXT("t1_buckler"), 1, 2, 32, NAME_None, {}},
        {TEXT("t1_cloth_tunic"), 1, 1, 15, NAME_None, {}},
        {TEXT("cons_crimson_flask"), 1, 1, 35, NAME_None, {}},
        {TEXT("t2_engraved_sword"), 2, 4, 55, NAME_None, {}},
        {TEXT("t2_battle_axe"), 2, 4, 58, NAME_None, {}},
        {TEXT("t2_steel_spear"), 2, 4, 55, NAME_None, {}},
        {TEXT("t2_blood_curved"), 2, 5, 78, NAME_None, {}},
        {TEXT("t2_steel_shield"), 2, 3, 48, NAME_None, {}},
        {TEXT("t2_helm"), 2, 2, 38, NAME_None, {}},
        {TEXT("t2_chain_hauberk"), 2, 3, 45, NAME_None, {}},
        {TEXT("t2_greaves"), 2, 2, 36, NAME_None, {}},
        {TEXT("tali_rot_amber"), 2, 2, 65, NAME_None, {}},
        {TEXT("t3_dwarf_sword"), 3, 7, 110, TEXT("sigil_hearth"), Affix(Damage, .15f)},
        {TEXT("t3_runic_hammer"), 3, 7, 115, TEXT("sigil_hearth"), Affix(Poise, .20f)},
        {TEXT("t3_frost_halberd"), 3, 7, 115, TEXT("sigil_hearth"), {}},
        {TEXT("t3_plank_shield"), 3, 6, 90, TEXT("sigil_ward"), Affix(Block, -.25f)},
        {TEXT("t3_helm"), 3, 4, 75, TEXT("sigil_ward"), {}},
        {TEXT("t3_lord_plate"), 3, 5, 90, TEXT("sigil_ward"), Affix(RecipeHealth, 30.f)},
    };
    return MakeArrayView(Catalog);
}

int32 DarkerCrafting::CountMaterials(const FDarkerInventoryState& Inventory, FName Item)
{
    return Inventory.Stash.Count(Item) + Inventory.Backpack.Count(Item);
}

FString DarkerCrafting::MissingMaterials(const FDarkerRecipe& Recipe, const FDarkerInventoryState& Inventory, int32 Tier)
{
    if (Recipe.Tier > Tier)
        return FString::Printf(TEXT("需要营地 Lv%d"), Recipe.Tier);
    TArray<FString> Missing;
    auto Check = [&](FName Id, int32 Required)
    {
        const int32 Count = Required - CountMaterials(Inventory, Id);
        if (Count > 0)
            Missing.Add(FString::Printf(TEXT("%s ×%d"), *DarkerItems::Name(Id), Count));
    };
    Check(Ore, Recipe.Ore);
    Check(RecipeGold, Recipe.Gold);
    if (!Recipe.Sigil.IsNone())
        Check(Recipe.Sigil, 1);
    return Missing.IsEmpty() ? FString() : TEXT("缺少 ") + FString::Join(Missing, TEXT(" · "));
}

bool DarkerCrafting::Forge(FDarkerInventoryState& Inventory, int32 Tier, FName Product, FString& Error)
{
    const auto Catalog = Recipes();
    const auto* Recipe = Algo::FindBy(Catalog, Product, &FDarkerRecipe::Product);
    if (!Recipe)
    {
        Error = TEXT("此装备没有打造配方。");
        return false;
    }
    Error = MissingMaterials(*Recipe, Inventory, Tier);
    if (!Error.IsEmpty())
        return false;

    FDarkerInventoryState Candidate = Inventory;
    auto Consume = [&](FName Id, int32 Count)
    {
        const int32 FromStash = Candidate.Stash.Consume(Id, Count);
        Candidate.Backpack.Consume(Id, Count - FromStash);
    };
    Consume(Ore, Recipe->Ore);
    Consume(RecipeGold, Recipe->Gold);
    FDarkerItemInstance Item = DarkerItems::Create(Product);
    if (!Recipe->Sigil.IsNone())
    {
        Consume(Recipe->Sigil, 1);
        Item.InscriptionTags.Add(Recipe->Sigil);
        if (!Recipe->Affix.Id.IsNone())
            if (!Recipe->Affix.Id.IsNone())
            Item.Affixes.Add(Recipe->Affix);
    }
    if (Candidate.Stash.Insert(Item))
        ++Candidate.Stash.Version;
    else if (Candidate.Backpack.Insert(Item))
        ++Candidate.Backpack.Version;
    else
    {
        Error = TEXT("仓库和背包空间不足，打造已取消。");
        return false;
    }
    Inventory = MoveTemp(Candidate);
    return true;
}

FString DarkerCrafting::AffixText(const FDarkerItemAffix& Affix)
{
    if (Affix.Id == Damage)
        return FString::Printf(TEXT("攻击伤害 +%.0f%%"), Affix.Value * 100.f);
    if (Affix.Id == Poise)
        return FString::Printf(TEXT("削韧破防 +%.0f%%"), Affix.Value * 100.f);
    if (Affix.Id == Block)
        return FString::Printf(TEXT("盾架消耗 %.0f%%"), Affix.Value * 100.f);
    if (Affix.Id == RecipeHealth)
        return FString::Printf(TEXT("最大生命 +%.0f"), Affix.Value);
    return FString();
}

const FDarkerUpgrade* DarkerCrafting::Upgrade(int32 Level)
{
    static const FDarkerUpgrade Levels[] = {
        {NAME_None,       0,   0, 1, 1.00f,  0.f},
        {TEXT("stone_1"), 1,  40, 1, 1.12f,  2.f},
        {TEXT("stone_1"), 2,  70, 2, 1.24f,  4.f},
        {TEXT("stone_2"), 1, 120, 2, 1.38f,  6.f},
        {TEXT("stone_2"), 2, 180, 3, 1.52f,  9.f},
        {TEXT("stone_3"), 1, 280, 3, 1.70f, 14.f},
    };
    return Level >= 0 && Level < UE_ARRAY_COUNT(Levels) ? &Levels[Level] : nullptr;
}

int32 DarkerCrafting::UpgradeGoldCost(const FDarkerUpgrade& Level, bool bSomberWhetblade)
{
    return Level.Tier == 3 && bSomberWhetblade ? Level.Gold * 3 / 4 : Level.Gold;
}

const FDarkerInfusionRule& DarkerCrafting::Infusion(EDarkerInfusion Id)
{
    static const FDarkerInfusionRule Rules[] = {
        {NAME_None,              1, 1.00f,  0.f, 1.f,   0.f},
        {TEXT("whetblade_iron"),  2, 1.15f, 10.f, 1.f,   1.f},
        {TEXT("whetblade_iron"),  2, 1.05f,  0.f, .82f, -.4f},
        {TEXT("whetblade_blood"), 3,  .90f,  0.f, 1.f,   0.f, ECombatStatus::Bleed, 70.f},
        {TEXT("whetblade_frost"), 3,  .92f,  0.f, 1.f,   0.f, ECombatStatus::Frostbite, 65.f},
    };
    const int32 Index = static_cast<int32>(Id);
    return Rules[Index < UE_ARRAY_COUNT(Rules) ? Index : 0];
}

TConstArrayView<FDarkerBossBlueprint> DarkerCrafting::BossBlueprints()
{
    static const FDarkerBossBlueprint Blueprints[] = {
        {TEXT("rem_tomb_knight"),   TEXT("boss_tomb_greatsword"),  8, 180, TEXT("stone_2"), 1},
        {TEXT("rem_blood_prelate"), TEXT("boss_blood_scythe"),     8, 210, TEXT("stone_2"), 2},
        {TEXT("rem_ghost_king"),    TEXT("boss_ghost_blade"),     10, 240, TEXT("stone_3"), 1},
        {TEXT("rem_cave_troll"),    TEXT("boss_troll_club"),      10, 280, TEXT("stone_3"), 1},
    };
    return MakeArrayView(Blueprints);
}

FCombatEquipment DarkerCrafting::EquipmentBonuses(const FDarkerInventoryState& Inventory)
{
    FCombatEquipment Stats;
    Stats.DodgeDistance = Inventory.DodgeMultiplier();
    const bool bOffHandLocked = Inventory.Equipment.IsOffHandLocked();
    for (const auto& Entry : Inventory.Equipment.Entries)
    {
        const auto& Item = Entry.Item;
        const auto* Definition = DarkerItems::Find(Item.ItemId);
        if (!Definition || (bOffHandLocked && Definition->EquipSlot == EDarkerEquipSlot::OffHand))
            continue;

        Stats.MaxHealth += Definition->BonusMaxHP;
        Stats.ArmorReduction += Definition->ArmorDefense;
        Stats.ArmorPoise += Definition->ArmorPoise;
        if (Definition->bCanBlock)
        {
            Stats.bCanBlock = true;
            Stats.GuardPoise = Definition->GuardPoise;
            Stats.BlockMitigationPct = Definition->BlockMitigationPct;
        }
        if (Definition->Category == EDarkerItemCategory::Weapon)
        {
            const auto* Level = Upgrade(Item.UpgradeLevel);
            const auto& Rule = Infusion(Item.Infusion);
            Stats.Damage = Definition->BaseDamage * (Level ? Level->DamageMultiplier : 1.f) * Rule.DamageMultiplier;
            Stats.PoiseDamage = Definition->BasePoiseDamage + (Level ? Level->PoiseBonus : 0.f) + Rule.PoiseBonus;
            Stats.SkillId = Definition->SkillId;
            Stats.WeaponInstanceId = Item.InstanceId;
            Stats.SkillCooldown = Definition->SkillCooldown * Rule.CooldownMultiplier;
            Stats.WeaponStatus = Rule.Status == ECombatStatus::None ? Definition->InnateStatus : Rule.Status;
            Stats.WeaponStatusBuildup = Rule.Status == ECombatStatus::None ? Definition->InnateStatusBuildup : Rule.Buildup;
        }
        for (const auto& Trait : Item.Affixes)
        {
            if (Trait.Id == Damage) Stats.Damage *= 1.f + Trait.Value;
            if (Trait.Id == Poise) Stats.PoiseDamage *= 1.f + Trait.Value;
            if (Trait.Id == Block && Definition->bCanBlock) Stats.GuardCostMultiplier *= 1.f + Trait.Value;
            if (Trait.Id == RecipeHealth && Item.ItemId != TEXT("t3_lord_plate")) Stats.MaxHealth += Trait.Value;
        }
    }

    auto Has = [&Inventory](FName Id) { return Inventory.HasEquippedTalisman(Id); };
    const auto* Main = Inventory.Equipment.AtSlot(EDarkerEquipSlot::MainHand);
    const auto* Head = Inventory.Equipment.AtSlot(EDarkerEquipSlot::Head);
    const FName Weapon = Main ? Main->Item.ItemId : NAME_None;
    const FName Helmet = Head ? Head->Item.ItemId : NAME_None;
    if (Has(TEXT("tali_blood_exult"))) Stats.BleedDamageBonus += .18f;
    if (Helmet == TEXT("boss_blood_mask")) Stats.BleedDamageBonus += .10f;
    if (Helmet == TEXT("boss_frost_crown")) Stats.FrostBuildupMultiplier = 1.20f;
    if (Has(TEXT("tali_frost_heart"))) Stats.FrostTargetDamageBonus += .20f;
    if (Weapon == TEXT("t3_frost_halberd")) Stats.FrostTargetDamageBonus += .10f;
    if (Weapon == TEXT("boss_tomb_greatsword")) Stats.CounterDamageMultiplier += .25f;
    if (Weapon == TEXT("boss_blood_scythe")) Stats.HealOnBleed = .15f;
    if (Has(TEXT("tali_crag_dagger")))
    {
        Stats.PoiseDamage *= 1.25f;
        Stats.HealOnFinisher = .25f;
    }
    if (Has(TEXT("tali_greatshield"))) Stats.GuardPoise *= 1.30f;
    if (Has(TEXT("tali_curved_counter")))
    {
        Stats.CounterDamageMultiplier += .28f;
        Stats.CounterWindow = 2.f;
    }
    if (Has(TEXT("tali_warrior_shard")))
    {
        Stats.SkillCooldown *= .82f;
        Stats.SkillDamageMultiplier = 1.20f;
    }
    if (Has(TEXT("tali_troll_blood"))) Stats.StatusResistance += 30.f;
    if (Has(TEXT("tali_rot_amber"))) Stats.StatusResistance += 65.f;
    return Stats;
}

FCombatEquipment DarkerCrafting::WeaponPreview(const FDarkerInventoryState& Inventory, const FDarkerItemInstance& Weapon)
{
    FDarkerInventoryState Preview;
    Preview.Equipment = Inventory.Equipment;
    const auto MainHand = FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot::MainHand);
    Preview.Equipment.Entries.RemoveAll([MainHand](const FDarkerGridEntry& Entry) { return Entry.Cell == MainHand; });
    Preview.Equipment.Insert(Weapon);
    return EquipmentBonuses(Preview);
}
