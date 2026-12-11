#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HideoutFortificationSlot.generated.h"

class USceneComponent;
class UStaticMeshComponent;

UENUM()
enum class EHideoutFortificationKind : uint8
{
    Gate,
    Wall,
    Barricade
};

UCLASS()
class DARKERRUN_API AHideoutFortificationSlot : public AActor
{
    GENERATED_BODY()
public:
    static constexpr float InteractionDistance = 215.f;
    static constexpr int32 MaxTier = 3;

    AHideoutFortificationSlot();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void InitializeSlot(FName InSlotId, const FText& InDisplayName, EHideoutFortificationKind InKind);
    bool TryApplyUpgrade(int32 NewTier, float NewMaxIntegrity, FString& OutError);
    bool ApplyRaidDamage(float Damage, float& OutRemainingIntegrity);
    void RepairFull();

    bool CanInteract(const APawn& Pawn) const;
    FString GetPromptText() const;

    FName GetSlotId() const { return SlotId; }
    EHideoutFortificationKind GetKind() const { return Kind; }
    int32 GetTier() const { return Tier; }
    float GetIntegrity() const { return Integrity; }
    float GetMaxIntegrity() const { return MaxIntegrity; }
    bool IsBreached() const { return Tier > 0 && Integrity <= 0.f; }

private:
    UFUNCTION() void OnRep_FortificationState();
    void RefreshVisuals();

    UPROPERTY() TObjectPtr<USceneComponent> Root;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BaseAnchorMesh;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftPostMesh;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> RightPostMesh;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> StructureMesh;

    UPROPERTY(Replicated) FName SlotId = NAME_None;
    UPROPERTY(Replicated) FText DisplayName;
    UPROPERTY(ReplicatedUsing=OnRep_FortificationState) EHideoutFortificationKind Kind = EHideoutFortificationKind::Barricade;
    UPROPERTY(ReplicatedUsing=OnRep_FortificationState) int32 Tier = 0;
    UPROPERTY(ReplicatedUsing=OnRep_FortificationState) float Integrity = 0.f;
    UPROPERTY(ReplicatedUsing=OnRep_FortificationState) float MaxIntegrity = 0.f;
};
