#include "Game/DarkerGameMode.h"
#include "Core/DarkerGameInstance.h"
#include "Game/DarkerPlayerController.h"
#include "HAL/IConsoleManager.h"

ADarkerGameMode::ADarkerGameMode()
{
    PlayerControllerClass = ADarkerPlayerController::StaticClass();
}

void ADarkerGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    const EDarkerMap Map = DarkerMaps::Identify(GetWorld()->GetPackage()->GetName());
    bDungeon = Map == EDarkerMap::DepthsBelow;
    if (auto* Instance = GetGameInstance<UDarkerGameInstance>())
        Instance->EnterMap(Map);

    // VillagePlayer applies the renderer policy before actors are initialized.
    const auto& Console = IConsoleManager::Get();
    UE_LOG(LogTemp, Display, TEXT("M1 mode %s GI=%d Reflections=%d"), *GetWorld()->GetPackage()->GetName(),
        Console.FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"))->GetInt(),
        Console.FindConsoleVariable(TEXT("r.ReflectionMethod"))->GetInt());
}
