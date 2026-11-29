#include "Extraction/ExtractionZoneActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/ConstructorHelpers.h"

AExtractionZoneActor::AExtractionZoneActor()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
    Ring = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BrassInlay"));
    Ring->SetupAttachment(RootComponent);
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ring->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded())
        Ring->SetStaticMesh(Cube.Object);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> RingMaterial(
        TEXT("/Game/Extraction/FX/M_ExtractionRing.M_ExtractionRing"));
    if (RingMaterial.Succeeded())
        Ring->SetMaterial(0, RingMaterial.Object);

    auto* Brazier = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Brazier"));
    Brazier->SetupAttachment(RootComponent);
    Brazier->SetRelativeLocation(FVector(0, -135, 0));
    constexpr float BrazierScale = .58f;
    Brazier->SetRelativeScale3D(FVector(BrazierScale));
    Brazier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(
        TEXT("/Game/Medieval/Meshes/Props/Fire/SM_Prop_FootedMetal_Fire1.SM_Prop_FootedMetal_Fire1"));
    if (Mesh.Succeeded())
        Brazier->SetStaticMesh(Mesh.Object);
    const float Rim = Mesh.Succeeded() ? Mesh.Object->GetBoundingBox().Max.Z : 120.f;
    const float FlameZ = Rim * BrazierScale + 3.f;

    auto* Fire = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("WarmSignal"));
    Fire->SetupAttachment(RootComponent);
    Fire->SetRelativeLocation(FVector(0,-135,FlameZ));
    Fire->SetRelativeScale3D(FVector(.34f,.34f,.55f));
    static ConstructorHelpers::FObjectFinder<UParticleSystem> Flame(TEXT("/Game/DepthsBelow/Particles/Fire/P_Fire.P_Fire"));
    if (Flame.Succeeded())
        Fire->SetTemplate(Flame.Object);

    auto* Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GoldSignal"));
    Beacon->SetupAttachment(RootComponent);
    Beacon->SetRelativeLocation(FVector(0,-135,FlameZ + 64));
    Beacon->SetRelativeScale3D(FVector(.36,.36,1.28));
    Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Beacon->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BeaconMaterial(
        TEXT("/Game/Extraction/FX/M_ExtractionBeacon.M_ExtractionBeacon"));
    if (Cylinder.Succeeded() && BeaconMaterial.Succeeded())
    {
        Beacon->SetStaticMesh(Cylinder.Object);
        Beacon->SetMaterial(0, BeaconMaterial.Object);
    }

    auto* Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("AmberBeacon"));
    Light->SetupAttachment(RootComponent);
    Light->SetRelativeLocation(FVector(0,-135,FlameZ + 17));
    Light->SetLightColor(FLinearColor(1.f,.47f,.10f));
    Light->SetIntensity(640.f);
    Light->SetAttenuationRadius(440.f);
    Light->SetCastShadows(false);
}

void AExtractionZoneActor::BeginPlay()
{
    Super::BeginPlay();
    constexpr int32 Segments = 48;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerExtractionRing), false, this);
    for (int32 I = 0; I < Segments; ++I)
    {
        const float Angle = 360.f * I / Segments;
        const float Radians = FMath::DegreesToRadians(Angle);
        FVector Position(Radius * FMath::Cos(Radians), Radius * FMath::Sin(Radians), 3);
        const FVector WorldPosition = GetActorTransform().TransformPosition(Position);
        FHitResult Ground;
        if (GetWorld()->LineTraceSingleByChannel(Ground, WorldPosition + FVector(0,0,48),
            WorldPosition - FVector(0,0,50), ECC_Visibility, Query))
            Position.Z = Ground.ImpactPoint.Z - GetActorLocation().Z + 2.5;
        Ring->AddInstance(FTransform(FRotator(0, Angle + 90, 0), Position, FVector(.155,.047,.021)));
    }
}

bool AExtractionZoneActor::Contains(const APawn& Pawn) const
{
    const FVector Offset = Pawn.GetActorLocation() - GetActorLocation();
    return Offset.SizeSquared2D() <= FMath::Square(Radius) && Offset.Z >= 0 && Offset.Z <= 150;
}
