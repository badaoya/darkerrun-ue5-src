#include "Game/DarkerGameMode.h"
#include "CombatAttributeComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Engine/PointLight.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "Extraction/LootContainerActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Monsters/MonsterCharacter.h"
#include "Monsters/CaveTrollBossCharacter.h"
#include "WeaponAnimProfile.h"

void ADarkerGameMode::PrepareMonsters(const APawn& Pawn)
{
    const auto* Player = Cast<ADarkSwordCharacter>(&Pawn);
    const auto* Instance = GetGameInstance<UDarkerGameInstance>();
    const auto& Inventory = Instance->GetInventory();
    if (bPlacedMonsters)
    {
        if (GetWorld()->GetTimeSeconds() < NextCorpseRetry) return;
        NextCorpseRetry = GetWorld()->GetTimeSeconds() + .5f;
        for (const auto& Saved : Inventory.Corpses)
            if (!Monsters.Contains(Saved.Key) && !CorpseActors.Contains(Saved.Key)) PlaceCorpse(Saved.Key, Saved.Value);
        return;
    }
    if (!Player || !Player->GetCharacterMovement()->IsMovingOnGround()) return;
    bPlacedMonsters = true;
    const FVector Origin = Pawn.GetActorLocation();
    const FVector Forward = Pawn.GetActorForwardVector().GetSafeNormal2D();
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
    UWorld* World = GetWorld();
    auto AddPractical = [&](FVector At, float Intensity, float Radius, FLinearColor Color)
    {
        if (auto* Fixture = World->SpawnActor<APointLight>(At, FRotator::ZeroRotator))
        {
            auto* Light = Fixture->PointLightComponent.Get();
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            Light->SetIntensity(Intensity);
            Light->SetLightColor(Color);
            Light->SetAttenuationRadius(Radius);
            Light->SetSourceRadius(48.f);
            Light->SetVolumetricScatteringIntensity(.07f);
            Light->SetCastShadows(false);
        }
    };
    auto Spawn = [&](FName SpawnId, FName DefinitionId, const TArray<FVector>& CandidateOffsets)
    {
        if (const auto* Saved = Inventory.Corpses.Find(SpawnId))
        {
            const FDarkerCorpseLoot Copy = *Saved;
            PlaceCorpse(SpawnId, Copy);
            return;
        }
        auto* Def = UMonsterDefinition::CreateNative(this, DefinitionId);
        if (!Def || !Def->Weapon || !Def->Skin || !Def->Weapon->MatchesSkeleton(*Def->Skin))
        {
            UE_LOG(LogTemp, Error, TEXT("M3 invalid monster definition %s"), *DefinitionId.ToString());
            return;
        }
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterSpawnGround), false, &Pawn);
        for (const FVector& Offset : CandidateOffsets)
        {
            const FVector Probe = Origin + Offset;
            FHitResult Floor;
            if (!World->LineTraceSingleByChannel(Floor, Probe + FVector(0,0,175), Probe - FVector(0,0,320), ECC_Visibility, Query)
                || Floor.ImpactNormal.Z < .70) continue;
            const FVector Standing = Floor.ImpactPoint + FVector(0,0,95.);
            if (World->OverlapBlockingTestByChannel(Standing, FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeCapsule(40., 87.), Query)) continue;
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
            const FRotator Facing(0, (Origin - Standing).Rotation().Yaw, 0);
            if (auto* Mob = World->SpawnActor<AMonsterCharacter>(AMonsterCharacter::StaticClass(), Standing, Facing, Params))
            {
                Mob->Initialize(*Def, SpawnId);
                Monsters.Add(SpawnId, Mob);
                return;
            }
        }
        UE_LOG(LogTemp, Error, TEXT("M3 no walkable spawn found for %s"), *SpawnId.ToString());
    };

    if (Instance->GetCurrentMap() == EDarkerMap::DepthsBelow)
    {
        Spawn(TEXT("guard_shield"), TEXT("guard_shield"), {Forward * 330., Forward * 275.});
        Spawn(TEXT("heavy_axeman"), TEXT("heavy_axeman"), {Forward * 900., Forward * 775. + Right * 160.,
            Forward * 690. - Right * 135., Forward * 630., Forward * 520. + Right * 175.});
        Spawn(TEXT("dungeon_raider"), TEXT("village_raider"), {Forward * 1050. - Right * 120.,
            Forward * 865. + Right * 225., Forward * 790. - Right * 190., Forward * 715., Forward * 610. + Right * 110.});
    }
    else if (Instance->GetCurrentMap() == EDarkerMap::ChurchVillage)
    {
        Spawn(TEXT("village_raider_road"), TEXT("village_raider"), {Forward * 440., Forward * 410. + Right * 220., Forward * 360.});
        Spawn(TEXT("village_raider_square"), TEXT("guard_shield"), {Forward * 1120. + Right * 380., Forward * 870. - Right * 390., Forward * 880.});
        // The entrance brazier is emissive. Give the shaded road a practical light
        // so silhouettes remain readable when players fight with the sky behind them.
        const FVector Position = Origin + Forward * 75. + Right * 190. + FVector(0,0,120.);
        if (auto* Fixture = World->SpawnActor<APointLight>(APointLight::StaticClass(), Position, FRotator::ZeroRotator))
        {
            auto* BrazierLight = Fixture->PointLightComponent.Get();
            BrazierLight->SetMobility(EComponentMobility::Movable);
            BrazierLight->SetIntensityUnits(ELightUnits::Candelas);
            BrazierLight->SetIntensity(68.f);
            BrazierLight->SetLightColor(FLinearColor(1.f, .83f, .66f));
            BrazierLight->SetAttenuationRadius(650.f);
            BrazierLight->SetSourceRadius(45.f);
            BrazierLight->SetCastShadows(false);
        }
    }
    else if (Instance->GetCurrentMap() == EDarkerMap::Multistory)
    {
        AddPractical(Origin + Forward * 145. + Right * 205. + FVector(0, 0, 145), 130.f, 1250.f, FLinearColor(1.f,.73f,.45f));
        AddPractical(Origin + Forward * 650. - Right * 210. + FVector(0, 0, 165), 95.f, 1200.f, FLinearColor(.69f,.80f,1.f));
        Spawn(TEXT("guard_shield"), TEXT("guard_shield"), {Forward * 350., Forward * 270. + Right * 160.,
            Forward * 265., -Right * 310.});
        Spawn(TEXT("heavy_axeman"), TEXT("heavy_axeman"), {Forward * 650., Forward * 530. - Right * 135.,
            Forward * 470. + Right * 150., Forward * 432., Right * 340.});
    }
    else if (Instance->GetCurrentMap() == EDarkerMap::Prison)
    {
        for (TActorIterator<ADirectionalLight> It(World); It; ++It)
        {
            auto* Light = It->FindComponentByClass<UDirectionalLightComponent>();
            if (Light && Light->Mobility == EComponentMobility::Movable)
            {
                Light->SetIntensity(Light->Intensity * .40f);
                Light->SetLightColor(FLinearColor(.68f, .78f, 1.f));
            }
        }
        AddPractical(Origin + Forward * 400. + Right * 220. + FVector(0, 0, 240), 235.f, 1600.f, FLinearColor(1.f,.55f,.26f));
        Spawn(TEXT("heavy_axeman"), TEXT("heavy_axeman"), {-Forward * 150. - Right * 305., -Right * 360.,
            -Forward * 195. + Right * 370., Right * 390.});
        if (const auto* Saved = Inventory.Corpses.Find(ACaveTrollBossCharacter::SpawnId))
        {
            const FDarkerCorpseLoot Copy = *Saved;
            PlaceCorpse(ACaveTrollBossCharacter::SpawnId, Copy);
            return;
        }
        FCollisionQueryParams Query(SCENE_QUERY_STAT(TrollArena), false, &Pawn);
        for (const FVector& Offset : {Forward * 680., Forward * 820. + Right * 270., Forward * 580. - Right * 240.,
             Forward * 575. + Right * 245., Forward * 510., Right * 520., -Right * 525., -Forward * 580.,
             -Forward * 385. + Right * 435., Forward * 400. + Right * 290.})
        {
            const FVector Probe = Origin + Offset;
            FHitResult Floor;
            if (!World->LineTraceSingleByChannel(Floor, Probe + FVector(0,0,64), Probe - FVector(0,0,185), ECC_Visibility, Query)
                || Floor.ImpactNormal.Z < .8 || FMath::Abs(Floor.ImpactPoint.Z - (Origin.Z - 93)) > 100)
                continue;
            const FVector Standing = Floor.ImpactPoint + FVector(0, 0, ACaveTrollBossCharacter::CapsuleHalfHeight + 3);
            const bool bOverlap = World->OverlapBlockingTestByChannel(Standing, FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeCapsule(ACaveTrollBossCharacter::CapsuleRadius, ACaveTrollBossCharacter::CapsuleHalfHeight), Query);
            const bool bOccluded = World->LineTraceTestByChannel(Origin, Standing, ECC_Visibility, Query);
            UE_LOG(LogTemp, Display, TEXT("M4 Prison arena probe %s floor=%s overlap=%d occluded=%d"),
                *Standing.ToString(), *GetNameSafe(Floor.GetActor()), bOverlap, bOccluded);
            if (bOverlap || bOccluded)
                continue;
            auto* Boss = World->SpawnActor<ACaveTrollBossCharacter>(Standing, (Origin - Standing).GetSafeNormal2D().Rotation());
            if (Boss && Boss->InitializeBoss())
            {
                Monsters.Add(ACaveTrollBossCharacter::SpawnId, Boss);
                return;
            }
            if (Boss) Boss->Destroy();
        }
        UE_LOG(LogTemp, Error, TEXT("M4 failed to place Cave Troll on clear Prison ground"));
    }
}

