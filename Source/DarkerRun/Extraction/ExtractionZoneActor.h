#pragma once

#include "GameFramework/Actor.h"
#include "ExtractionZoneActor.generated.h"

UCLASS()
class AExtractionZoneActor : public AActor
{
    GENERATED_BODY()
public:
    AExtractionZoneActor();
    bool Contains(const APawn& Pawn) const;
    static constexpr float HoldSeconds = 3.f;
    static constexpr float Radius = 112.f;

protected:
    void BeginPlay() override;

private:
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Ring;
};
