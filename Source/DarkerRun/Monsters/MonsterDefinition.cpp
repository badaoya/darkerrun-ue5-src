#include "Monsters/MonsterDefinition.h"
#include "Algo/Find.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "WeaponAnimProfile.h"

namespace
{
struct FMonsterRow
{
    const TCHAR* Id;
    EDarkerMap Map;
    EMonsterRank Rank;
    const TCHAR* Name;
    const TCHAR* English;
    float HP;
    float Poise;
    ECombatStatus Status;
    float Buildup;
    const TCHAR* StatusText;
    const TCHAR* Weakness;
    const TCHAR* Moves;
    const TCHAR* PhaseTwo;
    TArray<FName> Loot;
    const TCHAR* Weapon;
    const TCHAR* Tunic;
    EMonsterTechnique Technique;
    float Size;
    float Speed;
    float AttackRate;
    float Range;
    float DamageScale;
    bool bShield;
};

const FMonsterRow MonsterRows[] =
{
    {TEXT("m_skeleton"), EDarkerMap::DepthsBelow, EMonsterRank::Mob, TEXT("锈骨骷髅兵"), TEXT("RUSTED SKELETON"), 65.f, 25.f,
        ECombatStatus::None, 0.f, TEXT("无"), TEXT("钝击战锤 / 破盾突刺"),
        TEXT("在尸堆中假死伏击，起身后慢速竖劈，韧性极低易被打断。"), nullptr,
        {TEXT("mat_iron_ore"), TEXT("cons_bandage"), TEXT("currency_gold")},
        TEXT("t1_iron_sword"), TEXT("M_ma_chest_villager_02_bright"), EMonsterTechnique::Melee, 0.94f, 122.f, 0.77f, 140.f, 0.67f, false},
    {TEXT("m_shield_guard"), EDarkerMap::DepthsBelow, EMonsterRank::Mob, TEXT("幽暗石廊守卫"), TEXT("CRYPT SHIELD GUARD"), 100.f, 45.f,
        ECombatStatus::None, 0.f, TEXT("无"), TEXT("重击破架 / 绕侧背刺"),
        TEXT("正面稳健举盾推进，弹开轻攻击并立刻反劈，起手清晰，是地牢战斗标准基准敌人。"), nullptr,
        {TEXT("t1_round_shield"), TEXT("t1_iron_sword"), TEXT("stone_1")},
        TEXT("t1_iron_sword"), TEXT("M_ma_chest_villager_02_dark"), EMonsterTechnique::Melee, 1.f, 137.f, 0.84f, 158.f, 0.8f, true},
    {TEXT("m_crossbow"), EDarkerMap::DepthsBelow, EMonsterRank::Mob, TEXT("地牢弩手"), TEXT("CORRIDOR ARBALEST"), 60.f, 20.f,
        ECombatStatus::None, 0.f, TEXT("无"), TEXT("举盾近身 / 飞刀打断装填"),
        TEXT("高台远程冷箭点射，迫使玩家举盾推进或借石柱切入。"), nullptr,
        {TEXT("cons_throwing_knife"), TEXT("cons_lockpick"), TEXT("stone_1")},
        TEXT("t1_bandit_dagger"), TEXT("M_ma_chest_villager_02_dark"), EMonsterTechnique::Bolt, 0.96f, 140.f, 0.88f, 710.f, 0.7f, false},
    {TEXT("m_crypt_warden"), EDarkerMap::DepthsBelow, EMonsterRank::Elite, TEXT("墓穴重甲卫"), TEXT("CRYPT HEAVY WARDEN"), 240.f, 85.f,
        ECombatStatus::None, 0.f, TEXT("高削韧"), TEXT("战技狮子斩 / 闪避后背输出"),
        TEXT("持大盾冲撞接蓄力盾砸，正面格挡极难击穿，需引出重砸后绕背反打。"), nullptr,
        {TEXT("reliquary_iron"), TEXT("tali_crag_dagger"), TEXT("t2_chain_hauberk")},
        TEXT("t1_hand_axe"), TEXT("M_ma_chest_villager_02_b"), EMonsterTechnique::Melee, 1.12f, 152.f, 0.67f, 175.f, 1.35f, true},
    {TEXT("b_tomb_knight"), EDarkerMap::DepthsBelow, EMonsterRank::Boss, TEXT("墓穴骑士长 · 瓦尔登"), TEXT("CAPTAIN WALDEN"), 950.f, 120.f,
        ECombatStatus::None, 0.f, TEXT("圣律剑压"), TEXT("弹反小圆盾 / 盾反节奏战"),
        TEXT("一阶段大剑三连斩 + 盾反突刺；50% 血二阶段剑刃燃起圣律金辉，追加大范围金色剑气横扫。"), TEXT("圣律金辉 · 剑气横扫"),
        {TEXT("rem_tomb_knight"), TEXT("whetblade_iron"), TEXT("reliquary_iron"), TEXT("tali_curved_counter")},
        TEXT("boss_tomb_greatsword"), TEXT("M_ma_chest_villager_02_bright"), EMonsterTechnique::GoldWave, 1.25f, 182.f, 0.97f, 195.f, 0.85f, false},
    {TEXT("m_raider"), EDarkerMap::ChurchVillage, EMonsterRank::Mob, TEXT("游荡匪徒"), TEXT("VILLAGE RAIDER"), 110.f, 35.f,
        ECombatStatus::None, 0.f, TEXT("无"), TEXT("长矛先手 / 盾反"),
        TEXT("成群巡逻于村道废墟，善用投掷飞刀拉扯与短斧侧切。"), nullptr,
        {TEXT("t1_hand_axe"), TEXT("t1_bandit_dagger"), TEXT("currency_gold")},
        TEXT("t1_hand_axe"), TEXT("M_ma_chest_villager_02_orange"), EMonsterTechnique::Melee, 1.f, 225.f, 1.25f, 142.f, 0.75f, false},
    {TEXT("m_blood_zealot"), EDarkerMap::ChurchVillage, EMonsterRank::Mob, TEXT("血誓狂信徒"), TEXT("BLOOD ZEALOT"), 125.f, 30.f,
        ECombatStatus::Bleed, 28.f, TEXT("出血 +28"), TEXT("高韧武器硬拼打断"),
        TEXT("双锯齿短刃高速四连突刺，每次擦伤都迅速推高玩家出血槽。"), nullptr,
        {TEXT("cons_grease_blood"), TEXT("cons_bolus_bleed"), TEXT("stone_1")},
        TEXT("t1_bandit_dagger"), TEXT("M_ma_chest_villager_02_red"), EMonsterTechnique::Frenzy, 0.94f, 234.f, 1.42f, 128.f, 0.61f, false},
    {TEXT("m_plague_hound"), EDarkerMap::ChurchVillage, EMonsterRank::Mob, TEXT("疫病猎犬"), TEXT("PLAGUE HOUND"), 85.f, 20.f,
        ECombatStatus::Bleed, 20.f, TEXT("出血 +20"), TEXT("举盾弹开后一刀秒杀"),
        TEXT("极高移速连续扑咬，专门打断吃药与搜刮动作。"), nullptr,
        {TEXT("cons_blood_salve"), TEXT("currency_gold")},
        TEXT("t1_bandit_dagger"), TEXT("M_ma_chest_villager_02_green"), EMonsterTechnique::Lunge, 0.8f, 305.f, 1.35f, 230.f, 0.63f, false},
    {TEXT("m_executioner"), EDarkerMap::ChurchVillage, EMonsterRank::Elite, TEXT("猩红行刑官"), TEXT("SCARLET EXECUTIONER"), 340.f, 95.f,
        ECombatStatus::Bleed, 45.f, TEXT("出血 +45"), TEXT("看准快慢刀延迟后滚步"),
        TEXT("驻守教堂庭院，双手血斧施展法环经典「延迟慢刀」与蓄力处决斩。"), nullptr,
        {TEXT("reliquary_silver"), TEXT("t2_blood_curved"), TEXT("tali_feather_charm")},
        TEXT("t2_battle_axe"), TEXT("M_ma_chest_villager_02_red"), EMonsterTechnique::Melee, 1.18f, 159.f, 0.6f, 176.f, 1.13f, false},
    {TEXT("b_blood_prelate"), EDarkerMap::ChurchVillage, EMonsterRank::Boss, TEXT("血誓牧首 · 莫德雷德"), TEXT("BLOOD PRELATE MORDRED"), 1350.f, 130.f,
        ECombatStatus::Bleed, 55.f, TEXT("极强出血"), TEXT("止血苔药 + 寒冷质变打断吟唱"),
        TEXT("一阶段长镰宽域回旋挥砍；50% 血二阶段高举圣骨吟唱「猩红血潮」，地面连续喷发血柱并附带吸血。"), TEXT("猩红血潮 · 连续血爆"),
        {TEXT("rem_blood_prelate"), TEXT("whetblade_blood"), TEXT("tali_blood_exult"), TEXT("boss_blood_mask"), TEXT("treasure_blood_relic")},
        TEXT("boss_blood_scythe"), TEXT("M_ma_chest_villager_02_red"), EMonsterTechnique::BloodEruption, 1.25f, 175.f, 0.89f, 215.f, 0.83f, false},
    {TEXT("m_heavy_axe"), EDarkerMap::Multistory, EMonsterRank::Mob, TEXT("重装斧手"), TEXT("HEAVY AXEMAN"), 175.f, 65.f,
        ECombatStatus::None, 0.f, TEXT("极高削韧"), TEXT("后撤诱空挥 / 穿刺长矛"),
        TEXT("把守多层石桥，双刃战斧重劈一击即可震开轻盾。"), nullptr,
        {TEXT("t2_battle_axe"), TEXT("stone_2"), TEXT("cons_crimson_flask")},
        TEXT("t2_battle_axe"), TEXT("M_ma_chest_villager_02_dark"), EMonsterTechnique::Melee, 1.06f, 133.f, 0.77f, 160.f, 0.93f, false},
    {TEXT("m_frost_lancer"), EDarkerMap::Multistory, EMonsterRank::Mob, TEXT("寒霜骸骨枪兵"), TEXT("FROST LANCER"), 145.f, 45.f,
        ECombatStatus::Frostbite, 32.f, TEXT("冻伤 +32"), TEXT("火焰涂油 / 侧步贴身"),
        TEXT("超长距离三连突刺，狭道内极难正面强冲。"), nullptr,
        {TEXT("t2_steel_spear"), TEXT("cons_bolus_frost"), TEXT("cons_grease_frost")},
        TEXT("t2_steel_spear"), TEXT("M_ma_chest_villager_02_bright"), EMonsterTechnique::Melee, 1.04f, 156.f, 0.98f, 205.f, 0.79f, false},
    {TEXT("m_banshee"), EDarkerMap::Multistory, EMonsterRank::Mob, TEXT("怨嚎女妖"), TEXT("VAULT BANSHEE"), 120.f, 25.f,
        ECombatStatus::Frostbite, 30.f, TEXT("范围冻伤"), TEXT("飞刀打断 / 铁制火把驱雾"),
        TEXT("悬浮于秘库中层，发出预警尖啸后扩散寒霜领域，削弱玩家防御。"), nullptr,
        {TEXT("sigil_hearth"), TEXT("treasure_silver_chalice"), TEXT("stone_2")},
        TEXT("t1_bandit_dagger"), TEXT("M_ma_chest_villager_02_bright"), EMonsterTechnique::FrostNova, 0.92f, 172.f, 0.84f, 265.f, 0.7f, false},
    {TEXT("m_bladehand"), EDarkerMap::Multistory, EMonsterRank::Elite, TEXT("刃手屠夫"), TEXT("BLADEHAND"), 420.f, 90.f,
        ECombatStatus::Frostbite, 40.f, TEXT("冻伤 +40"), TEXT("重盾硬扛连段末刀反击"),
        TEXT("双臂畸变为寒铁长镰，高速旋风斩配瞬步切入，守卫上层银封匣密室。"), nullptr,
        {TEXT("reliquary_silver"), TEXT("tali_greatshield"), TEXT("t3_dwarf_sword")},
        TEXT("t2_blood_curved"), TEXT("M_ma_chest_villager_02_b"), EMonsterTechnique::Frenzy, 1.14f, 219.f, 1.42f, 150.f, 0.79f, false},
    {TEXT("b_ghost_king"), EDarkerMap::Multistory, EMonsterRank::Boss, TEXT("失魂王 · 阿尔托斯"), TEXT("GHOST KING ARTOS"), 1650.f, 145.f,
        ECombatStatus::Frostbite, 55.f, TEXT("极强冻伤"), TEXT("解冻苔药 + 火焰涂油重置冻伤"),
        TEXT("漂浮灵体施展超长寒霜剑弧与冰霜新星；50% 血二阶段唤出双残影同步瞬斩，必须听声辨位闪避。"), TEXT("霜霰新星 · 瞬步斩"),
        {TEXT("rem_ghost_king"), TEXT("whetblade_frost"), TEXT("tali_frost_heart"), TEXT("boss_frost_crown"), TEXT("treasure_ghost_crown")},
        TEXT("boss_ghost_blade"), TEXT("M_ma_chest_villager_02_b"), EMonsterTechnique::FrostBlink, 1.27f, 195.f, 1.04f, 170.f, 0.95f, false},
    {TEXT("m_jailer"), EDarkerMap::Prison, EMonsterRank::Mob, TEXT("铁链狱卒"), TEXT("IRON JAILER"), 210.f, 70.f,
        ECombatStatus::ScarletRot, 30.f, TEXT("猩红腐败 +30"), TEXT("中距战技先手削韧"),
        TEXT("挥舞带刺腐败连枷，弧形轨迹可绕过普通圆盾边缘。"), nullptr,
        {TEXT("cons_bolus_rot"), TEXT("stone_2"), TEXT("cons_crimson_flask")},
        TEXT("t3_runic_hammer"), TEXT("M_ma_chest_villager_02_dark"), EMonsterTechnique::Melee, 1.12f, 162.f, 0.86f, 185.f, 1.02f, false},
    {TEXT("m_rot_prisoner"), EDarkerMap::Prison, EMonsterRank::Mob, TEXT("腐化囚徒"), TEXT("ROTTEN INMATE"), 155.f, 40.f,
        ECombatStatus::ScarletRot, 22.f, TEXT("腐败毒雾"), TEXT("飞刀远程收尾防自爆"),
        TEXT("从监牢暗门成群涌出，死亡瞬间爆裂出 4 秒猩红腐败毒雾。"), nullptr,
        {TEXT("cons_grease_fire"), TEXT("cons_lockpick"), TEXT("currency_gold")},
        TEXT("t1_hand_axe"), TEXT("M_ma_chest_villager_02_green"), EMonsterTechnique::RotCloud, 0.96f, 186.f, 1.11f, 140.f, 0.77f, false},
    {TEXT("m_hellhound"), EDarkerMap::Prison, EMonsterRank::Mob, TEXT("地牢魔犬"), TEXT("ABYSSAL HOUND"), 135.f, 35.f,
        ECombatStatus::Bleed, 30.f, TEXT("出血 +30"), TEXT("巨盾顶防 + 战技清场"),
        TEXT("守卫监狱放风区外围，成双协同夹击扑咬。"), nullptr,
        {TEXT("tali_troll_blood"), TEXT("cons_blood_salve")},
        TEXT("t1_bandit_dagger"), TEXT("M_ma_chest_villager_02_red"), EMonsterTechnique::Lunge, 0.84f, 329.f, 1.42f, 250.f, 0.72f, false},
    {TEXT("m_cyclops"), EDarkerMap::Prison, EMonsterRank::Elite, TEXT("独眼巨汉"), TEXT("PRISON CYCLOPS"), 620.f, 160.f,
        ECombatStatus::None, 0.f, TEXT("巨岩震荡"), TEXT("贴身绕踝打断投石"),
        TEXT("可选高回报巨兽精英；远程抛掷巨岩、近身单臂震地，击败必掉古金封匣。"), nullptr,
        {TEXT("reliquary_gold"), TEXT("tali_warrior_shard"), TEXT("stone_3")},
        TEXT("boss_troll_club"), TEXT("M_ma_chest_villager_02_orange"), EMonsterTechnique::Boulder, 1.45f, 149.f, 0.7f, 700.f, 1.18f, false},
    {TEXT("b_cave_troll"), EDarkerMap::Prison, EMonsterRank::Boss, TEXT("深渊洞穴巨魔"), TEXT("ABYSSAL CAVE TROLL"), 2200.f, 200.f,
        ECombatStatus::None, 0.f, TEXT("3m 震地破防"), TEXT("出血/冻伤双异常 + 贴身读前摇滑步"),
        TEXT("一阶段 1.2 秒前摇 3 米碎地重锤与巨臂横扫；50% 血二阶段狂暴咆哮震晕，进入高频双锤连砸 + 落石冲击波。"), TEXT("半血咆哮 · 双锤连砸与落石"),
        {TEXT("rem_cave_troll"), TEXT("whetblade_somber"), TEXT("stone_3"), TEXT("treasure_troll_trophy"), TEXT("reliquary_gold")},
        nullptr, nullptr, EMonsterTechnique::Melee, 1.f, 116.f, 1.f, 255.f, 1.f, false}
};
}

