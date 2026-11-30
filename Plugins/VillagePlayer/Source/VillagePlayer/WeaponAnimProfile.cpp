#include "WeaponAnimProfile.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundBase.h"

namespace
{
UAnimSequence* Motion(const TCHAR* Name, const TCHAR* Family = TEXT(""))
{
    FString Folder(TEXT("/Game/SwordMotion/Original"));
    if (*Family) Folder /= Family;
    const FString Package = Folder / Name;
    return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name));
}

USoundBase* LoadDuelSound(const TCHAR* Name)
{
    return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/DuelAudio/%s.%s"), Name, Name));
}

UStaticMesh* PackWeapon(const TCHAR* Family, const TCHAR* Name)
{
    return LoadObject<UStaticMesh>(nullptr,
        *FString::Printf(TEXT("/Game/YI_NPC/Meshes/%s_Shared/Weapons/%s.%s"), Family, Name, Name));
}

FWeaponAttack Attack(UAnimSequence* Clip, float Start, float End, USoundBase* Sound, float Transition = 0.f, float Close = 0.f)
{
    FWeaponAttack Action;
    Action.Clip = Clip;
    Action.ContactStart = Start;
    Action.ContactEnd = End;
    Action.ChainTransition = Transition;
    Action.ChainClose = Close;
    Action.SwingSound = Sound;
    return Action;
}
}

