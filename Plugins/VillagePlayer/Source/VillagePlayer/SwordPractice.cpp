#include "VillagePlayer.h"
#include "DungeonDuel.h"
#include "CombatAttributeComponent.h"
#include "SwordViewPose.h"
#include "WeaponTraceComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/Canvas.h"
#include "GameFramework/CharacterMovementComponent.h"

void AVillagePlayerController::Swing()
{
    if (!CanStartCombatInput() || !Animation || !Fighter || !Fighter->HasMainHand()
        || bTravelRequested || Fighter->GetCharacterMovement()->IsFalling()) return;
    if (UsesModernCombat())
    {
        if (!Fighter->Combat->CanAct()) return;
        if (bRiposteReady && !ActiveAction) { PlayCounter(); return; }
    }
    if (bGuardHeld) return;
    if (Duel && (Duel->GetPhase()==EDuelPhase::Lost || Duel->GetPhase()==EDuelPhase::Won)) return;
    if (!ActiveAction) { PlayStrike(1); return; }
    if (const auto* Attack = GetAttack(); Attack && Attack->ChainClose > 0.f && Animation->Montage_GetPosition(ActiveAction) <= Attack->ChainClose)
        bQueuedSwing=true;
}

void AVillagePlayerController::PlayStrike(int32 Step)
{
    const FName Next(*FString::Printf(TEXT("Attack_%02d"),Step));
    const auto* Profile = Fighter->GetWeaponProfile();
    if (!Profile || !Profile->Attacks.IsValidIndex(Step - 1)) return;
    if (UsesModernCombat())
    {
        if (auto* Action = Fighter->StartWeaponSwing(Profile->Attacks[Step - 1]))
        {
            GuardTransition = nullptr;
            ActiveAction = Action;
            ComboStep = Step;
            Strike = Next;
            bQueuedSwing = bCounter = false;
        }
        return;
    }
    FAlphaBlendArgs In,Out;
    In.BlendTime=Step==1 ? .20f : .25f;
    In.BlendOption=EAlphaBlendOption::Linear;
    Out.BlendTime=.30f;
    Out.BlendOption=EAlphaBlendOption::Cubic;
    if (UAnimMontage* Montage=Animation->PlaySlotAnimationAsDynamicMontage_WithBlendArgs(Clips.FindChecked(Next),TEXT("DefaultSlot"),In,Out))
    {
        bImpactPending=true;
        ComboStep=Step;
        ActiveAction=Montage;
        Strike=Next;
        bQueuedSwing=false;
    }
}

FName AVillagePlayerController::GroundClip(FName& Next,float& Fraction) const
{
    const bool Low=Fighter->bIsCrouched;
    const FVector V=Fighter->GetActorTransform().InverseTransformVectorNoScale(Fighter->GetVelocity());
    if (V.SizeSquared2D()<16.f) return Low ? TEXT("CrouchIdle") : TEXT("Idle");
    const TCHAR* Walk[]={TEXT("F"),TEXT("R"),TEXT("B"),TEXT("L")};
    const TCHAR* Crouch[]={TEXT("F"),TEXT("FR"),TEXT("R"),TEXT("BR"),TEXT("B"),TEXT("BL"),TEXT("L"),TEXT("FL")};
    const int32 N=Low ? 8 : 4;
    const TCHAR** Suffix=Low ? Crouch : Walk;
    const FString Prefix=Low ? TEXT("Crouch_") : TEXT("Walk_");
    // Original one-dimensional direction spaces key forward at 0, right at 90, back at +/-180.
    const float Angle=FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(V.Y,V.X)));
    const float Sample=Angle*(N/360.f);
    const int32 Sector=FMath::FloorToInt(Sample);
    Fraction=Sample-Sector;
    Next=FName(*(Prefix+Suffix[(Sector+1)%N]));
    return FName(*(Prefix+Suffix[Sector%N]));
}

void AVillagePlayerController::UpdateMotion(float Delta)
{
    const bool Falling=Fighter->GetCharacterMovement()->IsFalling();
    PhaseTime+=Delta;
    if (Falling && (JumpPhase==EJumpPhase::Ground || JumpPhase==EJumpPhase::Land))
    {
        JumpPhase=Fighter->GetVelocity().Z>0.f ? EJumpPhase::Start : EJumpPhase::Air;
        PhaseTime=0.f;
    }
    else if (!Falling && (JumpPhase==EJumpPhase::Air || JumpPhase==EJumpPhase::Start))
    {
        JumpPhase=EJumpPhase::Land;
        PhaseTime=0.f;
    }
    else if (JumpPhase==EJumpPhase::Start && PhaseTime>=Clips.FindChecked(TEXT("JumpStart"))->GetPlayLength())
        JumpPhase=EJumpPhase::Air;
    else if (JumpPhase==EJumpPhase::Land && PhaseTime>=Clips.FindChecked(TEXT("JumpLand"))->GetPlayLength())
        JumpPhase=EJumpPhase::Ground;

    FName Ground,Adjacent;
    float Fraction=0.f;
    switch (JumpPhase)
    {
        case EJumpPhase::Start: Ground=TEXT("JumpStart");break;
        case EJumpPhase::Air: Ground=TEXT("JumpLoop");break;
        case EJumpPhase::Land: Ground=TEXT("JumpLand");break;
        default: Ground=GroundClip(Adjacent,Fraction);break;
    }
    ActiveGround=Ground;
    const FString Label=Ground.ToString();
    const bool Stride=Label.StartsWith(TEXT("Walk_")) || Label.StartsWith(TEXT("Crouch_"));
    Animation->Ground=Clips.FindChecked(Ground);
    Animation->Adjacent=Clips.FindRef(Adjacent);
    Animation->DirectionWeight=Fraction;
    Animation->WeaponPose=Stride ? Clips.FindChecked(Fighter->bIsCrouched ? TEXT("CrouchIdle") : TEXT("ArmedMove")) : Animation->Ground.Get();
    if (UsesModernCombat())
    {
        if (const auto* Profile = Fighter->GetWeaponProfile(); Profile && JumpPhase == EJumpPhase::Ground)
        {
            if (!Stride) Animation->Ground = Fighter->bIsCrouched ? Profile->CrouchIdle : Profile->Idle;
            Animation->WeaponPose = bGuardActive ? Profile->GuardIdle
                : (Stride && !Fighter->bIsCrouched ? Profile->ArmedMove : (Fighter->bIsCrouched ? Profile->CrouchIdle : Profile->Idle));
        }
    }
    else if (bGuardActive && GuardIdle) Animation->WeaponPose=GuardIdle;
    Animation->bIsMoving=Stride;
    Animation->bGroundLoops=JumpPhase!=EJumpPhase::Start && JumpPhase!=EJumpPhase::Land;
    Animation->bCrouching=Fighter->bIsCrouched;
    Animation->Pitch=FRotator::NormalizeAxis(GetControlRotation().Pitch);
    if (!ActiveAction) return;
    const auto* Attack = GetAttack();
    const float Position = Animation->Montage_GetPosition(ActiveAction);
    // The compatibility duel still consumes one legacy strike inside the source window.
    if (!UsesModernCombat() && bImpactPending && Attack && Position >= (Attack->ContactStart + Attack->ContactEnd) * .5f)
    {
        bImpactPending=false;
        StrikeImpact();
    }
    if (!Animation->Montage_IsActive(ActiveAction))
    {
        ResetAttack();
    }
    else if (bQueuedSwing && Attack && Attack->ChainTransition > 0.f && Position >= Attack->ChainTransition)
        PlayStrike(ComboStep+1);
}

