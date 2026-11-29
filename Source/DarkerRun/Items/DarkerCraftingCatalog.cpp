#include "Items/DarkerCraftingCatalog.h"
#include "Algo/Find.h"
#include "Items/DarkerInventoryContainer.h"

namespace
{
const FName Ore(TEXT("mat_iron_ore"));
const FName Gold(TEXT("currency_gold"));
const FName Damage(TEXT("attack_damage"));
const FName Poise(TEXT("poise_damage"));
const FName Block(TEXT("block_stamina_cost"));
const FName Health(TEXT("max_health"));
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
        {TEXT("t1_round_shield"), 1, 2, 15, NAME_None, {}},
        {TEXT("t1_cloth_tunic"), 1, 1, 15, NAME_None, {}},
        {TEXT("t1_hand_axe"), 1, 2, 20, NAME_None, {}},
        {TEXT("t2_engraved_sword"), 2, 4, 55, NAME_None, {}},
        {TEXT("t2_battle_axe"), 2, 4, 55, NAME_None, {}},
        {TEXT("t2_steel_spear"), 2, 4, 55, NAME_None, {}},
        {TEXT("t2_steel_shield"), 2, 3, 45, NAME_None, {}},
        {TEXT("t2_chain_hauberk"), 2, 3, 40, NAME_None, {}},
        {TEXT("t3_dwarf_sword"), 3, 7, 100, Hearth, Affix(Damage, .15f)},
        {TEXT("t3_runic_hammer"), 3, 7, 100, Hearth, Affix(Poise, .20f)},
        {TEXT("t3_plank_shield"), 3, 6, 85, Ward, Affix(Block, -.25f)},
        {TEXT("t3_lord_plate"), 3, 5, 80, Ward, Affix(Health, 30.f)},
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
    Check(Gold, Recipe.Gold);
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
    Consume(Gold, Recipe->Gold);
    FDarkerItemInstance Item = DarkerItems::Create(Product);
    if (!Recipe->Sigil.IsNone())
    {
        Consume(Recipe->Sigil, 1);
        Item.InscriptionTags.Add(Recipe->Sigil);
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
        return FString::Printf(TEXT("格挡耗力 %.0f%%"), Affix.Value * 100.f);
    if (Affix.Id == Health)
        return FString::Printf(TEXT("最大生命 +%.0f"), Affix.Value);
    return FString();
}

FDarkerEquipmentBonuses DarkerCrafting::EquipmentBonuses(const FDarkerInventoryState& Inventory)
{
    FDarkerEquipmentBonuses Bonuses;
    bool bShieldActive = true;
    if (const auto* Main = Inventory.Equipment.At({0, 0}))
    {
        if (const auto* Definition = DarkerItems::Find(Main->Item.ItemId))
            bShieldActive = !Definition->bTwoHanded;
        for (const auto& Affix : Main->Item.Affixes)
        {
            if (Affix.Id == Damage) Bonuses.DamageMultiplier += Affix.Value;
            if (Affix.Id == Poise) Bonuses.PoiseMultiplier += Affix.Value;
        }
    }
    if (const auto* Shield = Inventory.Equipment.At({1, 0}); bShieldActive && Shield)
        for (const auto& Affix : Shield->Item.Affixes)
            if (Affix.Id == Block) Bonuses.BlockCostMultiplier += Affix.Value;
    if (const auto* Armor = Inventory.Equipment.At({2, 0}))
    {
        if (Armor->Item.ItemId == TEXT("t2_chain_hauberk")) Bonuses.BonusHealth = 10;
        for (const auto& Affix : Armor->Item.Affixes)
            if (Affix.Id == Health) Bonuses.BonusHealth += FMath::RoundToInt(Affix.Value);
    }
    return Bonuses;
}
