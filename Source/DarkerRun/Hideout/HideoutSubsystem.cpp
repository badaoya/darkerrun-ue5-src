#include "Hideout/HideoutSubsystem.h"
#include "Core/DarkerGameInstance.h"
#include "Hideout/HideoutManagerActor.h"

void UHideoutSubsystem::RegisterRoom(AHideoutManagerActor& Room)
{
    RoomActor = &Room;
}

EHideoutStation UHideoutSubsystem::FindStation(const APawn* Pawn) const
{
    return Pawn && RoomActor.IsValid() ? RoomActor->FindStation(*Pawn) : EHideoutStation::None;
}

bool UHideoutSubsystem::PreviewTier(int32 Tier)
{
    auto* Instance = GetWorld()->GetGameInstance<UDarkerGameInstance>();
    if (!Instance || !RoomActor.IsValid() || Instance->GetCurrentMap() != EDarkerMap::Hideout)
        return false;
    Instance->SetPreviewTier(Tier);
    RefreshRoom();
    return true;
}

void UHideoutSubsystem::RefreshRoom()
{
    if (const auto* Instance = GetWorld()->GetGameInstance<UDarkerGameInstance>(); Instance && RoomActor.IsValid())
        RoomActor->ApplyHideoutTier(Instance->GetHideoutTier());
}
