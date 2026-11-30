#include "VillagePlayer.h"
#include "Animation/AnimSequence.h"
#include "CombatAttributeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SwordViewPose.h"
#include "WeaponTraceComponent.h"

void AVillagePlayerController::ApplyLoadout(FName MainHandItemId, FName OffHandItemId)
{
    if (!Fighter || !Animation || (bLoadoutApplied && AppliedMainHand == MainHandItemId && AppliedOffHand == OffHandItemId))
        return;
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
    bLoadoutApplied = true;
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
    const auto* Profile = Fighter->GetWeaponProfile();
    if (GuardTransition && !Animation->Montage_IsActive(GuardTransition)) GuardTransition = nullptr;
    const bool bCanGuard = Profile && Fighter->HasOffHand() && Fighter->Combat->CanBlock()
        && Fighter->Combat->CanAct() && !ActiveAction && !Fighter->GetCharacterMovement()->IsFalling();
    if (bGuardActive && (!bGuardHeld || !bCanGuard))
    {
        bGuardActive = false;
        Fighter->SetWeaponGuard(false);
        if (bCanGuard)
            GuardTransition = Fighter->PlayWeaponAction(Profile->GuardEnd, 1.f, .16f, .20f,
                Fighter->HasOffHand() ? Profile->ShieldGuardEnd.Get() : nullptr);
    }
    else if (!bGuardActive && bGuardHeld && bCanGuard && !GuardTransition)
    {
        GuardTransition = Fighter->PlayWeaponAction(Profile->GuardStart, 1.f, .16f, .20f,
            Fighter->HasOffHand() ? Profile->ShieldGuardStart.Get() : nullptr);
        bGuardActive = true;
        Fighter->SetWeaponGuard(true);
    }
    if (bRiposteReady && Fighter->Combat->GetEvent() != EWeaponCombatEvent::Block) bRiposteReady = false;
    Fighter->Combat->SetBusy(ActiveAction != nullptr || GuardTransition != nullptr);
}
