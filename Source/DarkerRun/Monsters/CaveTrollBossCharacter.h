#pragma once

#include "Monsters/MonsterCharacter.h"
#include "CaveTrollBossCharacter.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class ACaveTrollBossCharacter : public AMonsterCharacter
{
    GENERATED_BODY()

public:
    ACaveTrollBossCharacter();
    static const FName SpawnId;
    static constexpr float CapsuleRadius = 74.f;
    static constexpr float CapsuleHalfHeight = 135.f;
    bool InitializeBoss();
    void Tick(float Delta) override;
    FText CombatHint() const override;
    bool IsPhaseTwo() const override { return bPhaseTwo; }
    int32 GetEvadedSlams() const { return EvadedSlams; }
    int32 GetBlockedSlams() const { return BlockedSlams; }
    int32 GetLandedSlams() const { return LandedSlams; }
    FVector GetSlamPoint() const { return ImpactPoint; }

private:
    enum class EAction : uint8 { Pursuit, Slam, Swipe, Roar, Hit, Dead };
    void OnBossCombatEvent(EWeaponCombatEvent Event);
    void StartAction(EAction Next);
    void Play(UAnimSequence* Sequence, bool bLoop);
    void SetWarning(bool bShow);
    void Strike(ADarkSwordCharacter& Player);
    void SaveRewards(float Delta);

    UPROPERTY() TObjectPtr<UAnimSequence> Idle;
    UPROPERTY() TObjectPtr<UAnimSequence> WalkClip;
    UPROPERTY() TObjectPtr<UAnimSequence> Run;
    UPROPERTY() TObjectPtr<UAnimSequence> Slam;
    UPROPERTY() TObjectPtr<UAnimSequence> Swipe;
    UPROPERTY() TObjectPtr<UAnimSequence> Roar;
    UPROPERTY() TObjectPtr<UAnimSequence> Hit;
    UPROPERTY() TObjectPtr<UAnimSequence> Death;
    UPROPERTY() TObjectPtr<UAnimSequence> Playing;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> WarningRing;
    FVector Anchor;
    FVector ImpactPoint;
    FDarkerCorpseLoot Reward;
    EAction Action = EAction::Pursuit;
    float Elapsed = 0.f;
    float RewardRetry = 0.f;
    float NextAttack = 0.f;
    int32 AttackIndex = 0;
    int32 EvadedSlams = 0;
    int32 BlockedSlams = 0;
    int32 LandedSlams = 0;
    int32 RemainingSlams = 0;
    bool bPhaseTwo = false;
    bool bReturningHome = false;
    bool bImpact = false;
    bool bReady = false;
    bool bRewardRolled = false;
    bool bRewardSaved = false;
    bool bRewardPlaced = false;
};
