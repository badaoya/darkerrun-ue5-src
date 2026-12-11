#pragma once

#include "CoreMinimal.h"
#include "CombatHit.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "VillagePlayer.generated.h"

class UAnimSequence;
class UAnimMontage;
class UCameraComponent;
class USpringArmComponent;
class USwordAnimation;
class UStaticMeshComponent;
class ADungeonDuel;
class APlayerStart;
class USoundBase;
class UBoxComponent;
class UCombatAttributeComponent;
class UWeaponTraceComponent;
class UWeaponAnimProfile;
struct FWeaponAttack;
enum class EWeaponCombatEvent : uint8;

UCLASS()
class VILLAGEPLAYER_API ADarkSwordCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ADarkSwordCharacter();
    static constexpr double SwordGripHeight=19.25; // Grip center above the source mesh pivot, in cm.
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void Tick(float DeltaSeconds) override;
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Blade;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCombatAttributeComponent> Combat;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UWeaponTraceComponent> WeaponTrace;
    void SetView(bool ThirdPerson);
    void UpdateGuardView(bool Guarding, float Pitch, float Delta, bool bAdjustCamera = true);
    void SetEquipmentStowed(bool bStowed);
    void SetEquippedHands(bool bMainHand, bool bOffHand);
    bool HasMainHand() const { return bHasMainHand; }
    bool HasOffHand() const { return bHasOffHand; }
    UWeaponAnimProfile* GetWeaponProfile() const { return WeaponProfile; }
    void MountWeapon(UWeaponAnimProfile* Profile, bool bOffHand, UWeaponAnimProfile* ShieldOnly = nullptr);
    void MountShield(FName ItemId);
    void SetBladeInfusionAppearance(FName Infusion);
    void SetReplicatedLoadout(FName MainHandItemId, FName OffHandItemId, FName InfusionAppearance, bool bStowed);
    const FDarkerReplicatedLoadout& GetReplicatedLoadout() const { return ReplicatedLoadout; }
    void SetPvPEnabled(bool bEnabled);
    bool IsPvPEnabled() const;
    void EnsureCharacterMotionReady();
    UAnimMontage* PlayWeaponAction(UAnimSequence* Clip, float Rate = 1.f, float BlendIn = .16f, float BlendOut = .20f,
        UAnimSequence* OffhandClip = nullptr);
    UAnimMontage* StartWeaponSwing(const FWeaponAttack& Attack, float SpeedScale = 1.f,
        float DamageScale = 1.f, bool bFinisher = false);
    void SetWeaponGuard(bool bActive);
    void EnableCombatTarget();
    void SetDeathPose();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlaySwing(uint16 ActionSeq, FName WeaponId, int32 Step, bool bCounter, float SpeedScale);

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlaySkill(uint16 ActionSeq, FName WeaponId, FName SkillId, int32 AttackIndex);

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayDodge(uint16 ActionSeq);

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayGuardTransition(bool bStart);

protected:
    void BeginPlay() override;
    void ConfigureCombatBody(FName Bone, FVector Extents, FVector Offset);
private:
    UFUNCTION() void OnRep_ReplicatedLoadout();
    UFUNCTION() void OnRep_ReplicatedGuarding();
    UFUNCTION() void OnRep_ReplicatedDead();
    void ApplyReplicatedLoadoutLocal();
    void UpdateRemoteLocomotion(float Delta);
    void ReactToCombat(EWeaponCombatEvent Event);
    void UpdatePlankShieldView(bool bFirstPerson);
    void UpdateRegularShieldView(bool bFirstPerson);
    UWeaponAnimProfile* GetOrCreateProfile(FName ItemId);

    UPROPERTY() TObjectPtr<UBoxComponent> TorsoTarget;
    UPROPERTY() TObjectPtr<UBoxComponent> GuardTarget;
    UPROPERTY() TObjectPtr<UWeaponAnimProfile> WeaponProfile;
    UPROPERTY() TMap<FName, TObjectPtr<UWeaponAnimProfile>> CachedProfiles;
    UPROPERTY() TObjectPtr<USceneComponent> ShieldGrip;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Shield;
    UPROPERTY() TObjectPtr<UAnimSequence> BaseIdleClip;
    UPROPERTY() TObjectPtr<UAnimSequence> BaseWalkClip;
    UPROPERTY() TObjectPtr<UAnimSequence> BaseArmedMoveClip;
    UPROPERTY() TObjectPtr<UAnimSequence> BaseCrouchIdleClip;
    UPROPERTY(ReplicatedUsing=OnRep_ReplicatedLoadout) FDarkerReplicatedLoadout ReplicatedLoadout;
    UPROPERTY(ReplicatedUsing=OnRep_ReplicatedGuarding) bool bReplicatedGuarding = false;
    UPROPERTY(ReplicatedUsing=OnRep_ReplicatedDead) bool bReplicatedDead = false;
    FTransform GripBlendStart=FTransform::Identity;
    FTransform AuthoredShieldTransform=FTransform::Identity;
    float GripBlend=1.f, GuardViewWeight=0.f;
    uint16 LastMulticastActionSeq = 0;
    bool bPalmMounted=false, bEquipmentStowed=false;
    bool bHasMainHand=true, bHasOffHand=true;
    bool bPlankShieldMounted=false;
    bool bMotionReady=false;
    bool bIsThirdPersonView=false;
};

