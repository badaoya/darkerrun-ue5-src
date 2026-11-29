#include "Monsters/MonsterDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "WeaponAnimProfile.h"

UMonsterDefinition* UMonsterDefinition::CreateNative(UObject* Outer, FName InId)
{
    auto* Def = NewObject<UMonsterDefinition>(Outer);
    Def->Id = InId;
    Def->Skin = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/SwordMotion/Villager02/Villager02.Villager02"));
    const TCHAR* Material = nullptr;
    if (InId == TEXT("guard_shield"))
    {
        Def->DisplayName = NSLOCTEXT("Monsters", "ShieldGuard", "石廊盾卫");
        Def->bShield = true;
        Def->HP = 112.f;
        Def->Poise = 80.f;
        Def->Speed = 137.f;
        Def->AttackSpeed = .84f;
        Def->DamageMultiplier = .8f;
        Def->AttackOrder = {0, 1, 0};
        Def->Drops = {{TEXT("reliquary_iron"), 1, .42f}, {TEXT("mat_iron_ore"), 2, 1.f}, {TEXT("currency_gold"), 16, 1.f}};
        Material = TEXT("M_ma_chest_villager_02_green");
    }
    else if (InId == TEXT("heavy_axeman"))
    {
        Def->DisplayName = NSLOCTEXT("Monsters", "HeavyAxeman", "重装斧手");
        Def->HP = 140.f;
        Def->Poise = 115.f;
        Def->Stamina = 125.f;
        Def->AttackSpeed = .78f;
        Def->DamageMultiplier = .82f;
        Def->DeflectedSeconds = 2.25f;
        Def->Speed = 121.f;
        Def->Sight = 680.f;
        Def->StrikeDistance = 160.f;
        Def->AttackOrder = {0, 2, 1};
        Def->Drops = {{TEXT("reliquary_iron"), 1, 1.f}, {TEXT("reliquary_silver"), 1, .55f},
            {TEXT("t2_battle_axe"), 1, .55f}, {TEXT("currency_gold"), 32, 1.f}, {TEXT("mat_iron_ore"), 3, 1.f}};
        Material = TEXT("M_ma_chest_villager_02_dark");
    }
    else if (InId == TEXT("village_raider"))
    {
        Def->DisplayName = NSLOCTEXT("Monsters", "VillageRaider", "村庄匪徒");
        Def->HP = 74.f;
        Def->Poise = 50.f;
        Def->Speed = 228.f;
        Def->AttackSpeed = 1.3f;
        Def->DamageMultiplier = .65f;
        Def->Sight = 1000.f;
        Def->PatrolRadius = 280.f;
        Def->AttackOrder = {1, 0, 2};
        Def->Drops = {{TEXT("cons_bandage"), 1, 1.f}, {TEXT("currency_gold"), 11, 1.f}, {TEXT("mat_iron_ore"), 1, .65f}};
        Material = TEXT("M_ma_chest_villager_02_orange");
    }
    else return nullptr;
    Def->Weapon = UWeaponAnimProfile::CreateNative(Def, InId == TEXT("heavy_axeman") ? TEXT("t2_battle_axe") : TEXT("t1_iron_sword"));
    Def->Tunic = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/ModularMedievalNPC/CharacterParts/Materials/%s.%s"), Material, Material));
    return Def;
}

FDarkerCorpseLoot UMonsterDefinition::RollLoot(FVector Ground, FRandomStream& Random) const
{
    FDarkerCorpseLoot Result;
    Result.Location = Ground;
    for (const auto& Drop : Drops)
        if (Drop.Chance >= 1.f || Random.FRand() < Drop.Chance)
            Result.Contents.Insert(DarkerItems::Create(Drop.Item, Drop.Count));
    return Result;
}
