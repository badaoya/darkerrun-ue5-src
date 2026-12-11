#include "Extraction/DarkerDoorActor.h"
#include "CombatAttributeComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Game/DarkerAudio.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeaponTraceComponent.h"

namespace
{
constexpr float DoubleLeafOpenYaw = 84.f;
constexpr float DoorSwingSpeed = 2.6f;
constexpr float PortalHalfWidth = 190.f;
}

ADarkerDoorActor::ADarkerDoorActor()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(20.f);

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("DoorRoot"));
    SetRootComponent(Root);

    LeftHinge = CreateDefaultSubobject<USceneComponent>(TEXT("LeftHinge"));
    LeftHinge->SetupAttachment(Root);
    LeftHinge->SetRelativeLocation(FVector(-PortalHalfWidth, 0.f, 0.f));

    RightHinge = CreateDefaultSubobject<USceneComponent>(TEXT("RightHinge"));
    RightHinge->SetupAttachment(Root);
    RightHinge->SetRelativeLocation(FVector(PortalHalfWidth, 0.f, 0.f));

    LeftLeaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftLeaf"));
    LeftLeaf->SetupAttachment(LeftHinge);
    RightLeaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightLeaf"));
    RightLeaf->SetupAttachment(RightHinge);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> LeftMesh(
        TEXT("/Game/DepthsBelow/Geometry/Architecture/SM_PortalDoorA02.SM_PortalDoorA02"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> RightMesh(
        TEXT("/Game/DepthsBelow/Geometry/Architecture/SM_PortalDoorA01.SM_PortalDoorA01"));
    if (LeftMesh.Succeeded())
        LeftLeaf->SetStaticMesh(LeftMesh.Object);
    if (RightMesh.Succeeded())
        RightLeaf->SetStaticMesh(RightMesh.Object);

    for (auto* Leaf : {LeftLeaf.Get(), RightLeaf.Get()})
    {
        Leaf->SetMobility(EComponentMobility::Movable);
        Leaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Leaf->SetCollisionResponseToChannel(UWeaponTraceComponent::CombatChannel, ECR_Block);
    }

    ClosedBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("ClosedBlocker"));
    ClosedBlocker->SetupAttachment(Root);
    ClosedBlocker->SetRelativeLocation(FVector(0.f, 0.f, 220.f));
    ClosedBlocker->SetBoxExtent(FVector(200.f, 26.f, 220.f));
    ClosedBlocker->SetCollisionObjectType(ECC_WorldDynamic);
    ClosedBlocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    ClosedBlocker->SetCollisionResponseToAllChannels(ECR_Block);
    ClosedBlocker->SetCollisionResponseToChannel(UWeaponTraceComponent::CombatChannel, ECR_Block);
    ClosedBlocker->SetCanEverAffectNavigation(true);

    DisplayName = FText::FromString(TEXT("地牢石门"));
}

void ADarkerDoorActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADarkerDoorActor, DoorId);
    DOREPLIFETIME(ADarkerDoorActor, DisplayName);
    DOREPLIFETIME(ADarkerDoorActor, DoorState);
    DOREPLIFETIME(ADarkerDoorActor, bSuppressStaticPortal);
    DOREPLIFETIME(ADarkerDoorActor, StaticPortalCenter);
    DOREPLIFETIME(ADarkerDoorActor, StaticPortalRadius);
}

void ADarkerDoorActor::BeginPlay()
{
    Super::BeginPlay();
    OpenAlpha = IsOpen() ? 1.f : 0.f;
    ApplySuppressionLocally();
    UpdateDoorPoseAndCollision();
}

void ADarkerDoorActor::ConfigurePortalDoor(FName InDoorId, const FText& InDisplayName, FVector InStaticPortalCenter, float InStaticPortalRadius)
{
    if (!HasAuthority())
        return;
    DoorId = InDoorId;
    if (!InDisplayName.IsEmpty())
        DisplayName = InDisplayName;
    StaticPortalCenter = InStaticPortalCenter;
    StaticPortalRadius = InStaticPortalRadius;
    bSuppressStaticPortal = true;
    ApplySuppressionLocally();
}

void ADarkerDoorActor::OnRep_SuppressPortal()
{
    ApplySuppressionLocally();
}

void ADarkerDoorActor::ApplySuppressionLocally()
{
    if (!bSuppressStaticPortal || !GetWorld())
        return;
    int32 Matched = 0;
    const double RadiusSq = FMath::Square(double(StaticPortalRadius));
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        AStaticMeshActor* StaticActor = *It;
        if (!IsValid(StaticActor))
            continue;
        auto* MeshComp = StaticActor->GetStaticMeshComponent();
        if (!MeshComp || !MeshComp->GetStaticMesh())
            continue;
        const FName MeshName = MeshComp->GetStaticMesh()->GetFName();
        if (MeshName != TEXT("SM_PortalDoorA01") && MeshName != TEXT("SM_PortalDoorA02"))
            continue;
        if (FVector::DistSquared2D(StaticActor->GetActorLocation(), StaticPortalCenter) > RadiusSq)
            continue;
        StaticActor->SetActorHiddenInGame(true);
        StaticActor->SetActorEnableCollision(false);
        MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ++Matched;
        UE_LOG(LogTemp, Display, TEXT("Stage2 door %s suppressed static portal %s (%s) at %s"),
            *DoorId.ToString(), *StaticActor->GetName(), *MeshName.ToString(), *StaticActor->GetActorLocation().ToString());
    }
    SuppressedStaticDoorCount = Matched;
}