UCLASS()
class VILLAGEPLAYER_API AVillagePlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void AcknowledgePossession(APawn* P) override;
    virtual void OnRep_Pawn() override;
    virtual void SetupInputComponent() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void PlayerTick(float DeltaSeconds) override;
    const ADungeonDuel* GetDuel() const;
    ADungeonDuel* GetDuel();
    bool IsGuarding() const { return bGuardActive; }
    bool IsSwinging() const { return bImpactPending || (ActiveAction && !Strike.IsNone()); }
    bool ShouldShowHints() const { return bHints; }
    bool IsThirdPersonView() const { return bThirdPerson; }
    void ApplyLoadout(FName MainHandItemId, FName OffHandItemId, FName InfusionAppearance = NAME_None);
    bool TryUseInnateSkill();
    bool TriggerDodge(FVector Direction = FVector::ZeroVector);
    double GetSkillCooldownRemaining(FName SkillId) const;

    UFUNCTION(Server, Reliable)
    void ServerRequestSwing(uint16 ClientSeq, bool bQueued);

    UFUNCTION(Server, Reliable)
    void ServerSetGuard(bool bHeld);

    UFUNCTION(Server, Reliable)
    void ServerRequestInnateSkill(uint16 ClientSeq);

    UFUNCTION(Server, Reliable)
    void ServerRequestDodge(uint16 ClientSeq, FVector_NetQuantizeNormal Direction);

    UFUNCTION(Server, Reliable)
    void ServerSyncLoadout(FName MainHandItemId, FName OffHandItemId, FName InfusionAppearance, bool bStowed);

protected:
    virtual void UseDeparture();
    virtual void QuitPractice();
    void LowerShield();
    void RaiseShield();
    void Swing();
    virtual bool UsesModernCombat() const { return false; }
    virtual bool CanStartCombatInput() const { return true; }
    void EnsureFighterBound(APawn* InPawn);
private:
    bool ExecuteAuthoritativeSwing(uint16 ActionSeq, bool bQueued);
    bool ExecuteAuthoritativeSkill(uint16 ActionSeq);
    bool ExecuteAuthoritativeDodge(uint16 ActionSeq, FVector Direction);
    uint16 NextActionSeq();
    void UpdateWeaponGuard();
    void ResetAttack();
    void PlayCounter();
    void ReceiveCombatEvent(EWeaponCombatEvent Event);
    void UseSkillKey();
    void DodgeKey();
    void UpdateSkillAndDodge(float Delta);
    void BeginDodgeMovement(FVector Direction, float Distance);
    void ResolveSkillStrike(FName SkillId);
    const FWeaponAttack* GetAttack() const;
    UPROPERTY() TObjectPtr<ADarkSwordCharacter> Fighter;
    UPROPERTY() TObjectPtr<USwordAnimation> Animation;
    UPROPERTY() TMap<FName,UAnimSequence*> Clips;
    UPROPERTY() TObjectPtr<UAnimMontage> ActiveAction;
    FName ActiveGround, Strike;
    int32 ComboStep=0;
    uint16 LocalActionSeq = 0;
    uint16 ServerActionSeq = 0;
    uint16 LastAcceptedSwingSeq = 0;
    uint16 LastAcceptedSkillSeq = 0;
    uint16 LastAcceptedDodgeSeq = 0;
    double LastServerSwingTime = -10.;
    bool bQueuedSwing=false, bThirdPerson=false, bHints=true;
    enum class EJumpPhase { Ground, Start, Air, Land };
    EJumpPhase JumpPhase=EJumpPhase::Ground;
    float PhaseTime=0.f;
    UPROPERTY() TObjectPtr<ADungeonDuel> Duel;
    UPROPERTY() TObjectPtr<UAnimSequence> GuardIdle;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> SwingSounds;
    UPROPERTY() TMap<FName, TObjectPtr<UWeaponAnimProfile>> WeaponProfiles;
    UPROPERTY() TObjectPtr<UAnimMontage> GuardTransition;
    FName AppliedMainHand = NAME_None, AppliedOffHand = NAME_None;
    FName AppliedInfusionAppearance = NAME_None;
    TMap<FName, double> SkillReadyAt;
    FName PendingSkill;
    int32 SkillStrikes = 0;
    float NextSkillHit = 0.f;
    FVector DodgeVelocity = FVector::ZeroVector;
    float DodgeRemaining = 0.f;
    bool bLoadoutApplied = false, bRiposteReady = false, bCounter = false;
    bool bGuardHeld=false, bGuardActive=false, bImpactPending=false, bTravelRequested=false;
    bool bClipsLoaded = false;
    void UpdateExpedition();
    void StrikeImpact();
    void UpdateMotion(float Delta);
    FName GroundClip(FName& Next,float& Fraction) const;
    void PlayStrike(int32 Step);
    void ToggleCrouch();
    void StartJump();
    void EndJump();
    void SwitchView();
    void LookHorizontal(float Axis);
    void LookVertical(float Axis);
    void ToggleHints();
    FString ReelDir, AuditMode;
    int32 ReelFrame=0;
#if !UE_BUILD_SHIPPING
    FTransform AxeAuditStart;
#endif
    void TickSwingAudit();
};

UCLASS()
class VILLAGEPLAYER_API AVillageGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AVillageGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual void StartPlay() override;
    bool bDungeon=false;
    FString ReturnResult;
protected:
    virtual bool UsesLegacyTavern() const { return true; }
private:
    UPROPERTY() TObjectPtr<APlayerStart> TavernStart;
};
