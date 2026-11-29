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
    void Initialize(UMonsterDefinition& Definition, FName SpawnId);
    void Tick(float Delta) override;
    UMonsterDefinition* GetDefinition() const { return Definition; }
    FVector GetPatrolOrigin() const { return PatrolOrigin; }
    FName GetSpawnId() const { return SpawnId; }
    void UpdateLocomotion(bool bGuarding);

private:
    void OnMonsterCombatEvent(EWeaponCombatEvent Event);
    UPROPERTY() TObjectPtr<UMonsterDefinition> Definition;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    FVector PatrolOrigin;
    FName SpawnId;
    float FallElapsed = 0.f;
    float CorpseRetry = 0.f;
    bool bFallen = false;
    TOptional<FDarkerCorpseLoot> RolledLoot;
};
