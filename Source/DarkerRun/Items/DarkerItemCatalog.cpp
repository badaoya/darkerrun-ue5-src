#include "Items/DarkerItemCatalog.h"
#include "Engine/Texture2D.h"

namespace
{
using C = EDarkerItemCategory;
using R = EDarkerItemRarity;
using E = EDarkerEquipSlot;

TMap<FName, FDarkerItemDefinition> MakeCatalog()
{
    TMap<FName, FDarkerItemDefinition> Catalog;
    auto Add = [&Catalog](const TCHAR* Id, const TCHAR* Name, const TCHAR* Description, FIntPoint Size,
        float Weight, int32 Stack, C Category, R Rarity, int32 Value, E Slot = E::None) -> FDarkerItemDefinition&
    {
        FDarkerItemDefinition Item;
        Item.ItemId = FName(Id);
        Item.DisplayName = Name;
        Item.Description = Description;
        Item.GridSize = Size;
        Item.WeightKg = Weight;
        Item.MaxStack = Stack;
        Item.Category = Category;
        Item.Rarity = Rarity;
        Item.EquipSlot = Slot;
        Item.Value = Value;
        Item.Icon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(FString::Printf(TEXT("/Game/Items/Icons/%s.%s"), Id, Id)));
        return Catalog.Add(Item.ItemId, MoveTemp(Item));
    };
    Add(TEXT("t1_iron_sword"), TEXT("铁制武装剑"), TEXT("营地可补给的单手铁剑。"), {1,3}, 2.f, 1, C::Weapon, R::Common, 30, E::MainHand);
    Add(TEXT("t2_battle_axe"), TEXT("双刃战斧"), TEXT("双手武器。装备时收起副手盾。"), {2,4}, 5.2f, 1, C::Weapon, R::Uncommon, 90, E::MainHand).bTwoHanded = true;
    Add(TEXT("t1_round_shield"), TEXT("铁箍木盾"), TEXT("铁箍固定的木盾，可格挡正面来袭。"), {2,2}, 2.5f, 1, C::Shield, R::Common, 25, E::OffHand);
    Add(TEXT("t1_cloth_tunic"), TEXT("粗布护衣"), TEXT("厚布与皮扣缝成的轻便护衣。"), {2,2}, 1.5f, 1, C::Armor, R::Common, 18, E::Armor);
    Add(TEXT("t1_hand_axe"), TEXT("单手铁斧"), TEXT("短柄铁斧，适合与盾搭配。"), {2,2}, 2.3f, 1, C::Weapon, R::Common, 34, E::MainHand);
    Add(TEXT("t2_engraved_sword"), TEXT("雕花精钢剑"), TEXT("精钢剑刃比铁制武装剑更锋利。"), {1,3}, 2.1f, 1, C::Weapon, R::Uncommon, 88, E::MainHand);
    Add(TEXT("t2_steel_spear"), TEXT("精钢长矛"), TEXT("双手长矛，可从更远处刺击。"), {1,4}, 3.3f, 1, C::Weapon, R::Uncommon, 90, E::MainHand).bTwoHanded = true;
    Add(TEXT("t2_steel_shield"), TEXT("精钢尖底盾"), TEXT("精钢盾面可遮护胸腹。"), {2,3}, 3.6f, 1, C::Shield, R::Uncommon, 74, E::OffHand);
    Add(TEXT("t2_chain_hauberk"), TEXT("精钢链甲"), TEXT("穿戴时最大生命 +10。"), {2,3}, 4.5f, 1, C::Armor, R::Uncommon, 72, E::Armor);
    Add(TEXT("t3_dwarf_sword"), TEXT("铭纹矮人雕花剑"), TEXT("以炉火铭纹强化的单手剑。"), {1,3}, 2.8f, 1, C::Weapon, R::Epic, 165, E::MainHand);
    Add(TEXT("t3_runic_hammer"), TEXT("铭纹符文战锤"), TEXT("以炉火铭纹强化的双手战锤。"), {2,4}, 6.4f, 1, C::Weapon, R::Epic, 168, E::MainHand).bTwoHanded = true;
    Add(TEXT("t3_plank_shield"), TEXT("铭纹巨型重盾"), TEXT("以守护铭纹强化的厚盾。"), {3,3}, 5.5f, 1, C::Shield, R::Epic, 145, E::OffHand);
    Add(TEXT("t3_lord_plate"), TEXT("铭纹领主板甲"), TEXT("以守护铭纹强化的领主板甲。"), {3,3}, 7.f, 1, C::Armor, R::Epic, 140, E::Armor);
    auto& Iron = Add(TEXT("reliquary_iron"), TEXT("铁封匣"), TEXT("旧铁封印下藏着炉火铭纹。"), {2,2}, 4.f, 1, C::Reliquary, R::Rare, 125);
    Iron.FieldBreakOutputs = {{TEXT("mat_iron_ore"), 2}, {TEXT("currency_gold"), 35}};
    Iron.HideoutOpenOutputs = {{TEXT("sigil_hearth"), 1}, {TEXT("treasure_silver_chalice"), 1}};
    auto& Silver = Add(TEXT("reliquary_silver"), TEXT("银封匣"), TEXT("精雕银箍护住两枚珍贵铭纹。"), {2,3}, 7.f, 1, C::Reliquary, R::Epic, 220);
    Silver.FieldBreakOutputs = {{TEXT("mat_iron_ore"), 3}, {TEXT("currency_gold"), 80}};
    Silver.HideoutOpenOutputs = {{TEXT("sigil_ward"), 1}, {TEXT("sigil_hearth"), 1}, {TEXT("treasure_silver_chalice"), 1}};
    Add(TEXT("sigil_hearth"), TEXT("炉火铭纹"), TEXT("记录炉火誓词的刻片，可用于升级营地。"), {1,1}, .2f, 10, C::Sigil, R::Rare, 60);
    Add(TEXT("sigil_ward"), TEXT("守护铭纹"), TEXT("镌刻守护誓约的稀有刻片，可用于升级营地。"), {1,1}, .2f, 10, C::Sigil, R::Epic, 100);
    Add(TEXT("mat_iron_ore"), TEXT("粗炼铁矿"), TEXT("从封匣内衬拆出的铁料。"), {1,1}, .4f, 20, C::Material, R::Common, 5);
    Add(TEXT("currency_gold"), TEXT("旧朝金币"), TEXT("在营地用于设施升级的金币。"), {1,1}, .01f, 999, C::Currency, R::Uncommon, 1);
    Add(TEXT("cons_bandage"), TEXT("亚麻绷带"), TEXT("探险中右键使用或按 4，恢复 30 点生命。"), {1,1}, .2f, 5, C::Consumable, R::Common, 8);
    Add(TEXT("treasure_silver_chalice"), TEXT("圣堂银杯"), TEXT("旧圣堂的银制礼器，可装入安全袋。"), {1,2}, 1.2f, 1, C::Treasure, R::Rare, 90);
    Add(TEXT("treasure_troll_trophy"), TEXT("巨魔断牙"), TEXT("洞穴巨魔的战利品。"), {2,2}, 3.f, 1, C::Treasure, R::Epic, 450);
    return Catalog;
}
}

