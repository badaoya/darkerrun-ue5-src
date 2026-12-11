#include "VillagePlayer.h"
#include "Animation/AnimSequence.h"
#include "CombatAttributeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SwordViewPose.h"
#include "WeaponTraceComponent.h"

namespace
{
void SetInfusionAppearance(UStaticMeshComponent& Blade, FName Infusion)
{
    UMaterialInterface* Rim = nullptr;
    if (!Infusion.IsNone() && Blade.GetStaticMesh())
    {
        const FString Name = TEXT("MI_M7Infusion_") + Infusion.ToString();
        Rim = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(
            TEXT("/Game/FantasyWeapons/Materials/%s.%s"), *Name, *Name));
    }
    Blade.EmptyOverrideMaterials();
    const bool bIsFrost = Infusion == TEXT("Frost");
    const bool bIsBlood = Infusion == TEXT("Blood");
    // Preserve Frost overlay asset & emission for M7 parity while eliminating neon-pink Blood overlay.
    UMaterialInterface* OverlayToApply = bIsBlood ? nullptr : Rim;
    Blade.bDisallowNanite = OverlayToApply != nullptr;
    Blade.SetOverlayMaterial(OverlayToApply);
    if (!Rim) return;

    FLinearColor Color;
    if (!Rim->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("RimColor")), Color)) return;
    const FLinearColor ClampedTint(
        FMath::Clamp(Color.R, 0.f, 1.f),
        FMath::Clamp(Color.G, 0.f, 1.f),
        FMath::Clamp(Color.B, 0.f, 1.f), 1.f);
    if (OverlayToApply && !bIsFrost)
    {
        if (auto* DynamicRim = UMaterialInstanceDynamic::Create(Rim, &Blade))
        {
            DynamicRim->SetVectorParameterValue(TEXT("RimColor"), ClampedTint * 0.25f);
            Blade.SetOverlayMaterial(DynamicRim);
        }
    }
    for (int32 Slot = 0; Slot < Blade.GetNumMaterials(); ++Slot)
    {
        const auto* Original = Blade.GetMaterial(Slot);
        if (!Original || Original->GetFName() != TEXT("MI_M7ForgedSteel")) continue;
        if (auto* Steel = Blade.CreateDynamicMaterialInstance(Slot))
        {
            if (bIsFrost)
            {
                Steel->SetVectorParameterValue(TEXT("FinishColor"), FLinearColor(.09f, .10f, .14f) + ClampedTint * .22f);
                Steel->SetVectorParameterValue(TEXT("InfusionEmission"), ClampedTint * .48f);
            }
            else if (bIsBlood)
            {
                // Grounded dark iron forged blade with subtle dried-blood specular tint (zero neon pink).
                Steel->SetVectorParameterValue(TEXT("FinishColor"), FLinearColor(.10f, .032f, .036f));
                Steel->SetVectorParameterValue(TEXT("InfusionEmission"), FLinearColor(.032f, .004f, .005f));
            }
            else
            {
                Steel->SetVectorParameterValue(TEXT("FinishColor"), FLinearColor(.09f, .09f, .10f) + ClampedTint * .16f);
                Steel->SetVectorParameterValue(TEXT("InfusionEmission"), ClampedTint * .035f);
            }
        }
    }
}
}

void ADarkSwordCharacter::SetBladeInfusionAppearance(FName Infusion)
{
    if (Blade)
        SetInfusionAppearance(*Blade, Infusion);
}

void AVillagePlayerController::ServerSyncLoadout_Implementation(FName MainHandItemId, FName OffHandItemId, FName InfusionAppearance, bool bStowed)
{
    if (!HasAuthority()) return;
    if (!Fighter && GetPawn()) EnsureFighterBound(GetPawn());
    if (!Fighter) return;
    ApplyLoadout(MainHandItemId, OffHandItemId, InfusionAppearance);
    Fighter->SetReplicatedLoadout(MainHandItemId, OffHandItemId, InfusionAppearance, bStowed);
}

