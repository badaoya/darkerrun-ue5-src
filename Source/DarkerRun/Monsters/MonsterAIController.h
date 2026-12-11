#pragma once

#include "AIController.h"
#include "CombatAttributeComponent.h"
#include "MonsterAIController.generated.h"

class AMonsterCharacter;
class ADarkSwordCharacter;
class UAnimMontage;
class AStaticMeshActor;
class UInstancedStaticMeshComponent;

enum class EMonsterState : uint8 { Idle, Patrol, Alert, Chase, Windup, Attack, Guard, Riposte, Deflected, GuardBroken, Technique, Return, Dead };

UCLASS()
class AMonsterAIController : public AAIController
{
    GENERATED_BODY()
public:
    AMonsterAIController();
    void Tick(float Delta) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void OnCombatEvent(EWeaponCombatEvent Event);
    EMonsterState GetState() const { return State; }
    ADarkSwordCharacter* SelectTargetPlayer(const AMonsterCharacter& Mob) const;
private:
    void Enter(EMonsterState Next, float Duration = 0.f);
    void Attack(AMonsterCharacter& Mob, bool bRiposte);
    bool StartTechnique(AMonsterCharacter& Mob, ADarkSwordCharacter& Target, double Range);
    void ResolveTechnique(AMonsterCharacter& Mob, ADarkSwordCharacter& Target);
    void ShowTechniqueRing(AMonsterCharacter& Mob, float Radius);
    void TickProjectile(AMonsterCharacter& Mob, ADarkSwordCharacter& Target, float Delta);
    void FinishTechnique(AMonsterCharacter& Mob);
    void Move(AMonsterCharacter& Mob, const FVector& Destination, float Speed, float Delta);
    bool CanSee(const AMonsterCharacter& Mob, const ADarkSwordCharacter& Target) const;
    UPROPERTY() TObjectPtr<UAnimMontage> StrikeMontage;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TechniqueRing;
    TWeakObjectPtr<AStaticMeshActor> Projectile;
    FVector ProjectileVelocity;
    FVector TechniquePoint;
    FCombatHitSpec ProjectileHit;
    float ProjectileLifetime = 0.f;
    float TechniqueRadius = 0.f;
    float TechniqueCooldown = 0.f;
    int32 TechniquePulses = 0;
    bool bOpenedPhaseTwo = false;
    EMonsterState State = EMonsterState::Idle;
    float StateTime = .65f;
    int32 PatrolIndex = 0, StrikeIndex = 0;
};