const FDarkerItemDefinition* DarkerItems::Find(FName Id)
{
    static const auto Catalog = MakeCatalog();
    return Catalog.Find(Id);
}

FDarkerItemInstance DarkerItems::Create(FName Id, int32 Count)
{
    FDarkerItemInstance Item;
    const auto* Definition = Find(Id);
    if (!Definition || Count < 1 || Count > Definition->MaxStack)
        return Item;
    Item.InstanceId = FGuid::NewGuid();
    Item.ItemId = Id;
    Item.StackCount = Count;
    if (Definition->Category == EDarkerItemCategory::Reliquary)
    {
        Item.ReliquarySeed = GetTypeHash(Item.InstanceId) & MAX_int32;
        Item.ReliquaryTier = Definition->Rarity == R::Epic ? 2 : 1;
    }
    return Item;
}

FLinearColor DarkerItems::RarityColor(R Rarity)
{
    switch (Rarity)
    {
    case R::Uncommon: return FLinearColor(.37f,.54f,.30f);
    case R::Rare: return FLinearColor(.36f,.57f,.73f);
    case R::Epic: return FLinearColor(.63f,.45f,.76f);
    default: return FLinearColor(.62f,.56f,.43f);
    }
}

FString DarkerItems::Name(FName Id)
{
    const auto* Definition = Find(Id);
    return Definition ? Definition->DisplayName : Id.ToString();
}
