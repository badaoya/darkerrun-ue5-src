#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DarkerDoorActor.generated.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;

UENUM()
enum class EDarkerDoorState : uint8
{
    Closed,
    Open
};

UCLASS()
class DARKERRUN_API ADarkerDoorActor : public AActor
{
    GENERATED_BODY()
public:
    static constexpr float InteractionDistance = 260.f;
    static constexpr float ToggleCooldownSeconds = 0.55f;

    ADarkerDoorActor();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;

    void ConfigurePortalDoor(FName InDoorId, const FText& InDisplayName, FVector InStaticPortalCenter, float InStaticPortalRadius);
    bool CanInteract(const APawn& Pawn, FString* OutReason = nullptr) const;
    bool TryServerToggle(APawn* Interactor, FString& OutReason);
    FString GetPromptText() const;

    bool IsOpen() const { return DoorState == EDarkerDoorState::Open; }
    EDarkerDoorState GetDoorState() const { return DoorState; }
    FName GetDoorId() const { return DoorId; }
    float GetOpenAlpha() const { return OpenAlpha; }
    int32 GetSuppressedStaticDoorCount() const { return SuppressedStaticDoorCount; }
    bool IsBlockingPassage() const;

private:
    UFUNCTION() void OnRep_DoorState();
    UFUNCTION() void OnRep_SuppressPortal();
    void ApplySuppressionLocally();
    void UpdateDoorPoseAndCollision();
    bool IsDoorwayOccupied() const;

    UPROPERTY() TObjectPtr<USceneComponent> Root;
    UPROPERTY() TObjectPtr<USceneComponent> LeftHinge;
    UPROPERTY() TObjectPtr<USceneComponent> RightHinge;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftLeaf;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> RightLeaf;
    UPROPERTY() TObjectPtr<UBoxComponent> ClosedBlocker;

    UPROPERTY(Replicated) FName DoorId = TEXT("depths_portal_door");
    UPROPERTY(Replicated) FText DisplayName;
    UPROPERTY(ReplicatedUsing=OnRep_DoorState) EDarkerDoorState DoorState = EDarkerDoorState::Closed;
    UPROPERTY(ReplicatedUsing=OnRep_SuppressPortal) bool bSuppressStaticPortal = false;
    UPROPERTY(Replicated) FVector StaticPortalCenter = FVector::ZeroVector;
    UPROPERTY(Replicated) float StaticPortalRadius = 320.f;

    float OpenAlpha = 0.f;
    double LastToggleServerTime = -10.;
    int32 SuppressedStaticDoorCount = 0;
};