TArray<FName> UMonsterDefinition::RegionalIds(EDarkerMap Map)
{
    TArray<FName> Result;
    for (const auto Rank : {EMonsterRank::Boss, EMonsterRank::Elite, EMonsterRank::Mob})
        for (const auto& Row : MonsterRows)
            if (Row.Map == Map && Row.Rank == Rank)
                Result.Add(Row.Id);
    return Result;
}

UMonsterDefinition* UMonsterDefinition::CreateNative(UObject* Outer, FName InId, bool bLoadAppearance)
{
    // M6's isolated shield scenario uses the old definition ID.
    if (InId == TEXT("guard_shield")) InId = TEXT("m_shield_guard");
    const auto* Row = Algo::FindByPredicate(MonsterRows, [InId](const FMonsterRow& Entry) { return InId == Entry.Id; });
    if (!Row) return nullptr;
    auto* Def = NewObject<UMonsterDefinition>(Outer);
    Def->Id = InId;
    Def->MapId = Row->Map;
    Def->Rank = Row->Rank;
    Def->DisplayName = FText::FromString(Row->Name);
    Def->EnglishName = FText::FromString(Row->English);
    Def->MaxHP = Row->HP;
    Def->MaxPoise = Row->Poise;
    Def->StatusType = Row->Status;
    Def->StatusBuildup = Row->Buildup;
    Def->StatusThreatText = FText::FromString(Row->StatusText);
    Def->WeaknessText = FText::FromString(Row->Weakness);
    Def->MovesetText = FText::FromString(Row->Moves);
    if (Row->PhaseTwo) Def->Phase2Summary = FText::FromString(Row->PhaseTwo);
    Def->Technique = Row->Technique;
    Def->VisualScale = Row->Size;
    Def->Speed = Row->Speed;
    Def->AttackSpeed = Row->AttackRate;
    Def->StrikeDistance = Row->Range;
    Def->DamageMultiplier = Row->DamageScale;
    Def->bShield = Row->bShield;
    if (Row->Rank == EMonsterRank::Boss) Def->Sight = 1200.f;
    for (int32 Index = 0; Index < Row->Loot.Num(); ++Index)
    {
        const FName Item = Row->Loot[Index];
        const bool bCore = Row->Rank == EMonsterRank::Boss && Index < 2;
        auto& Items = bCore ? Def->GuaranteedDrops : Def->AdditionalDrops;
        Items.Add({Item, 1, 1.f});
    }
    if (bLoadAppearance && Row->Weapon)
    {
        Def->Skin = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/SwordMotion/Villager02/Villager02.Villager02"));
        Def->Weapon = UWeaponAnimProfile::CreateNative(Def, Row->Weapon);
        if (Def->Weapon && InId == TEXT("m_jailer"))
            Def->Weapon->Mesh = LoadObject<UStaticMesh>(nullptr,
                TEXT("/Game/YI_NPC/Meshes/Human_Shared/Weapons/SM_Hammer.SM_Hammer"));
    }
    if (bLoadAppearance && Row->Tunic)
        Def->Tunic = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(
            TEXT("/Game/ModularMedievalNPC/CharacterParts/Materials/%s.%s"), Row->Tunic, Row->Tunic));
    return Def;
}

bool UMonsterDefinition::BuildLoot(FDarkerCorpseLoot& Loot, FVector Ground, FRandomStream& Random, bool bMaxLoot) const
{
    const FMonsterDrop* FirstFailure = nullptr;
    FDarkerCorpseLoot Candidate;
    Candidate.Location = Ground;
    for (const auto* Drops : {&GuaranteedDrops, &AdditionalDrops})
    {
        for (const auto& Drop : *Drops)
        {
            if (bMaxLoot || Drop.Chance >= 1.f || Random.FRand() < Drop.Chance)
            {
                if (!Candidate.Contents.Insert(DarkerItems::Create(Drop.Item, Drop.Count)))
                {
                    FirstFailure = &Drop;
                    break;
                }
            }
        }
        if (FirstFailure) break;
    }
    if (FirstFailure)
    {
        UE_LOG(LogTemp, Error, TEXT("M7 cannot place %s in the 6x4 corpse grid for %s"),
            *FirstFailure->Item.ToString(), *Id.ToString());
        return false;
    }
    Loot = MoveTemp(Candidate);
    return true;
}
