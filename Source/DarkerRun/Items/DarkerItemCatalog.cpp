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
    {
        auto& Item = Add(TEXT("t1_iron_sword"), TEXT("铁制武装剑"), TEXT("营地可免费补给的单手铁剑，平衡耐用。"), {1, 3}, 2.f, 1, C::Weapon, R::Common, 30, E::MainHand);
        Item.BaseDamage = 26.f;
        Item.BasePoiseDamage = 18.f;
        Item.SkillCooldown = 8.f;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("ready_thrust");
        Item.SkillName = TEXT("准备架势 · 突刺");
    }
    {
        auto& Item = Add(TEXT("t1_hand_axe"), TEXT("单手铁斧"), TEXT("短柄重刃铁斧，适合配盾近身压制。"), {2, 2}, 2.3f, 1, C::Weapon, R::Common, 34, E::MainHand);
        Item.BaseDamage = 29.f;
        Item.BasePoiseDamage = 22.f;
        Item.SkillCooldown = 12.f;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("barbaric_roar");
        Item.SkillName = TEXT("野蛮咆哮");
    }
    {
        auto& Item = Add(TEXT("t1_bandit_dagger"), TEXT("劫匪锯齿短刃"), TEXT("带倒刺的短刃，攻速极快且天生附带出血。"), {1, 2}, 1.f, 1, C::Weapon, R::Common, 32, E::MainHand);
        Item.BaseDamage = 19.f;
        Item.BasePoiseDamage = 10.f;
        Item.SkillCooldown = 5.f;
        Item.InnateStatusBuildup = 35.f;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("quickstep");
        Item.SkillName = TEXT("碎步");
        Item.InnateStatus = ECombatStatus::Bleed;
    }
    {
        auto& Item = Add(TEXT("t2_engraved_sword"), TEXT("雕花精钢剑"), TEXT("精钢剑刃轻盈锐利，受无数雇佣兵信赖。"), {1, 3}, 2.2f, 1, C::Weapon, R::Uncommon, 88, E::MainHand);
        Item.BaseDamage = 35.f;
        Item.BasePoiseDamage = 22.f;
        Item.SkillCooldown = 9.f;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("sword_dance");
        Item.SkillName = TEXT("剑舞");
    }
    {
        auto& Item = Add(TEXT("t2_battle_axe"), TEXT("双刃战斧"), TEXT("沉重双手巨斧，装备时收起副手盾，一斧破架。"), {2, 4}, 5.2f, 1, C::Weapon, R::Uncommon, 92, E::MainHand);
        Item.BaseDamage = 46.f;
        Item.BasePoiseDamage = 38.f;
        Item.SkillCooldown = 10.f;
        Item.bTwoHanded = true;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("whirlwind");
        Item.SkillName = TEXT("回旋重劈");
    }
    {
        auto& Item = Add(TEXT("t2_steel_spear"), TEXT("精钢长矛"), TEXT("双手长柄枪矛，在狭长石廊具备绝对先手距离。"), {1, 4}, 3.3f, 1, C::Weapon, R::Uncommon, 90, E::MainHand);
        Item.BaseDamage = 38.f;
        Item.BasePoiseDamage = 28.f;
        Item.SkillCooldown = 8.f;
        Item.bTwoHanded = true;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("piercing_thrust");
        Item.SkillName = TEXT("贯通突刺");
    }
    {
        auto& Item = Add(TEXT("t2_blood_curved"), TEXT("血誓弯刀"), TEXT("山地教堂血誓教徒的祭祀弯刀，刃口渗出暗红血纹。"), {1, 3}, 2.4f, 1, C::Weapon, R::Rare, 120, E::MainHand);
        Item.BaseDamage = 32.f;
        Item.BasePoiseDamage = 18.f;
        Item.SkillCooldown = 9.f;
        Item.InnateStatusBuildup = 50.f;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("blood_blade");
        Item.SkillName = TEXT("血刃斩");
        Item.InnateStatus = ECombatStatus::Bleed;
    }
    {
        auto& Item = Add(TEXT("t3_dwarf_sword"), TEXT("铭纹矮人雕花剑"), TEXT("以炉火铭纹锻打的矮人名剑，兼具拔刀速度与杀伤。"), {1, 3}, 2.8f, 1, C::Weapon, R::Epic, 175, E::MainHand);
        Item.BaseDamage = 45.f;
        Item.BasePoiseDamage = 26.f;
        Item.SkillCooldown = 8.f;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("golden_draw");
        Item.SkillName = TEXT("黄金居合");
    }
    {
        auto& Item = Add(TEXT("t3_runic_hammer"), TEXT("铭纹符文战锤"), TEXT("刻满炉火符文的巨型双手战锤，专为击碎重甲与首领韧性而生。"), {2, 4}, 6.4f, 1, C::Weapon, R::Epic, 185, E::MainHand);
        Item.BaseDamage = 56.f;
        Item.BasePoiseDamage = 48.f;
        Item.SkillCooldown = 12.f;
        Item.bTwoHanded = true;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("lions_claw");
        Item.SkillName = TEXT("狮子斩");
    }
    {
        auto& Item = Add(TEXT("t3_frost_halberd"), TEXT("幽霜长戟"), TEXT("秘库寒铁铸成的长戟，挥舞时拖曳刺骨冰霜。"), {2, 4}, 5.f, 1, C::Weapon, R::Epic, 180, E::MainHand);
        Item.BaseDamage = 48.f;
        Item.BasePoiseDamage = 36.f;
        Item.SkillCooldown = 11.f;
        Item.InnateStatusBuildup = 55.f;
        Item.bTwoHanded = true;
        Item.bCanInfuse = true;
        Item.SkillId = TEXT("ice_storm");
        Item.SkillName = TEXT("寒冰风暴");
        Item.InnateStatus = ECombatStatus::Frostbite;
    }
    {
        auto& Item = Add(TEXT("boss_tomb_greatsword"), TEXT("墓穴骑士大剑"), TEXT("墓穴骑士长瓦尔登的佩剑，圣律金辉仍附于宽厚剑脊。"), {2, 4}, 6.f, 1, C::Weapon, R::Legendary, 360, E::MainHand);
        Item.BaseDamage = 58.f;
        Item.BasePoiseDamage = 46.f;
        Item.SkillCooldown = 12.f;
        Item.bTwoHanded = true;
        Item.bBossWeapon = true;
        Item.SkillId = TEXT("golden_pressure");
        Item.SkillName = TEXT("圣律剑压");
    }
    {
        auto& Item = Add(TEXT("boss_blood_scythe"), TEXT("血誓牧首镰"), TEXT("血誓牧首莫德雷德的祭血长镰，收割生灵时令伤口沸腾。"), {2, 4}, 4.6f, 1, C::Weapon, R::Legendary, 390, E::MainHand);
        Item.BaseDamage = 50.f;
        Item.BasePoiseDamage = 32.f;
        Item.SkillCooldown = 13.f;
        Item.InnateStatusBuildup = 85.f;
        Item.bTwoHanded = true;
        Item.bBossWeapon = true;
        Item.SkillId = TEXT("scarlet_tide");
        Item.SkillName = TEXT("猩红血潮");
        Item.InnateStatus = ECombatStatus::Bleed;
    }
    {
        auto& Item = Add(TEXT("boss_ghost_blade"), TEXT("失魂王霜刃"), TEXT("失魂王阿尔托斯的灵体长刃，轻若无物却能冻结灵魂。"), {1, 4}, 3.1f, 1, C::Weapon, R::Legendary, 420, E::MainHand);
        Item.BaseDamage = 52.f;
        Item.BasePoiseDamage = 30.f;
        Item.SkillCooldown = 10.f;
        Item.InnateStatusBuildup = 80.f;
        Item.bBossWeapon = true;
        Item.SkillId = TEXT("ghost_step");
        Item.SkillName = TEXT("幽魂瞬斩");
        Item.InnateStatus = ECombatStatus::Frostbite;
    }
    {
        auto& Item = Add(TEXT("boss_troll_club"), TEXT("巨魔碎岩重锤"), TEXT("以洞穴巨魔断牙与黑铁箍制的骇人巨锤，单凭重量便足以裂地。"), {2, 4}, 8.2f, 1, C::Weapon, R::Legendary, 480, E::MainHand);
        Item.BaseDamage = 68.f;
        Item.BasePoiseDamage = 62.f;
        Item.SkillCooldown = 15.f;
        Item.bTwoHanded = true;
        Item.bBossWeapon = true;
        Item.SkillId = TEXT("troll_slam");
        Item.SkillName = TEXT("地裂双砸");
    }
    {
        auto& Item = Add(TEXT("t1_round_shield"), TEXT("铁箍木盾"), TEXT("铁箍加固的橡木圆盾，稳定格挡正面来袭。"), {2, 2}, 2.5f, 1, C::Shield, R::Common, 25, E::OffHand);
        Item.BlockMitigationPct = 65.f;
        Item.GuardPoise = 40.f;
        Item.bCanBlock = true;
    }
    {
        auto& Item = Add(TEXT("t1_buckler"), TEXT("弹反小圆盾"), TEXT("极轻的金属小盾，虽减伤偏低但弹刀判定窗口极宽。"), {2, 2}, 1.4f, 1, C::Shield, R::Uncommon, 55, E::OffHand);
        Item.BlockMitigationPct = 45.f;
        Item.GuardPoise = 30.f;
        Item.bCanBlock = true;
    }
    Add(TEXT("t1_iron_torch"), TEXT("铁制火把"), TEXT("照亮幽暗地牢死角，副手轻击可点燃并驱散寒雾。"), {1, 2}, 1.f, 1, C::OffHandTool, R::Common, 16, E::OffHand);
    {
        auto& Item = Add(TEXT("t2_steel_shield"), TEXT("精钢尖底盾"), TEXT("精钢锻打的鸢形盾，稳健兼顾视野、减伤与抗破防。"), {2, 3}, 3.6f, 1, C::Shield, R::Uncommon, 78, E::OffHand);
        Item.BlockMitigationPct = 82.f;
        Item.GuardPoise = 65.f;
        Item.bCanBlock = true;
    }
    {
        auto& Item = Add(TEXT("t3_plank_shield"), TEXT("铭纹巨型重盾"), TEXT("以守护铭纹强化的巨盾，几乎能正面吃下洞穴巨魔重砸。"), {3, 3}, 5.5f, 1, C::Shield, R::Epic, 155, E::OffHand);
        Item.BlockMitigationPct = 96.f;
        Item.GuardPoise = 95.f;
        Item.bCanBlock = true;
    }
    {
        auto& Item = Add(TEXT("t1_hood"), TEXT("旅人布兜帽"), TEXT("轻便防尘的粗麻兜帽，毫无负重压力。"), {1, 1}, 0.8f, 1, C::Head, R::Common, 14, E::Head);
        Item.ArmorDefense = 3.f;
        Item.ArmorPoise = 2.f;
    }
    {
        auto& Item = Add(TEXT("t1_cloth_tunic"), TEXT("粗布护衣"), TEXT("厚布与皮扣缝制的轻便护衣，适合轻载跑图。"), {2, 2}, 1.8f, 1, C::Chest, R::Common, 20, E::Chest);
        Item.ArmorDefense = 8.f;
        Item.ArmorPoise = 6.f;
    }
    {
        auto& Item = Add(TEXT("t1_gloves"), TEXT("皮质护手"), TEXT("磨旧的硬牛皮护手，保护指节与腕部。"), {1, 1}, 0.7f, 1, C::Hands, R::Common, 12, E::Hands);
        Item.ArmorDefense = 2.f;
        Item.ArmorPoise = 2.f;
    }
    {
        auto& Item = Add(TEXT("t1_boots"), TEXT("旅人长靴"), TEXT("轻巧静音的软底皮靴，适合暗影潜行。"), {2, 1}, 1.1f, 1, C::Legs, R::Common, 15, E::Legs);
        Item.ArmorDefense = 3.f;
        Item.ArmorPoise = 4.f;
    }
    {
        auto& Item = Add(TEXT("t2_helm"), TEXT("精钢巡卫面甲"), TEXT("带护鼻梁的精钢战盔，大幅降低爆头风险。"), {2, 2}, 2.f, 1, C::Head, R::Uncommon, 52, E::Head);
        Item.ArmorDefense = 8.f;
        Item.ArmorPoise = 9.f;
    }
    {
        auto& Item = Add(TEXT("t2_chain_hauberk"), TEXT("精钢链甲"), TEXT("细密铆接的精钢锁子甲，穿戴时最大生命 +10。"), {2, 3}, 4.2f, 1, C::Chest, R::Uncommon, 78, E::Chest);
        Item.ArmorDefense = 16.f;
        Item.ArmorPoise = 16.f;
        Item.BonusMaxHP = 10;
    }
    {
        auto& Item = Add(TEXT("t2_gauntlets"), TEXT("链环钢护手"), TEXT("加固腕甲的精钢手套，稳固挥击握力。"), {2, 1}, 1.4f, 1, C::Hands, R::Uncommon, 40, E::Hands);
        Item.ArmorDefense = 5.f;
        Item.ArmorPoise = 6.f;
    }
    {
        auto& Item = Add(TEXT("t2_greaves"), TEXT("巡卫钢胫甲"), TEXT("覆盖膝盖与小腿的精钢护腿，兼顾机动与防御。"), {2, 2}, 2.f, 1, C::Legs, R::Uncommon, 48, E::Legs);
        Item.ArmorDefense = 7.f;
        Item.ArmorPoise = 7.f;
    }
    {
        auto& Item = Add(TEXT("t3_helm"), TEXT("铭纹领主战盔"), TEXT("饰有暗金脊线的全封闭领主头盔，韧性出众。"), {2, 2}, 3.2f, 1, C::Head, R::Epic, 115, E::Head);
        Item.ArmorDefense = 14.f;
        Item.ArmorPoise = 18.f;
    }
    {
        auto& Item = Add(TEXT("t3_lord_plate"), TEXT("铭纹领主板甲"), TEXT("以守护铭纹锻铸的重型板甲，穿戴时最大生命 +30。"), {3, 3}, 6.8f, 1, C::Chest, R::Epic, 165, E::Chest);
        Item.ArmorDefense = 26.f;
        Item.ArmorPoise = 30.f;
        Item.BonusMaxHP = 30;
    }
    {
        auto& Item = Add(TEXT("t3_gauntlets"), TEXT("领主板甲手甲"), TEXT("层叠钢叶构成的厚重手甲，硬拼不怯。"), {2, 1}, 2.4f, 1, C::Hands, R::Epic, 92, E::Hands);
        Item.ArmorDefense = 10.f;
        Item.ArmorPoise = 12.f;
    }
    {
        auto& Item = Add(TEXT("t3_greaves"), TEXT("领主重铁胫甲"), TEXT("沉重如磐石的板甲护腿，稳住每一次重劈下盘。"), {2, 2}, 3.4f, 1, C::Legs, R::Epic, 105, E::Legs);
        Item.ArmorDefense = 12.f;
        Item.ArmorPoise = 14.f;
    }
    {
        auto& Item = Add(TEXT("boss_blood_mask"), TEXT("血誓白面具"), TEXT("血誓教团高阶司祭的苍白面具，闻血而狂。"), {2, 2}, 1.5f, 1, C::Head, R::Epic, 190, E::Head);
        Item.ArmorDefense = 7.f;
        Item.ArmorPoise = 6.f;
    }
    {
        auto& Item = Add(TEXT("boss_frost_crown"), TEXT("失魂王冰冠"), TEXT("永不融化的冰晶王冠，令持有者的寒霜招式更为致命。"), {2, 2}, 1.8f, 1, C::Head, R::Epic, 210, E::Head);
        Item.ArmorDefense = 8.f;
        Item.ArmorPoise = 8.f;
    }
    Add(TEXT("tali_blood_exult"), TEXT("鲜血君王的欢愉"), TEXT("猩红祭血护符。周围触发「出血」后 8 秒内攻击力 +18%。"), {1, 1}, 0.4f, 1, C::Talisman, R::Epic, 210, E::Talisman1);
    Add(TEXT("tali_frost_heart"), TEXT("寒霜之心"), TEXT("冻结在琥珀中的冰晶之心。对冻伤目标造成伤害 +20%。"), {1, 1}, 0.4f, 1, C::Talisman, R::Epic, 210, E::Talisman1);
    Add(TEXT("tali_crag_dagger"), TEXT("碎岩刺剑护符"), TEXT("削韧伤害 +25%；跪地处决命中时回复 25% 最大生命。"), {1, 1}, 0.4f, 1, C::Talisman, R::Rare, 145, E::Talisman1);
    {
        auto& Item = Add(TEXT("tali_greatshield"), TEXT("龙徽大盾护符"), TEXT("刻有古龙巨盾的古老徽记。全物理减伤 +12%，架势抗破防 +30%。"), {1, 1}, 0.6f, 1, C::Talisman, R::Epic, 220, E::Talisman1);
        Item.ArmorDefense = 12.f;
    }
    Add(TEXT("tali_curved_counter"), TEXT("曲剑反击徽章"), TEXT("成功举盾格挡后的 2 秒内，下一次反击伤害 +28%。"), {1, 1}, 0.4f, 1, C::Talisman, R::Rare, 140, E::Talisman1);
    Add(TEXT("tali_feather_charm"), TEXT("轻羽风行坠饰"), TEXT("处于「轻载」状态时，额外提高移动速度 8%。"), {1, 1}, 0.2f, 1, C::Talisman, R::Rare, 135, E::Talisman1);
    Add(TEXT("tali_warrior_shard"), TEXT("战士壶碎片"), TEXT("承载百战勇士残魂的陶片。Q 键战技伤害 +20%，冷却时间 -18%。"), {1, 1}, 0.5f, 1, C::Talisman, R::Epic, 240, E::Talisman1);
    {
        auto& Item = Add(TEXT("tali_troll_blood"), TEXT("巨魔血石"), TEXT("暗红脉动的巨兽血晶。最大生命 +35，全异常抗性 +30。"), {1, 1}, 0.6f, 1, C::Talisman, R::Rare, 160, E::Talisman1);
        Item.BonusMaxHP = 35;
    }
    Add(TEXT("tali_greed_scarab"), TEXT("黄金圣甲虫戒"), TEXT("搜刮尸箱与开匣速度 +35%，撤离带回金币结算额外 +20%。"), {1, 1}, 0.3f, 1, C::Talisman, R::Rare, 150, E::Talisman1);
    Add(TEXT("tali_rot_amber"), TEXT("净腐琥珀吊坠"), TEXT("驱散污秽的琥珀吊坠。出血、冻伤与猩红腐败抗性 +65。"), {1, 1}, 0.3f, 1, C::Talisman, R::Uncommon, 95, E::Talisman1);
    Add(TEXT("cons_bandage"), TEXT("亚麻绷带"), TEXT("基础止血卷带。按 [4] 使用，2.5 秒回复 30 点生命。"), {1, 1}, 0.2f, 5, C::Consumable, R::Common, 10, E::None);
    Add(TEXT("cons_crimson_flask"), TEXT("深红圣露瓶"), TEXT("浓缩圣露血瓶。按 [4] 一秒瞬回 70 点生命，Boss 战救命核心。"), {1, 2}, 0.6f, 3, C::Consumable, R::Rare, 45, E::None);
    Add(TEXT("cons_blood_salve"), TEXT("古血再生膏"), TEXT("涂抹后 15 秒内持续恢复 90 点生命，适合长线拉扯。"), {1, 1}, 0.3f, 3, C::Consumable, R::Uncommon, 28, E::None);
    Add(TEXT("cons_bolus_bleed"), TEXT("止血苔药"), TEXT("立即清空当前「出血」累积槽，山地教堂必备。"), {1, 1}, 0.1f, 5, C::Consumable, R::Uncommon, 18, E::None);
    Add(TEXT("cons_bolus_frost"), TEXT("解冻苔药"), TEXT("立即解除「冻伤」易伤状态并清空寒霜累积槽。"), {1, 1}, 0.1f, 5, C::Consumable, R::Uncommon, 18, E::None);
    Add(TEXT("cons_bolus_rot"), TEXT("抗腐苔药"), TEXT("根除「猩红腐败」持续掉血，暗黑监狱必备。"), {1, 1}, 0.1f, 5, C::Consumable, R::Rare, 26, E::None);
    Add(TEXT("cons_grease_blood"), TEXT("血脂涂油"), TEXT("涂抹在武器刃面，45 秒内每次命中附加出血累积 35。"), {1, 1}, 0.2f, 3, C::Consumable, R::Uncommon, 24, E::None);
    Add(TEXT("cons_grease_frost"), TEXT("寒霜涂油"), TEXT("涂抹在武器刃面，45 秒内每次命中附加冻伤累积 35。"), {1, 1}, 0.2f, 3, C::Consumable, R::Uncommon, 24, E::None);
    Add(TEXT("cons_grease_fire"), TEXT("火焰涂油"), TEXT("点燃兵刃 45 秒，附加火焰伤害并重置目标已触发的冻伤。"), {1, 1}, 0.2f, 3, C::Consumable, R::Uncommon, 22, E::None);
    Add(TEXT("cons_throwing_knife"), TEXT("铁制飞刀"), TEXT("快捷投掷远程引怪、收残血，并阻止 Boss 韧性槽回落。"), {1, 1}, 0.1f, 10, C::Consumable, R::Common, 6, E::None);
    Add(TEXT("cons_lockpick"), TEXT("撬锁器"), TEXT("静默开启上锁的暗室宝箱，避免破门声惊动周遭精英。"), {1, 1}, 0.1f, 5, C::Consumable, R::Uncommon, 20, E::None);
    {
        auto& Item = Add(TEXT("reliquary_iron"), TEXT("铁封匣"), TEXT("旧铁封印下的沉重礼匣。带回营地可完好取出铭纹与锻造石。"), {2, 2}, 4.f, 1, C::Reliquary, R::Rare, 135, E::None);
        Item.FieldBreakOutputs = {{TEXT("mat_iron_ore"), 2}, {TEXT("currency_gold"), 35}};
        Item.HideoutOpenOutputs = {{TEXT("sigil_hearth"), 1}, {TEXT("stone_1"), 1}, {TEXT("treasure_silver_chalice"), 1}};
    }
    {
        auto& Item = Add(TEXT("reliquary_silver"), TEXT("银封匣"), TEXT("精雕银箍封印的贵族宝匣，蕴藏双铭纹、中阶锻造石与护符。"), {2, 3}, 6.8f, 1, C::Reliquary, R::Epic, 260, E::None);
        Item.FieldBreakOutputs = {{TEXT("mat_iron_ore"), 3}, {TEXT("currency_gold"), 85}};
        Item.HideoutOpenOutputs = {{TEXT("sigil_ward"), 1}, {TEXT("sigil_hearth"), 1}, {TEXT("stone_2"), 1}};
    }
    {
        auto& Item = Add(TEXT("reliquary_gold"), TEXT("古金封匣"), TEXT("暗黑监狱深处出土的王室金匣，极具重量但回报惊人。"), {2, 3}, 8.f, 1, C::Reliquary, R::Legendary, 460, E::None);
        Item.FieldBreakOutputs = {{TEXT("mat_iron_ore"), 5}, {TEXT("currency_gold"), 180}};
        Item.HideoutOpenOutputs = {{TEXT("sigil_ward"), 2}, {TEXT("stone_3"), 1}};
    }
    Add(TEXT("stone_1"), TEXT("锻造石 [1]"), TEXT("用于将武器强化至 +1 ~ +2。建议塞入安全袋。"), {1, 1}, 0.2f, 10, C::Stone, R::Uncommon, 35, E::None);
    Add(TEXT("stone_2"), TEXT("锻造石 [2]"), TEXT("高纯度精钢磨石，可将武器强化至 +3 ~ +4。"), {1, 1}, 0.3f, 10, C::Stone, R::Rare, 80, E::None);
    Add(TEXT("stone_3"), TEXT("失色锻造石 [3]"), TEXT("极为稀有的暗金失色石，可将武器锻至满级 +5 或重铸首领神兵。"), {1, 1}, 0.4f, 10, C::Stone, R::Legendary, 210, E::None);
    Add(TEXT("whetblade_iron"), TEXT("铁律砥石"), TEXT("【永久解锁】带回营地后永久解锁「厚重」与「锋利」武器质变。"), {1, 2}, 0.8f, 1, C::Whetblade, R::Epic, 260, E::None);
    Add(TEXT("whetblade_blood"), TEXT("鲜血砥石"), TEXT("【永久解锁】带回营地后永久解锁「鲜血（出血）」武器质变。"), {1, 2}, 0.8f, 1, C::Whetblade, R::Epic, 320, E::None);
    Add(TEXT("whetblade_frost"), TEXT("幽霜砥石"), TEXT("【永久解锁】带回营地后永久解锁「寒冷（冻伤）」武器质变。"), {1, 2}, 0.8f, 1, C::Whetblade, R::Epic, 340, E::None);
    Add(TEXT("whetblade_somber"), TEXT("失色古砥石"), TEXT("【永久解锁】带回营地后降低 +4/+5 强化费用 25%。"), {1, 2}, 0.8f, 1, C::Whetblade, R::Legendary, 420, E::None);
    {
        auto& Item = Add(TEXT("rem_tomb_knight"), TEXT("墓穴骑士的追忆"), TEXT("【永久图纸】在打造台献祭后永久解锁「墓穴骑士大剑」锻造图纸。"), {1, 2}, 0.3f, 1, C::Remembrance, R::Legendary, 300, E::None);
        Item.UnlocksWeaponId = TEXT("boss_tomb_greatsword");
    }
    {
        auto& Item = Add(TEXT("rem_blood_prelate"), TEXT("血誓牧首的追忆"), TEXT("【永久图纸】在打造台献祭后永久解锁「血誓牧首镰」锻造图纸。"), {1, 2}, 0.3f, 1, C::Remembrance, R::Legendary, 360, E::None);
        Item.UnlocksWeaponId = TEXT("boss_blood_scythe");
    }
    {
        auto& Item = Add(TEXT("rem_ghost_king"), TEXT("失魂王的追忆"), TEXT("【永久图纸】在打造台献祭后永久解锁「失魂王霜刃」锻造图纸。"), {1, 2}, 0.3f, 1, C::Remembrance, R::Legendary, 400, E::None);
        Item.UnlocksWeaponId = TEXT("boss_ghost_blade");
    }
    {
        auto& Item = Add(TEXT("rem_cave_troll"), TEXT("洞穴巨魔的追忆"), TEXT("【永久图纸】在打造台献祭后永久解锁「巨魔碎岩重锤」锻造图纸。"), {2, 2}, 0.5f, 1, C::Remembrance, R::Legendary, 480, E::None);
        Item.UnlocksWeaponId = TEXT("boss_troll_club");
    }
    Add(TEXT("sigil_hearth"), TEXT("炉火铭纹"), TEXT("记录炉火誓词的刻片，用于升级营地与锻造攻击向高阶装备。"), {1, 1}, 0.2f, 10, C::Sigil, R::Rare, 65, E::None);
    Add(TEXT("sigil_ward"), TEXT("守护铭纹"), TEXT("镌刻守护誓约的稀有刻片，用于升级 Lv3 营地与锻造重甲重盾。"), {1, 1}, 0.2f, 10, C::Sigil, R::Epic, 110, E::None);
    Add(TEXT("mat_iron_ore"), TEXT("粗炼铁矿"), TEXT("基础锻造矿料，可从封匣强拆或矿脉战利品获得。"), {1, 1}, 0.4f, 20, C::Material, R::Common, 6, E::None);
    Add(TEXT("currency_gold"), TEXT("旧朝金币"), TEXT("营地通用的旧王朝金币，用于锻造、强化与营地升级。"), {1, 1}, 0.01f, 999, C::Currency, R::Uncommon, 1, E::None);
    Add(TEXT("treasure_silver_chalice"), TEXT("圣堂银杯"), TEXT("旧圣堂的银制礼器，轻巧易入安全袋。"), {1, 2}, 1.2f, 1, C::Treasure, R::Rare, 95, E::None);
    Add(TEXT("treasure_blood_relic"), TEXT("血誓圣骨匣"), TEXT("镶嵌血红宝石的祭坛圣物，极受黑市商贩垂涎。"), {1, 2}, 1.5f, 1, C::Treasure, R::Epic, 195, E::None);
    Add(TEXT("treasure_ghost_crown"), TEXT("失魂王冠残片"), TEXT("寒霜秘库王者遗留的金冠碎片，散发冷冽微光。"), {2, 1}, 1.8f, 1, C::Treasure, R::Epic, 280, E::None);
    Add(TEXT("treasure_troll_trophy"), TEXT("巨魔断牙"), TEXT("深渊洞穴巨魔的骇人獠牙，象征征服暗黑监狱的荣耀。"), {2, 2}, 3.f, 1, C::Treasure, R::Legendary, 450, E::None);
    Add(TEXT("treasure_gold_platter"), TEXT("古朝祭典金盘"), TEXT("纯金浮雕祭盘，占格偏大但价值连城。"), {2, 2}, 3.5f, 1, C::Treasure, R::Legendary, 520, E::None);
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
        Item.ReliquaryTier = Definition->Rarity == R::Legendary ? 3 : Definition->Rarity == R::Epic ? 2 : 1;
        Item.TableVersion = 2;
    }
    return Item;
}

