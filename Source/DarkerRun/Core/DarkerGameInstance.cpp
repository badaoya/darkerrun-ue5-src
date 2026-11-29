#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"

namespace
{
constexpr TCHAR SaveSlot[] = TEXT("DarkerRunSlot0");
}

FName DarkerMaps::Package(EDarkerMap Map)
{
    switch (Map)
    {
    case EDarkerMap::Hideout: return TEXT("/Game/Hideout/Maps/Hideout");
    case EDarkerMap::DepthsBelow: return TEXT("/Game/DepthsBelow/Maps/Map_Main");
    case EDarkerMap::ChurchVillage: return TEXT("/Game/Medieval/Scene/FC_Map_Medieval");
    case EDarkerMap::Multistory: return TEXT("/Game/MultistoryDungeons/Scenes/First-Person_Demo_V2");
    case EDarkerMap::Prison: return TEXT("/Game/Prison/L_level/L_prison");
    default: return NAME_None;
    }
}

EDarkerMap DarkerMaps::Identify(const FString& PackageName)
{
    const FString Level = UWorld::RemovePIEPrefix(FPackageName::GetShortName(PackageName));
    for (const EDarkerMap Map : {EDarkerMap::Hideout, EDarkerMap::DepthsBelow, EDarkerMap::ChurchVillage,
        EDarkerMap::Multistory, EDarkerMap::Prison})
    {
        if (Level == FPackageName::GetShortName(Package(Map).ToString()))
            return Map;
    }
    return EDarkerMap::Unknown;
}

bool DarkerMaps::IsOpen(EDarkerMap Map)
{
    return Map == EDarkerMap::DepthsBelow || Map == EDarkerMap::ChurchVillage;
}

void UDarkerGameInstance::Init()
{
    Super::Init();
    // QA always starts with a fresh profile and never opens the player's save.
    const bool bQA = FParse::Param(FCommandLine::Get(), TEXT("DarkerM1QA"))
        || FParse::Param(FCommandLine::Get(), TEXT("DarkerTransientSave"));
    const bool bExists = !bQA && UGameplayStatics::DoesSaveGameExist(SaveSlot, 0);
    if (bExists)
        Progress = Cast<UDarkerSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));

    bCanWriteProgress = !bQA && (!bExists || (Progress && Progress->SaveVersion == 1));
    if (bExists && !bCanWriteProgress)
    {
        UE_LOG(LogTemp, Warning, TEXT("DarkerRun could not open a supported save; existing slot is preserved."));
        Progress = nullptr;
    }

    if (!Progress)
        Progress = NewObject<UDarkerSaveGame>(this);
    if (bCanWriteProgress)
        Progress->HideoutTier = FMath::Clamp(Progress->HideoutTier, 1, 3);
    if (!bExists && !bQA)
        SaveProgress();
    if (bCanWriteProgress)
        UE_LOG(LogTemp, Display, TEXT("DarkerRun save %s: version=%d tier=%d"), bExists ? TEXT("loaded") : TEXT("initialized"),
            Progress->SaveVersion, Progress->HideoutTier);
}

void UDarkerGameInstance::Shutdown()
{
    if (bCanWriteProgress)
        SaveProgress();
    Super::Shutdown();
}

bool UDarkerGameInstance::SaveProgress()
{
    if (!bCanWriteProgress || !Progress)
        return false;
    if (UGameplayStatics::SaveGameToSlot(Progress, SaveSlot, 0))
        return true;
    UE_LOG(LogTemp, Warning, TEXT("DarkerRun could not save slot %s."), SaveSlot);
    return false;
}

int32 UDarkerGameInstance::GetSavedHideoutTier() const
{
    return Progress ? FMath::Clamp(Progress->HideoutTier, 1, 3) : 1;
}

int32 UDarkerGameInstance::GetHideoutTier() const
{
    return PreviewTier ? PreviewTier : GetSavedHideoutTier();
}

FIntPoint UDarkerGameInstance::GetSafePouchDimensions() const
{
    return UDarkerSaveGame::GetSafePouchDimensions(GetHideoutTier());
}

void UDarkerGameInstance::SetPreviewTier(int32 Tier)
{
    if (CurrentMap == EDarkerMap::Hideout)
        PreviewTier = FMath::Clamp(Tier, 0, 3);
}

void UDarkerGameInstance::EnterMap(EDarkerMap Map)
{
    CurrentMap = Map;
    if (Map != EDarkerMap::Hideout)
    {
        PreviewTier = 0;
        ReturnResult = EDarkerReturn::None;
    }
}