void ADarkerDoorActor::OnRep_DoorState()
{
    UpdateDoorPoseAndCollision();
}

void ADarkerDoorActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float TargetAlpha = IsOpen() ? 1.f : 0.f;
    if (!FMath::IsNearlyEqual(OpenAlpha, TargetAlpha, 0.001f))
    {
        OpenAlpha = FMath::FInterpConstantTo(OpenAlpha, TargetAlpha, DeltaSeconds, DoorSwingSpeed);
        UpdateDoorPoseAndCollision();
    }
}

void ADarkerDoorActor::UpdateDoorPoseAndCollision()
{
    const float Smooth = FMath::SmoothStep(0.f, 1.f, OpenAlpha);
    // Open into the crypt hall (-Y when yaw==0) so the player approaching from +Y sees both leaves swing inward cleanly.
    LeftHinge->SetRelativeRotation(FRotator(0.f, -DoubleLeafOpenYaw * Smooth, 0.f));
    RightHinge->SetRelativeRotation(FRotator(0.f, DoubleLeafOpenYaw * Smooth, 0.f));

    const bool bShouldBlock = !IsOpen() || OpenAlpha < 0.65f;
    ClosedBlocker->SetCollisionEnabled(bShouldBlock ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

bool ADarkerDoorActor::IsBlockingPassage() const
{
    return ClosedBlocker && ClosedBlocker->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
}

bool ADarkerDoorActor::IsDoorwayOccupied() const
{
    if (!GetWorld())
        return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerDoorwayOccupancy), false, this);
    TArray<FOverlapResult> Overlaps;
    const FVector Center = GetActorTransform().TransformPosition(FVector(0.f, 0.f, 105.f));
    GetWorld()->OverlapMultiByObjectType(Overlaps, Center, GetActorQuat(),
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(FVector(165.f, 52.f, 100.f)), Query);
    for (const auto& Hit : Overlaps)
    {
        const auto* Character = Cast<ACharacter>(Hit.GetActor());
        if (!Character) continue;
        const auto* Combat = Character->FindComponentByClass<UCombatAttributeComponent>();
        if (!Combat || Combat->GetHP() > 0.f)
            return true;
    }
    return false;
}

bool ADarkerDoorActor::CanInteract(const APawn& Pawn, FString* OutReason) const
{
    if (const auto* Combat = Pawn.FindComponentByClass<UCombatAttributeComponent>(); Combat && Combat->GetHP() <= 0.f)
    {
        if (OutReason) *OutReason = TEXT("已阵亡，无法操作石门。");
        return false;
    }
    const FVector HandlePoint = GetActorLocation() + FVector(0.f, 0.f, 110.f);
    const FVector Offset = HandlePoint - Pawn.GetActorLocation();
    if (Offset.Size2D() > InteractionDistance || FMath::Abs(Offset.Z) > 190.f)
    {
        if (OutReason) *OutReason = TEXT("距离石门过远。");
        return false;
    }
    if (GetWorld())
    {
        FVector Eye;
        FRotator Facing;
        Pawn.GetActorEyesViewPoint(Eye, Facing);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerDoorInteractLOS), false, &Pawn);
        Query.AddIgnoredActor(this);
        if (GetWorld()->LineTraceTestByChannel(Eye, HandlePoint, ECC_Visibility, Query))
        {
            if (OutReason) *OutReason = TEXT("视线被遮挡，无法操作石门。");
            return false;
        }
    }
    return true;
}

bool ADarkerDoorActor::TryServerToggle(APawn* Interactor, FString& OutReason)
{
    if (!HasAuthority())
    {
        OutReason = TEXT("仅服务器有权操作石门。");
        return false;
    }
    if (!Interactor)
    {
        OutReason = TEXT("无效的交互者。");
        return false;
    }
    if (!CanInteract(*Interactor, &OutReason))
        return false;
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
    if (Now - LastToggleServerTime < ToggleCooldownSeconds)
    {
        OutReason = TEXT("石门正在转动，请稍候。");
        return false;
    }
    if (IsOpen() && IsDoorwayOccupied())
    {
        OutReason = TEXT("门道内有人，无法关闭石门。");
        return false;
    }

    DoorState = IsOpen() ? EDarkerDoorState::Closed : EDarkerDoorState::Open;
    LastToggleServerTime = Now;
    UpdateDoorPoseAndCollision();
    ForceNetUpdate();
    DarkerAudio::PlayAt(this, TEXT("Camp_Upgrade"), GetActorLocation());
    UE_LOG(LogTemp, Display, TEXT("Stage2 door %s toggled to %s by %s"),
        *DoorId.ToString(), IsOpen() ? TEXT("OPEN") : TEXT("CLOSED"), *GetNameSafe(Interactor));
    return true;
}

FString ADarkerDoorActor::GetPromptText() const
{
    const FString Name = DisplayName.IsEmpty() ? TEXT("地牢石门") : DisplayName.ToString();
    return IsOpen() ? FString::Printf(TEXT("[E] 关闭%s"), *Name) : FString::Printf(TEXT("[E] 开启%s"), *Name);
}
