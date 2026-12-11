#pragma once

#include "GameFramework/Actor.h"
#include "Items/DarkerInventoryContainer.h"
#include "LootContainerActor.generated.h"

class APlayerController;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class DARKERRUN_API ALootContainerActor : public AActor
{
    GENERATED_BODY()
public:
    static constexpr float InteractionDistance = 240.f;
    static constexpr float AutoReleaseDistance = 285.f;

    ALootContainerActor();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;

    bool CanInteract(const APawn& Pawn) const;
    void SetOpened();
    bool IsOpened() const { return bOpened; }
    void SetCorpseId(FName Id) { CorpseId = Id; }
    FName GetCorpseId() const { return CorpseId; }
    void SetContainerId(FName Id) { ContainerId = Id; }
    FName GetContainerId() const { return ContainerId; }

    void InitializeServerContents(const FDarkerInventoryContainer& InitialContents);
    void SeedDefaultServerContents();
    bool TryServerBeginLoot(APlayerController* Requester, FString& OutError);
    void ServerEndLoot(APlayerController* Requester);
    void ServerReleaseLockIfOwner(APlayerController* Requester);
    bool TryServerTakeItem(APlayerController* Requester, FGuid ItemId, FDarkerInventoryContainer& TargetBackpack,
        FDarkerGridEntry& OutTaken, FString& OutError);
    bool IsLockedByOther(const APlayerController* Requester) const;
    APlayerController* GetActiveLooter() const { return ActiveLooter.Get(); }
    const FDarkerInventoryContainer& GetServerContents() const { return ServerContents; }
    const TArray<FDarkerGridEntry>& GetReplicatedEntries() const { return ReplicatedEntries; }
    FString GetPromptText(const APlayerController* Viewer) const;

    const UStaticMeshComponent* GetChestMesh() const { return Chest; }
    const UStaticMeshComponent* GetLidMesh() const { return Lid; }

private:
    UFUNCTION() void OnRep_Opened();
    UFUNCTION() void OnRep_Entries();
    void ValidateAndExpireLock();
    void UpdateLidTransform();
    void SyncReplicatedEntries();

    UPROPERTY() TObjectPtr<UStaticMeshComponent> Chest;
    UPROPERTY() TObjectPtr<USceneComponent> LidPivot;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;

    UPROPERTY(Replicated) FName ContainerId = TEXT("dungeon_chest");
    UPROPERTY(Replicated) FName CorpseId;
    UPROPERTY(ReplicatedUsing=OnRep_Opened) bool bOpened = false;
    UPROPERTY(Replicated) TObjectPtr<APlayerController> ActiveLooter;
    UPROPERTY(ReplicatedUsing=OnRep_Entries) TArray<FDarkerGridEntry> ReplicatedEntries;

    FDarkerInventoryContainer ServerContents = FDarkerInventoryContainer(FIntPoint(6, 4));
    float LidOpenAlpha = 0.f;
};
