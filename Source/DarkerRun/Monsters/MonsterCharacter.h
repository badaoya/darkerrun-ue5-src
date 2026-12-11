#pragma once

#include "Monsters/MonsterDefinition.h"
#include "VillagePlayer.h"
#include "MonsterCharacter.generated.h"

UCLASS()
class AMonsterCharacter : public ADarkSwordCharacter
{
    GENERATED_BODY()
public:
    AMonsterCharacter();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void Initialize(UMonsterDefinition& Definition, FName SpawnId);
    void Tick(float Delta) override;
    UMonsterDefinition* GetDefinition() const { return Definition; }
    FVector GetPatrolOrigin() const { return PatrolOrigin; }
    FName GetSpawnId() const { return SpawnId; }
    void UpdateLocomotion(bool bGuarding);
    bool IsRegionalBoss() const { return Definition && Definition->Rank == EMonsterRank::Boss; }
    bool IsEngagedWith(const APawn& Player) const;
    void SetEngagedPlayer(APawn* Player);
    virtual bool IsPhaseTwo() const { return bRegionalPhaseTwo; }
    virtual FText CombatHint() const;
    void SetCombatHint(const FText& Hint) { TechniqueHint = Hint; }
    static constexpr float BossLeash = 2200.f;

protected:
    void BeginPlay() override;
    void SetMonsterIdentity(UMonsterDefinition& InDefinition, FName InSpawnId);
    bool BuildCorpseLoot(FDarkerCorpseLoot& Loot, FVector Ground) const;
    void EngageLocalPlayer();

private:
    UFUNCTION() void OnRep_ReplicatedMonsterId();
    void ApplyCryptGuardianVisuals();
    void OnMonsterCombatEvent(EWeaponCombatEvent Event);
    void PersistCorpse();
    void TickDeathCloud(float Delta);
    UPROPERTY() TObjectPtr<UMonsterDefinition> Definition;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY(ReplicatedUsing=OnRep_ReplicatedMonsterId) FName ReplicatedMonsterId;
    UPROPERTY(Replicated) FName SpawnId;
    FVector PatrolOrigin;
    float FallElapsed = 0.f;
    float CorpseRetry = 0.f;
    bool bFallen = false;
    bool bCorpseSaved = false;
    UPROPERTY(Replicated) bool bRegionalPhaseTwo = false;
    float DeathCloudClock = 0.f;
    float DeathCloudNextPulse = 0.f;
    TWeakObjectPtr<APawn> EngagedPlayer;
    FText TechniqueHint;
    TOptional<FDarkerCorpseLoot> RolledLoot;
};
