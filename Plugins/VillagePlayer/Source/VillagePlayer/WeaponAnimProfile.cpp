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
    const bool bAxe = Id == TEXT("t2_battle_axe");
    if (!bAxe && Id != TEXT("t1_iron_sword"))
        return nullptr;
    auto* Profile = NewObject<UWeaponAnimProfile>(Outer);
    Profile->ItemId = Id;
    Profile->bTwoHanded = bAxe;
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
        Profile->StaminaCost = 22.f;
        Profile->GuardCostMultiplier = 1.25f;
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