const TArray<FDarkerItemYield>& DarkerItems::HideoutOpenOutputs(const FDarkerItemDefinition& Definition, int32 TableVersion)
{
    if (TableVersion <= 1)
    {
        static const TArray<FDarkerItemYield> LegacyIron = {{TEXT("sigil_hearth"), 1}, {TEXT("treasure_silver_chalice"), 1}};
        static const TArray<FDarkerItemYield> LegacySilver = {{TEXT("sigil_ward"), 1}, {TEXT("sigil_hearth"), 1},
            {TEXT("treasure_silver_chalice"), 1}};
        if (Definition.ItemId == TEXT("reliquary_iron"))
            return LegacyIron;
        if (Definition.ItemId == TEXT("reliquary_silver"))
            return LegacySilver;
    }
    return Definition.HideoutOpenOutputs;
}

FLinearColor DarkerItems::RarityColor(R Rarity)
{
    switch (Rarity)
    {
    case R::Uncommon: return FLinearColor(.37f,.54f,.30f);
    case R::Rare: return FLinearColor(.36f,.57f,.73f);
    case R::Legendary: return FLinearColor(.83f, .65f, .30f);
    case R::Epic: return FLinearColor(.63f,.45f,.76f);
    default: return FLinearColor(.62f,.56f,.43f);
    }
}

FString DarkerItems::Name(FName Id)
{
    const auto* Definition = Find(Id);
    return Definition ? Definition->DisplayName : Id.ToString();
}