UWeaponAnimProfile* UWeaponAnimProfile::CreateNative(UObject* Outer, FName Id)
{
    const bool bHammer = Id == TEXT("t3_runic_hammer") || Id == TEXT("boss_troll_club");
    const bool bAxe = Id == TEXT("t2_battle_axe") || Id == TEXT("boss_tomb_greatsword") || bHammer;
    const bool bSpear = Id == TEXT("t2_steel_spear") || Id == TEXT("t3_frost_halberd") || Id == TEXT("boss_blood_scythe");
    const bool bSword = Id == TEXT("t1_iron_sword") || Id == TEXT("t2_engraved_sword") || Id == TEXT("t3_dwarf_sword");
    const bool bShortBlade = Id == TEXT("t1_bandit_dagger") || Id == TEXT("t2_blood_curved") || Id == TEXT("boss_ghost_blade");
    const bool bHandAxe = Id == TEXT("t1_hand_axe");
    if (!bAxe && !bSpear && !bSword && !bHandAxe && !bShortBlade)
        return nullptr;
    auto* Profile = NewObject<UWeaponAnimProfile>(Outer);
    Profile->ItemId = Id;
    Profile->bTwoHanded = bAxe || bSpear;
    Profile->HitSound = LoadDuelSound(TEXT("guard_sword_hit"));
    if (bAxe)
    {
        const TCHAR* Family = TEXT("BattleAxe");
        Profile->Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FantasyWeapons/Meshes/SM_GreatAxe.SM_GreatAxe"));
        // The grip and blade plane are measured against the supplied equipped GLB.
        Profile->Grip = FTransform(FRotator(0, 180, 0), FVector(0, 0, 8), FVector(.95, 1.13, 1.145));
        Profile->BladeBaseLocal = FVector(-3.5, 0, 59);
        Profile->BladeTipLocal = FVector(-26, 0, 86);
        Profile->Idle = Motion(TEXT("AS_BattleAxe_Stand_Idle"), Family);
        Profile->ArmedMove = Motion(TEXT("AS_BattleAxe_Stand_RunF"), Family);
        Profile->CrouchIdle = Motion(TEXT("AS_BattleAxe_Crouch_Idle"), Family);
        Profile->Attacks = {
            Attack(Motion(TEXT("AS_BattleAxe_Stand_Attack_01"), Family), .906358f, 1.092029f, LoadDuelSound(TEXT("two_swing1")), 1.385042f, 1.835f),
            Attack(Motion(TEXT("AS_BattleAxe_Stand_Attack_02"), Family), .992820f, 1.219752f, LoadDuelSound(TEXT("two_swing2")), 1.754831f, 1.95f),
            Attack(Motion(TEXT("AS_BattleAxe_Stand_Attack_03"), Family), .9f, 1.066667f, LoadDuelSound(TEXT("two_swing3"))),
        };
        Profile->GuardStart = Motion(TEXT("AS_Bardiche_Guard_Start"), TEXT("Bardiche"));
        Profile->GuardIdle = Motion(TEXT("AS_Bardiche_Guard_Idle"), TEXT("Bardiche"));
        Profile->GuardBlock = Motion(TEXT("AS_Bardiche_Guard_Block"), TEXT("Bardiche"));
        Profile->GuardEnd = Motion(TEXT("AS_Bardiche_Guard_End"), TEXT("Bardiche"));
        Profile->GuardCounter = Attack(Motion(TEXT("AS_BattleAxe_Guard_Attack01"), Family), .758309f, .951716f, LoadDuelSound(TEXT("two_swing2")));
        Profile->Deflected = Motion(TEXT("AS_BattleAxe_Deflected"), Family);
        Profile->Equip = Motion(TEXT("AS_BattleAxe_Stand_Equip"), Family);
        Profile->Unequip = Motion(TEXT("AS_BattleAxe_Stand_Unequip"), Family);
        Profile->Damage = 44.f;
        Profile->PoiseDamage = 63.f;
        Profile->BlockSound = LoadDuelSound(TEXT("two_block1"));
        if (bHammer)
        {
            Profile->bAlignBetweenHands = true;
            Profile->Mesh = PackWeapon(TEXT("Dwarf"), TEXT("SM_Dwarf_Hammer"));
            Profile->Grip = FTransform(FRotator(0, 180, 0), FVector(0, 0, 28), FVector(1.65, 1.65, 3.05));
            Profile->BladeBaseLocal = FVector(8, 0, 18);
            Profile->BladeTipLocal = FVector(-9, 0, 22);
            Profile->Damage = 48.f;
            Profile->PoiseDamage = 70.f;
        }
    }
    else if (bSpear)
    {
        const TCHAR* Family = TEXT("Spear");
        Profile->bAlignBetweenHands = true;
        Profile->Mesh = PackWeapon(TEXT("Human"), TEXT("SM_Spear"));
        Profile->Grip = FTransform(FRotator(0, 180, 0), FVector(0, 0, 24), FVector(1.f));
        Profile->BladeBaseLocal = FVector(0, 0, 92);
        Profile->BladeTipLocal = FVector(0, 0, 115);
        Profile->Idle = Motion(TEXT("AS_Spear_Stand_idle"), Family);
        Profile->ArmedMove = Motion(TEXT("AS_Spear_Stand_runF"), Family);
        Profile->CrouchIdle = Motion(TEXT("AS_Spear_crouch_idle"), Family);
        Profile->Attacks = {
            Attack(Motion(TEXT("AS_Spear_Stand_attack01"), Family), .705744f, .803872f, LoadDuelSound(TEXT("two_swing1")), 1.082413f, 1.153290f),
            Attack(Motion(TEXT("AS_Spear_Stand_attack02"), Family), .747951f, .846259f, LoadDuelSound(TEXT("two_swing2")), 1.164792f, 1.253465f),
            Attack(Motion(TEXT("AS_Spear_Stand_attack03"), Family), .824336f, .939367f, LoadDuelSound(TEXT("two_swing3"))),
        };
        Profile->GuardStart = Motion(TEXT("AS_Spear_guard_start"), Family);
        Profile->GuardIdle = Motion(TEXT("AS_Spear_guard_idle"), Family);
        Profile->GuardBlock = Motion(TEXT("AS_Spear_guard_block_medium"), Family);
        Profile->GuardEnd = Motion(TEXT("AS_Spear_guard_end"), Family);
        Profile->GuardCounter = Attack(Motion(TEXT("AS_Spear_GuardR_Attack01"), Family), .500033f, .709718f,
            LoadDuelSound(TEXT("two_swing2")));
        Profile->Deflected = Motion(TEXT("AS_Spear_Deflected"), Family);
        Profile->Equip = Motion(TEXT("AS_Spear_Stand_equip"), Family);
        Profile->Unequip = Motion(TEXT("AS_Spear_Stand_Unequip"), Family);
        Profile->Damage = 39.f;
        Profile->PoiseDamage = 36.f;
        Profile->BlockSound = LoadDuelSound(TEXT("two_block1"));
    }
    else
    {
        const TCHAR* Family = TEXT("ArmingSword");
        Profile->Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FantasyWeapons/Meshes/SM_Sword.SM_Sword"));
        Profile->Grip = FTransform(FRotator(0, 90, 0), FVector(0, 0, -19.25 * .78), FVector(.78));
        Profile->BladeBaseLocal = FVector(0, 0, 32);
        Profile->BladeTipLocal = FVector(0, 0, Profile->Mesh ? Profile->Mesh->GetBoundingBox().Max.Z : 100.);
        Profile->Idle = Motion(TEXT("Idle"));
        Profile->ArmedMove = Motion(TEXT("ArmedMove"));
        Profile->CrouchIdle = Motion(TEXT("CrouchIdle"));
        Profile->Attacks = {
            Attack(Motion(TEXT("Attack_01")), .398520f, .603435f, LoadDuelSound(TEXT("one_swing1")), .837471f, 1.129950f),
            Attack(Motion(TEXT("Attack_02")), .400000f, .557325f, LoadDuelSound(TEXT("one_swing2")), .933333f, 1.259550f),
            Attack(Motion(TEXT("Attack_03")), .600000f, .753950f, LoadDuelSound(TEXT("one_swing3"))),
        };
        Profile->GuardStart = Motion(TEXT("AS_ArmingSword_GuardR_Start"), Family);
        Profile->GuardIdle = Motion(TEXT("GuardIdle"));
        Profile->GuardBlock = Motion(TEXT("ShieldBlock"));
        Profile->GuardEnd = Motion(TEXT("AS_ArmingSword_GuardR_End"), Family);
        Profile->GuardCounter = Attack(Motion(TEXT("AS_ArmingSword_GuardR_Attack01"), Family), .430702f, .635617f, LoadDuelSound(TEXT("one_swing2")));
        Profile->Deflected = Motion(TEXT("SwordDeflected"));
        Profile->Equip = Motion(TEXT("AS_ArmingSword_Stand_Equip"), Family);
        Profile->Unequip = Motion(TEXT("AS_ArmingSword_Stand_Unequip"), Family);
        Profile->ShieldGuardStart = Motion(TEXT("AS_HeaterShield_Guard_Start"), TEXT("HeaterShield"));
        Profile->ShieldGuardEnd = Motion(TEXT("AS_HeaterShield_Guard_End"), TEXT("HeaterShield"));
        Profile->ShieldEquip = Motion(TEXT("AS_HeaterShield_Stand_Equip"), TEXT("HeaterShield"));
        Profile->ShieldUnequip = Motion(TEXT("AS_HeaterShield_Stand_Unequip"), TEXT("HeaterShield"));
        Profile->BlockSound = LoadDuelSound(TEXT("shield_block1"));
        if (Id == TEXT("t2_engraved_sword")) Profile->Damage = 36.f;
        if (Id == TEXT("t3_dwarf_sword"))
        {
            Profile->Mesh = PackWeapon(TEXT("Dwarf"), TEXT("SM_Dwarf_Sword"));
            Profile->Grip = FTransform(FRotator::ZeroRotator, FVector(0, 0, 22), FVector(1.f));
            Profile->BladeBaseLocal = FVector(0, 0, -11);
            Profile->BladeTipLocal = FVector(0, 0, 42);
            Profile->Damage = 42.f;
        }
        if (bHandAxe)
        {
            Profile->Mesh = PackWeapon(TEXT("Human"), TEXT("SM_Axe"));
            Profile->Grip = FTransform(FRotator(0, 180, 0), FVector(0, 0, 9), FVector(1.f));
            Profile->BladeBaseLocal = FVector(-5, 0, 27);
            Profile->BladeTipLocal = FVector(-14, 0, 46);
            Profile->PoiseDamage = 36.f;
        }
        if (Id == TEXT("t1_bandit_dagger"))
        {
            Profile->Grip.SetScale3D(FVector(.49));
            Profile->AttackSpeed = 1.22f;
        }
    }
    return Profile;
}

bool UWeaponAnimProfile::MatchesSkeleton(const USkeletalMesh& CharacterMesh) const
{
    const auto Matches = [&CharacterMesh](const UAnimSequence* Clip)
    {
        return Clip && Clip->GetSkeleton() == CharacterMesh.GetSkeleton();
    };
    const UAnimSequence* Required[] = {Idle, ArmedMove, CrouchIdle, GuardStart, GuardIdle, GuardBlock,
        GuardEnd, GuardCounter.Clip, Deflected, Equip, Unequip};
    for (const auto* Clip : Required)
        if (!Matches(Clip)) return false;
    for (const FWeaponAttack& Strike : Attacks)
        if (!Matches(Strike.Clip) || Strike.ContactStart < 0.f || Strike.ContactEnd <= Strike.ContactStart
            || Strike.ContactEnd > Strike.Clip->GetPlayLength()) return false;
    return Mesh && Attacks.Num() == 3;
}
