#include "Core/DarkerSaveGame.h"

FIntPoint UDarkerSaveGame::GetSafePouchDimensions() const
{
    return GetSafePouchDimensions(HideoutTier);
}

FIntPoint UDarkerSaveGame::GetSafePouchDimensions(int32 Tier)
{
    switch (FMath::Clamp(Tier, 1, 3))
    {
    case 1: return FIntPoint(2, 2);
    case 2: return FIntPoint(2, 3);
    default: return FIntPoint(3, 3);
    }
}
