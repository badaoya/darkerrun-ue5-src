#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DungeonDuel.generated.h"

class ADarkSwordCharacter;
class UAnimSequence;
class UAnimMontage;
class USwordAnimation;
class USoundBase;

enum class EDuelPhase : uint8 { Waiting, Chasing, Windup, Recovering, Won, Lost };
enum class EDuelEvent : uint8 { None, PlayerHit, EnemyHit, Blocked, Miss };

UCLASS()
class ADungeonDuel : public AActor
{
    GENERATED_BODY()

public:
    ADungeonDuel();
    void Initialize(ADarkSwordCharacter* InPlayer);
    void PlayerStrike();
    void SetGuard(bool bRaised);
    ADarkSwordCharacter* GetEnemy() const { return Enemy.Get(); }
    int32 PlayerHP = 100;
    int32 EnemyHP = 100;
    bool bGuarding = false;
    EDuelPhase Phase = EDuelPhase::Waiting;
    EDuelEvent LastEvent = EDuelEvent::None;
    float EventTimeRemaining = 0.f;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY() TObjectPtr<ADarkSwordCharacter> Player;
    UPROPERTY() TObjectPtr<ADarkSwordCharacter> Enemy;
    UPROPERTY() TObjectPtr<USwordAnimation> EnemyAnim;
    UPROPERTY() TObjectPtr<UAnimSequence> Idle;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY() TObjectPtr<UAnimSequence> ArmedMove;
    UPROPERTY() TObjectPtr<UAnimSequence> Attack;
    UPROPERTY() TObjectPtr<UAnimSequence> ShieldBlock;
    UPROPERTY() TObjectPtr<UAnimSequence> SwordDeflected;
    TWeakObjectPtr<UAnimMontage> PlayerBlockMontage;
    TWeakObjectPtr<UAnimMontage> LastSwing;
    UPROPERTY() TObjectPtr<USoundBase> BlockSound;
    UPROPERTY() TObjectPtr<USoundBase> GuardHitSound;
    float PhaseTime = 0.f;
    float StrikeCooldown = 0.f;
    bool InReach(const ADarkSwordCharacter* From, const ADarkSwordCharacter* To, float Range) const;
    void ResolveEnemySwing();
    void PlayBlockReactions();
    void ShowEvent(EDuelEvent Event);
    void SetEnemyStride(bool bWalking);
};
