#pragma once

#include "AIController.h"
#include "CombatAttributeComponent.h"
#include "MonsterAIController.generated.h"

class AMonsterCharacter;
class ADarkSwordCharacter;
class UAnimMontage;

enum class EMonsterState : uint8 { Idle, Patrol, Alert, Chase, Windup, Attack, Guard, Riposte, Deflected, GuardBroken, Dead };

UCLASS()
class AMonsterAIController : public AAIController
{
    GENERATED_BODY()
public:
    AMonsterAIController();
    void Tick(float Delta) override;
    void OnCombatEvent(EWeaponCombatEvent Event);
    EMonsterState GetState() const { return State; }
private:
    void Enter(EMonsterState Next, float Duration = 0.f);
    void Attack(AMonsterCharacter& Mob, bool bRiposte);
    void Move(AMonsterCharacter& Mob, const FVector& Destination, float Speed, float Delta);
    bool CanSee(const AMonsterCharacter& Mob, const ADarkSwordCharacter& Target) const;
    UPROPERTY() TObjectPtr<UAnimMontage> StrikeMontage;
    EMonsterState State = EMonsterState::Idle;
    float StateTime = .65f;
    int32 PatrolIndex = 0, StrikeIndex = 0;
};