bool ADarkerGameMode::PlaceCorpse(FName SpawnId, const FDarkerCorpseLoot& LootData)
{
    if (CorpseActors.Contains(SpawnId)) return true;
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    FString Error;
    if (!Instance->RecordCorpse(SpawnId, LootData, Error)) return false;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Box = GetWorld()->SpawnActor<ALootContainerActor>(ALootContainerActor::StaticClass(), LootData.Location, FRotator::ZeroRotator, Params);
    if (!Box) return false;
    Box->SetCorpseId(SpawnId);
    CorpseActors.Add(SpawnId, Box);
    UE_LOG(LogTemp, Display, TEXT("M3 corpse %s placed with %d stacks"), *SpawnId.ToString(), LootData.Contents.Entries.Num());
    return true;
}

ALootContainerActor* ADarkerGameMode::FindLoot(const APawn& Pawn) const
{
    ALootContainerActor* Best = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    auto Consider = [&](ALootContainerActor* Box)
    {
        if (!IsValid(Box) || !Box->CanInteract(Pawn)) return;
        const FVector Offset = Box->GetActorLocation() - Pawn.GetActorLocation();
        const double Score = Offset.SizeSquared2D() * (1.4 - .4 * FVector::DotProduct(Offset.GetSafeNormal2D(), Pawn.GetActorForwardVector()));
        if (Score < BestDistance) { Best = Box; BestDistance = Score; }
    };
    Consider(Loot);
    for (const auto& Entry : CorpseActors) Consider(Entry.Value);
    return Best;
}

AMonsterCharacter* ADarkerGameMode::FindEnemy(const APawn& Pawn) const
{
    AMonsterCharacter* Best = nullptr;
    double Closest = FMath::Square(650.);
    for (const auto& Entry : Monsters)
    {
        auto* Mob = Entry.Value.Get();
        if (!IsValid(Mob) || Mob->Combat->GetHP() <= 0.f) continue;
        const FVector Offset = Mob->GetActorLocation() - Pawn.GetActorLocation();
        if (FVector::DotProduct(Offset.GetSafeNormal2D(), Pawn.GetActorForwardVector()) < .28 || Offset.SizeSquared2D() >= Closest) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterHudVisibility), false, &Pawn);
        Query.AddIgnoredActor(Mob);
        if (GetWorld()->LineTraceTestByChannel(Pawn.GetActorLocation(), Mob->GetActorLocation(), ECC_Visibility, Query)) continue;
        Best = Mob;
        Closest = Offset.SizeSquared2D();
    }
    return Best;
}