void AVillagePlayerController::ApplyLoadout(FName MainHandItemId, FName OffHandItemId, FName InfusionAppearance)
{
    if (!Fighter || !Animation) return;
    if (!HasAuthority())
    {
        ServerSyncLoadout(MainHandItemId, OffHandItemId, InfusionAppearance, false);
        return;
    }
    const bool bChangeAppearance = !bLoadoutApplied || AppliedInfusionAppearance != InfusionAppearance
        || AppliedMainHand != MainHandItemId;
    if (bLoadoutApplied && AppliedMainHand == MainHandItemId && AppliedOffHand == OffHandItemId)
    {
        if (bChangeAppearance) SetInfusionAppearance(*Fighter->Blade, InfusionAppearance);
        AppliedInfusionAppearance = InfusionAppearance;
        Fighter->SetReplicatedLoadout(MainHandItemId, OffHandItemId, InfusionAppearance, false);
        return;
    }
    UWeaponAnimProfile* Next = nullptr;
    if (!MainHandItemId.IsNone())
    {
        auto& Profile = WeaponProfiles.FindOrAdd(MainHandItemId);
        if (!Profile) Profile = UWeaponAnimProfile::CreateNative(this, MainHandItemId);
        if (Profile && Profile->MatchesSkeleton(*Fighter->GetMesh()->GetSkeletalMeshAsset())) Next = Profile;
        else UE_LOG(LogTemp, Error, TEXT("M3 invalid weapon profile or animation skeleton: %s"), *MainHandItemId.ToString());
    }
    auto* Previous = Fighter->GetWeaponProfile();
    const bool bHadShield = Fighter->HasOffHand();
    const bool bHadMain = Fighter->HasMainHand();
    const bool bShowSwitch = bLoadoutApplied;
    ResetAttack();
    GuardTransition = nullptr;
    bGuardActive = bGuardHeld = bRiposteReady = false;
    Fighter->SetWeaponGuard(false);
    Animation->Montage_Stop(.1f);
    auto* ShieldOnly = WeaponProfiles.FindRef(TEXT("t1_iron_sword")).Get();
    if (!OffHandItemId.IsNone()) Fighter->MountShield(OffHandItemId);
    Fighter->MountWeapon(Next, !OffHandItemId.IsNone(), ShieldOnly);
    if (bChangeAppearance) SetInfusionAppearance(*Fighter->Blade, InfusionAppearance);
    if (bShowSwitch)
    {
        UAnimSequence* Switch = nullptr;
        UAnimSequence* OffhandSwitch = nullptr;
        if (Next && (Next != Previous || !bHadMain)) Switch = Next->Equip;
        else if (!Next && bHadMain && Previous) Switch = Previous->Unequip;
        else if (bHadShield != Fighter->HasOffHand() && ShieldOnly)
            Switch = Fighter->HasOffHand() ? ShieldOnly->ShieldEquip.Get() : ShieldOnly->ShieldUnequip.Get();
        if (Next && Switch == Next->Equip && Fighter->HasOffHand() && !bHadShield) OffhandSwitch = Next->ShieldEquip;
        GuardTransition = Fighter->PlayWeaponAction(Switch, 1.f, .16f, .20f, OffhandSwitch);
    }
    AppliedMainHand = MainHandItemId;
    AppliedOffHand = OffHandItemId;
    AppliedInfusionAppearance = InfusionAppearance;
    bLoadoutApplied = true;
    Fighter->SetReplicatedLoadout(MainHandItemId, OffHandItemId, InfusionAppearance, false);
}

const FWeaponAttack* AVillagePlayerController::GetAttack() const
{
    const auto* Profile = Fighter->GetWeaponProfile();
    if (!Profile) return nullptr;
    if (bCounter) return &Profile->GuardCounter;
    return Profile->Attacks.IsValidIndex(ComboStep - 1) ? &Profile->Attacks[ComboStep - 1] : nullptr;
}

void AVillagePlayerController::ResetAttack()
{
    Fighter->WeaponTrace->CloseSwing();
    Fighter->Combat->SetBusy(false);
    ActiveAction = nullptr;
    PendingSkill = NAME_None;
    Strike = NAME_None;
    ComboStep = 0;
    bQueuedSwing = bCounter = bImpactPending = false;
}

void AVillagePlayerController::PlayCounter()
{
    const auto* Profile = Fighter->GetWeaponProfile();
    if (!Profile || !Fighter->HasMainHand()) return;
    if (auto* Action = Fighter->StartWeaponSwing(Profile->GuardCounter, 1.f,
        Fighter->Combat->GetEquipment().CounterDamageMultiplier, true))
    {
        ActiveAction = Action;
        Strike = TEXT("GuardCounter");
        ComboStep = 0;
        bCounter = true;
        bRiposteReady = bGuardActive = false;
        GuardTransition = nullptr;
        if (HasAuthority())
            Fighter->MulticastPlaySwing(NextActionSeq(), Profile->ItemId, 0, true, 1.f);
        UE_LOG(LogTemp, Display, TEXT("M3 guard counter started with %s"), *Profile->ItemId.ToString());
    }
}

void AVillagePlayerController::ReceiveCombatEvent(EWeaponCombatEvent Event)
{
    if (Event == EWeaponCombatEvent::Block) bRiposteReady = true;
    if (Event == EWeaponCombatEvent::GuardBroken || Event == EWeaponCombatEvent::Deflected
        || Event == EWeaponCombatEvent::Staggered || Event == EWeaponCombatEvent::Death)
    {
        bGuardActive = bGuardHeld = bRiposteReady = false;
        GuardTransition = nullptr;
        ResetAttack();
    }
}

void AVillagePlayerController::UpdateWeaponGuard()
{
    if (!HasAuthority())
    {
        bGuardActive = Fighter->Combat->IsGuarding();
        return;
    }
    const auto* Profile = Fighter->GetWeaponProfile();
    if (GuardTransition && !Animation->Montage_IsActive(GuardTransition)) GuardTransition = nullptr;
    const bool bCanGuard = Profile && Fighter->HasOffHand() && Fighter->Combat->CanBlock()
        && Fighter->Combat->CanAct() && !ActiveAction && !Fighter->GetCharacterMovement()->IsFalling();
    if (bGuardActive && (!bGuardHeld || !bCanGuard))
    {
        bGuardActive = false;
        Fighter->SetWeaponGuard(false);
        if (bCanGuard)
        {
            GuardTransition = Fighter->PlayWeaponAction(Profile->GuardEnd, 1.f, .16f, .20f,
                Fighter->HasOffHand() ? Profile->ShieldGuardEnd.Get() : nullptr);
            Fighter->MulticastPlayGuardTransition(false);
        }
    }
    else if (!bGuardActive && bGuardHeld && bCanGuard && !GuardTransition)
    {
        GuardTransition = Fighter->PlayWeaponAction(Profile->GuardStart, 1.f, .16f, .20f,
            Fighter->HasOffHand() ? Profile->ShieldGuardStart.Get() : nullptr);
        bGuardActive = true;
        Fighter->SetWeaponGuard(true);
        Fighter->MulticastPlayGuardTransition(true);
    }
    if (bRiposteReady && Fighter->Combat->GetEvent() != EWeaponCombatEvent::Block) bRiposteReady = false;
    Fighter->Combat->SetBusy(ActiveAction != nullptr || GuardTransition != nullptr);
}
