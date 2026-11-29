#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "DarkerGameInstance.generated.h"

class UDarkerSaveGame;

enum class EDarkerMap : uint8 { Hideout, DepthsBelow, ChurchVillage, Multistory, Prison, Unknown };
enum class EDarkerReturn : uint8 { None, Victory, Defeat };

namespace DarkerMaps
{
    FName Package(EDarkerMap Map);
    EDarkerMap Identify(const FString& PackageName);
    bool IsOpen(EDarkerMap Map);
}

UCLASS()
class DARKERRUN_API UDarkerGameInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    void Init() override;
    void Shutdown() override;
    bool SaveProgress();
    int32 GetHideoutTier() const;
    int32 GetSavedHideoutTier() const;
    FIntPoint GetSafePouchDimensions() const;
    void SetPreviewTier(int32 Tier);
    EDarkerMap GetCurrentMap() const { return CurrentMap; }
    EDarkerReturn GetReturnResult() const { return ReturnResult; }
    void EnterMap(EDarkerMap Map);
    void SetReturnResult(EDarkerReturn Result) { ReturnResult = Result; }

private:
    UPROPERTY() TObjectPtr<UDarkerSaveGame> Progress;
    EDarkerMap CurrentMap = EDarkerMap::Unknown;
    EDarkerReturn ReturnResult = EDarkerReturn::None;
    int32 PreviewTier = 0;
    bool bCanWriteProgress = false;
};
