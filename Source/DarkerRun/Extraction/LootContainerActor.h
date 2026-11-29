#pragma once

#include "GameFramework/Actor.h"
#include "LootContainerActor.generated.h"

class UStaticMeshComponent;

UCLASS()
class ALootContainerActor : public AActor
{
    GENERATED_BODY()
public:
    ALootContainerActor();
    bool CanInteract(const APawn& Pawn) const;
    void SetOpened();
    void SetCorpseId(FName Id) { CorpseId = Id; }
    FName GetCorpseId() const { return CorpseId; }

private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Chest;
    FName CorpseId;
};
