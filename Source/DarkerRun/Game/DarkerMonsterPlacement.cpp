#include "Game/DarkerGameMode.h"
#include "CombatAttributeComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Engine/PointLight.h"
#include "Extraction/LootContainerActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Monsters/MonsterCharacter.h"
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
    }
    else if (Instance->GetCurrentMap() == EDarkerMap::ChurchVillage)
    {
        Spawn(TEXT("village_raider_road"), TEXT("village_raider"), {Forward * 440., Forward * 410. + Right * 220., Forward * 360.});
        Spawn(TEXT("village_raider_square"), TEXT("village_raider"), {Forward * 1120. + Right * 380., Forward * 870. - Right * 390., Forward * 880.});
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
