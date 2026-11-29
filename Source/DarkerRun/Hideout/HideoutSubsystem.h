#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HideoutSubsystem.generated.h"

class AHideoutManagerActor;
enum class EHideoutStation : uint8;

UCLASS()
class DARKERRUN_API UHideoutSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    void RegisterRoom(AHideoutManagerActor& Room);
    EHideoutStation FindStation(const APawn* Pawn) const;
    bool PreviewTier(int32 Tier);
    void RefreshRoom();

private:
    TWeakObjectPtr<AHideoutManagerActor> RoomActor;
};
