#include "VillagePlayer.h"
#include "DungeonDuel.h"
#include "SwordViewPose.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/Canvas.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
struct FChainWindow { float Transition, Close; };
// AM_ArmingSword_Stand_Attack_01 and _02, transition notify and end of the input window.
constexpr FChainWindow ChainWindows[]={{.8374711f,1.12995f},{.9333334f,1.25955f}};
}

void AVillagePlayerController::Swing()
{
    if (!Animation || !Fighter || !Fighter->HasMainHand() || bGuardHeld || bTravelRequested || Fighter->GetCharacterMovement()->IsFalling()) return;
    if (Duel && (Duel->GetPhase()==EDuelPhase::Lost || Duel->GetPhase()==EDuelPhase::Won)) return;
    if (!ActiveAction) { PlayStrike(1); return; }
    if (ComboStep>0 && ComboStep<3 && Animation->Montage_GetPosition(ActiveAction)<=ChainWindows[ComboStep-1].Close)
        bQueuedSwing=true;
}

void AVillagePlayerController::PlayStrike(int32 Step)
{
    const FName Next(*FString::Printf(TEXT("Attack_%02d"),Step));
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
    if (bGuardActive && GuardIdle) Animation->WeaponPose=GuardIdle;
    Animation->bIsMoving=Stride;
    Animation->bGroundLoops=JumpPhase!=EJumpPhase::Start && JumpPhase!=EJumpPhase::Land;
    Animation->bCrouching=Fighter->bIsCrouched;
    Animation->Pitch=FRotator::NormalizeAxis(GetControlRotation().Pitch);
    if (!ActiveAction) return;
    // Sample once inside each original Attack.Collision notify window.
    constexpr float ImpactTime[]={.49f,.465f,.64f};
    if (bImpactPending && ComboStep>=1 && ComboStep<=3 &&
        Animation->Montage_GetPosition(ActiveAction)>=ImpactTime[ComboStep-1])
    {
        bImpactPending=false;
        StrikeImpact();
    }
    if (!Animation->Montage_IsActive(ActiveAction))
    {
        ActiveAction=nullptr; Strike=NAME_None; ComboStep=0; bQueuedSwing=false;
    }
    else if (bQueuedSwing && ComboStep>0 && ComboStep<3 && Animation->Montage_GetPosition(ActiveAction)>=ChainWindows[ComboStep-1].Transition)
        PlayStrike(ComboStep+1);
}

