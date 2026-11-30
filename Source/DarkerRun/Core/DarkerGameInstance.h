#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Extraction/DarkerRunTypes.h"
#include "DarkerGameInstance.generated.h"

class UDarkerSaveGame;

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
    int32 GetHideoutTier() const;
    int32 GetSavedHideoutTier() const;
    FIntPoint GetSafePouchDimensions() const;
    void SetPreviewTier(int32 Tier);
    EDarkerMap GetCurrentMap() const { return CurrentMap; }
    EDarkerReturn GetReturnResult() const { return ReturnResult; }
    void EnterMap(EDarkerMap Map);
    void SetReturnResult(EDarkerReturn Result) { ReturnResult = LegacyReturnResult = Result; }
    const UDarkerSaveGame& GetProgress() const { return *Progress; }
    const FDarkerInventoryState& GetInventory() const;
    bool IsLegacyQA() const { return bLegacyQA; }
    bool IsExpedition() const;
    bool BeginRun(EDarkerMap Map, FString& Error);
    bool SettleRun(FGuid Id, EDarkerReturn Result, FString& Error);
    bool AcknowledgeReceipt(FString& Error);
    bool RecordHealth(int32 Health, FString& Error);
    void SelectCorpse(FName Id);
    bool RecordCorpse(FName Id, const FDarkerCorpseLoot& Loot, FString& Error);
    bool UseBandage(EDarkerContainer From, FGuid Id, int32 Health, FString& Error);
    bool ConsumeSupply(EDarkerContainer From, FGuid Id, int32 Health, FString& Error);
    bool MoveItem(EDarkerContainer From, EDarkerContainer To, FGuid Id, FIntPoint Cell, bool bRotated, FString& Error);
    bool QuickMove(EDarkerContainer From, EDarkerContainer To, FGuid Id, FString& Error);
    bool OpenReliquary(EDarkerContainer From, FGuid Id, FString& Error);
    bool ClaimStarter(FString& Error);
    bool UpgradeHideout(FString& Error);
    bool ForgeItem(FName Product, FString& Error);
    bool UpgradeItem(FGuid InstanceId, FString& OutError);
    bool InfuseItem(FGuid InstanceId, EDarkerInfusion NewInfusion, FString& OutError);
    bool SacrificeWhetblade(FGuid InstanceId, FString& OutError);
    bool SacrificeRemembrance(FGuid InstanceId, FString& OutError);
    bool RecastBossWeapon(FName WeaponId, FString& OutError);
#if !UE_BUILD_SHIPPING
    bool SeedM4QA(FString& Error);
    bool SeedM7QA(FString& Error);
    bool SeedM8QA(FString& Error);
#endif
#if WITH_DEV_AUTOMATION_TESTS
    void InitTransientForTest(UDarkerSaveGame* Loaded = nullptr);
    UDarkerSaveGame* GetMutableProgressForTest() { return Progress; }
#endif

private:
    UDarkerSaveGame* CopyProgress();
    bool Commit(UDarkerSaveGame* Candidate, FString& Error);
    bool CanAccess(EDarkerContainer Kind) const;
    UDarkerSaveGame* CopyForgeProgress(FString& Error);
    UPROPERTY() TObjectPtr<UDarkerSaveGame> Progress;
    FString SaveDirectory;
    EDarkerMap CurrentMap = EDarkerMap::Unknown;
    EDarkerReturn ReturnResult = EDarkerReturn::None;
    EDarkerReturn LegacyReturnResult = EDarkerReturn::None;
    int32 PreviewTier = 0;
    bool bCanWriteProgress = false;
    bool bTransient = false;
    bool bLegacyQA = false;
};
