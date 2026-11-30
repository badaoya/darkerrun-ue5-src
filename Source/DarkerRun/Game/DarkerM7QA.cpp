#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "Algo/Find.h"
#include "AssetCompilingManager.h"
#include "CombatAttributeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/SpringArmComponent.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Monsters/MonsterCharacter.h"
#include "UnrealClient.h"

namespace
{
struct FM7Capture
{
    const TCHAR* Scenario;
    EDarkerMap Map;
    const TCHAR* Spawn;
    const TCHAR* Id;
    const TCHAR* Screenshot;
};
const FM7Capture M7Captures[] =
{
    {TEXT("depths"), EDarkerMap::DepthsBelow, TEXT("depths_walden"), TEXT("b_tomb_knight"), TEXT("01_depths_spectral_knight_boss.png")},
    {TEXT("village"), EDarkerMap::ChurchVillage, TEXT("village_mordred"), TEXT("b_blood_prelate"), TEXT("02_village_blood_prelate_boss.png")},
    {TEXT("multistory"), EDarkerMap::Multistory, TEXT("vault_artos"), TEXT("b_ghost_king"), TEXT("03_multistory_ghost_king_boss.png")},
    {TEXT("prison"), EDarkerMap::Prison, TEXT("cave_troll_boss"), TEXT("b_cave_troll"), TEXT("04_prison_cave_troll_and_cyclops.png")},
    {TEXT("weapon"), EDarkerMap::Hideout, nullptr, nullptr, TEXT("05_infusion_weapon_showcase.png")},
};

bool HasTexturedSurface(const AMonsterCharacter& Mob)
{
    const auto* Mesh = Mob.GetMesh();
    if (!Mesh || !Mesh->GetSkeletalMeshAsset() || !Mesh->GetNumMaterials()) return false;
    for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
        if (!Mesh->GetMaterial(Index) || Mesh->GetMaterial(Index) == UMaterial::GetDefaultMaterial(MD_Surface)) return false;
    return Mesh->GetSingleNodeInstance() || Mesh->GetAnimInstance();
}
}

void ADarkerPlayerController::TickM7QA(float Delta)
{
    auto* QAPawn = Cast<ADarkSwordCharacter>(GetPawn());
    auto* Game = GetGameInstance<UDarkerGameInstance>();
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (!QAPawn || !Game || !Mode) return;
    ++M7Frame;
    QAElapsed += Delta;

    const auto Stop = [this](bool bPassed, const FString& Reason)
    {
        UE_LOG(LogTemp, Display, TEXT("M7 QA %s %s: %s"), *M7Scenario, bPassed ? TEXT("PASS") : TEXT("FAIL"), *Reason);
        M7Output.Reset();
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    };
    const auto Tap = [this](const FKey& Key)
    {
        InputKey(FInputKeyParams(Key, IE_Pressed, 1., false));
        InputKey(FInputKeyParams(Key, IE_Released, 0., false));
    };

    const auto* Capture = Algo::FindByPredicate(M7Captures,
        [this](const FM7Capture& Entry) { return M7Scenario == Entry.Scenario; });
    if (!Capture || QAElapsed > 105.f)
    {
        Stop(false, FString::Printf(TEXT("timeout or invalid scenario; step=%d outgoing=%d incoming=%d phaseTell=%d location=%s"),
            QAStep, bM7PlayerHit, bM7BossHit, bM7PhaseTell, *QAPawn->GetActorLocation().ToString()));
        return;
    }

    if (Game->GetCurrentMap() == EDarkerMap::Hideout)
    {
        if (Capture->Map != EDarkerMap::Hideout)
        {
            if (!bM7Resume && !Game->GetProgress().ActiveRun.IsActive() && !bChangingMap)
            {
                FString Error;
                if (!Game->BeginRun(Capture->Map, Error)) Stop(false, Error);
                else Travel(Capture->Map);
            }
            return;
        }
        if (QAStep == 0)
        {
            FString Error;
            if (!Game->SeedM7QA(Error)) { Stop(false, Error); return; }
            // Start in the clear part of the room so the shoulder camera can extend.
            QAPawn->SetActorLocation(QAPawn->GetActorLocation() + FVector(175., 0., 0.), true);
            QAStep = 1;
            M7Warmup = FPlatformTime::Seconds();
            return;
        }
        if (FPlatformTime::Seconds() - M7Warmup < 3.) return;
        const UStaticMesh* Weapon = QAPawn->Blade->GetStaticMesh();
        const auto* Overlay = QAPawn->Blade->GetOverlayMaterial();
        FLinearColor SteelTint = FLinearColor::Black;
        const auto* Steel = QAPawn->Blade->GetMaterial(0);
        if (!Weapon || Weapon->GetFName() != TEXT("SM_M7_BloodCurved")
            || !Overlay || Overlay->GetFName() != TEXT("MI_M7Infusion_Frost")
            || !Steel || !Steel->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("InfusionEmission")), SteelTint)
            || SteelTint.B < .40f || SteelTint.B <= SteelTint.G)
        {
            Stop(false, FString::Printf(TEXT("Curated blade Frost appearance is incomplete: material=%s emissive=%s"),
                *GetNameSafe(Steel), *SteelTint.ToString()));
            return;
        }
        const FString Screenshot = M7Output / Capture->Screenshot;
        const FString FirstPerson = M7Output / TEXT("05_infusion_weapon_first_person.png");
        if (QAStep == 1)
        {
            SetControlRotation(FRotator(-10., 12., 0.));
            Tap(EKeys::LeftMouseButton);
            QAStep = 2;
            M7PhaseTellTime = QAElapsed;
            return;
        }
        if (QAStep == 2 && QAElapsed - M7PhaseTellTime >= .22f)
        {
            FScreenshotRequest::RequestScreenshot(FirstPerson, true, false);
            QAStep = 3;
            return;
        }
        if (QAStep == 3 && FPaths::FileExists(FirstPerson))
        {
            if (auto* Arm = QAPawn->FindComponentByClass<USpringArmComponent>()) Arm->TargetArmLength = 205.f;
            Tap(EKeys::V);
            SetControlRotation(FRotator(-13., 18., 0.));
            QAStep = 4;
            M7PhaseTellTime = QAElapsed;
            return;
        }
        if (QAStep == 4 && QAElapsed - M7PhaseTellTime > 1.4f)
        {
            FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
            QAStep = 6;
        }
        if (QAStep == 6 && FPaths::FileExists(Screenshot))
            Stop(true, TEXT("Live equipped Frost infusion overlay in both perspectives"));
        return;
    }
    if (!Game->IsExpedition() || Game->GetCurrentMap() != Capture->Map) return;

    if (bM7Resume)
    {
        if (!Mode->HasCorpseBox(Capture->Spawn)) return;
        const auto* Saved = Game->GetInventory().Corpses.Find(Capture->Spawn);
        FString Checkpoint;
        TArray<FString> Lines;
        if (!FFileHelper::LoadFileToString(Checkpoint, *(M7Output / TEXT("checkpoint.txt"))))
        { Stop(false, TEXT("Missing first-process checkpoint")); return; }
        Checkpoint.ParseIntoArrayLines(Lines);
        FGuid Run, Taken, Remaining;
        if (Lines.Num() != 3 || !FGuid::Parse(Lines[0], Run) || !FGuid::Parse(Lines[1], Taken) || !FGuid::Parse(Lines[2], Remaining))
        { Stop(false, TEXT("Invalid checkpoint GUIDs")); return; }
        const bool bExact = Saved && Game->GetProgress().ActiveRun.RunId == Run
            && Mode->GetMonster(Capture->Spawn) == nullptr && Saved->Contents.Find(Remaining)
            && !Saved->Contents.Find(Taken) && Game->GetInventory().Backpack.Find(Taken);
        Stop(bExact, TEXT("Process restart restored the same partially looted corpse and kept the Boss dead"));
        return;
    }

    auto* Boss = Mode->GetMonster(Capture->Spawn);
    if (!Boss) return;
    if (QAStep == 0)
    {
        int32 Counts[3] = {};
        for (TActorIterator<AMonsterCharacter> It(GetWorld()); It; ++It)
        {
            const auto* Def = It->GetDefinition();
            if (!Def || Def->MapId != Capture->Map || !HasTexturedSurface(**It))
            { Stop(false, TEXT("Invalid map definition, skeletal material slot, or animation instance")); return; }
            ++Counts[static_cast<int32>(Def->Rank)];
        }
        if (Counts[0] != 3 || Counts[1] != 1 || Counts[2] != 1) return;
#if WITH_EDITOR
        FAssetCompilingManager::Get().FinishAllCompilation();
#endif
        M7Warmup = FPlatformTime::Seconds();
        QAStep = 1;
        UE_LOG(LogTemp, Display, TEXT("M7 QA %s confirmed 3 mobs, 1 elite, 1 boss with loaded materials and animation"),
            *M7Scenario);
    }

    const FVector Offset = Boss->GetActorLocation() - QAPawn->GetActorLocation();
    const auto FaceBoss = [&]() { SetControlRotation((Offset + FVector(0,0,25.)).Rotation()); };
    const FString Screenshot = M7Output / Capture->Screenshot;
    if (QAStep == 1)
    {
        FaceBoss();
        if (Offset.Size2D() > 450.) QAPawn->AddMovementInput(Offset.GetSafeNormal2D(), 1.f);
        if (GetPlayerHealth() > 0) QAPawn->Combat->RestoreLivingHealth(QAPawn->Combat->GetMaxHP());
        if (FPlatformTime::Seconds() - M7Warmup < 2. || Offset.Size2D() > 670. || !Mode->FindEngagedBoss(*QAPawn))
            return;
        // Record the requested encounter in a readable composition after confirming all five spawns.
        for (TActorIterator<AMonsterCharacter> It(GetWorld()); It; ++It)
        {
            if (*It == Boss || (Capture->Map == EDarkerMap::Prison && It->GetSpawnId() == TEXT("prison_cyclops"))) continue;
            if (auto* AI = It->GetController()) AI->SetActorTickEnabled(false);
            It->GetCharacterMovement()->StopMovementImmediately();
            It->SetActorEnableCollision(false);
            It->SetActorTickEnabled(false);
            It->SetActorHiddenInGame(true);
        }
        if (Capture->Map == EDarkerMap::Prison)
        {
            const auto* Elite = Mode->GetMonster(TEXT("prison_cyclops"));
            if (!Elite) return;
            const FVector Mid = (Boss->GetActorLocation() + Elite->GetActorLocation()) * .5;
            SetControlRotation((Mid - QAPawn->GetActorLocation() + FVector(0,0,25.)).Rotation());
        }
        FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
        QAStep = 2;
        return;
    }
    if (QAStep == 2)
    {
        if (!FPaths::FileExists(Screenshot)) return;
        // Isolate the Boss after recording the live encounter. Ordinary encounter AI remains enabled in play.
        for (TActorIterator<AMonsterCharacter> It(GetWorld()); It; ++It)
        {
            if (*It == Boss) continue;
            if (auto* AI = It->GetController()) AI->SetActorTickEnabled(false);
            It->SetActorEnableCollision(false);
            It->SetActorTickEnabled(false);
            It->SetActorHiddenInGame(true);
        }
        QAStep = 3;
    }

    if (Boss->Combat->GetHP() > 0.f)
    {
        FaceBoss();
        const float PlayerHP = QAPawn->Combat->GetHP();
        if (PlayerHP <= 0.f) { Stop(false, TEXT("Player died before Boss combat validation")); return; }
        if (PlayerHP < QAPawn->Combat->GetMaxHP() - .2f) bM7BossHit = true;
        QAPawn->Combat->RestoreLivingHealth(QAPawn->Combat->GetMaxHP());
        const float BossMaxHP = Boss->Combat->GetMaxHP();
        const float PlayerDamage = FMath::Max(1.f, QAPawn->Combat->GetEquipment().Damage);
        if (Boss->Combat->GetHP() < BossMaxHP - .2f && !bM7PlayerHit)
        {
            bM7PlayerHit = true;
            QAPawn->Combat->BeginDamageBuff(.24f * BossMaxHP / PlayerDamage, 100.f);
            UE_LOG(LogTemp, Display, TEXT("M7 QA %s live sword contact verified; enabling QA damage multiplier"), *M7Scenario);
        }
        if (Boss->IsPhaseTwo() && !Boss->CombatHint().IsEmpty() && !bM7PhaseTell)
        {
            bM7PhaseTell = true;
            M7PhaseTellTime = QAElapsed;
            FScreenshotRequest::RequestScreenshot(M7Output / TEXT("phase_two.png"), true, false);
        }
        else if (M7Frame % 10 == 0 && M7VideoFrame < 200)
            FScreenshotRequest::RequestScreenshot(M7Output / FString::Printf(TEXT("frames/frame_%05d.png"), M7VideoFrame++), false, false);
        const bool bTroll = Capture->Map == EDarkerMap::Prison;
        if (Offset.Size2D() > (bTroll ? 138. : 104.))
            QAPawn->AddMovementInput(Offset.GetSafeNormal2D(), 1.f);
        else if (bM7BossHit && (!Boss->IsPhaseTwo() || (bM7PhaseTell && QAElapsed - M7PhaseTellTime > 3.4f))
            && !IsSwinging() && M7Frame % 9 == 0)
        {
            if (Boss->IsPhaseTwo()) QAPawn->Combat->BeginDamageBuff(.78f * BossMaxHP / PlayerDamage, 8.f);
            Tap(EKeys::LeftMouseButton);
        }
        return;
    }

    const auto* Loot = Game->GetInventory().Corpses.Find(Capture->Spawn);
    if (!Loot || !Mode->HasCorpseBox(Capture->Spawn)) return;
    const auto& Drops = Boss->GetDefinition()->GuaranteedDrops;
    const auto* Remembrance = Loot->Contents.Entries.FindByPredicate(
        [&](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId == Drops[0].Item; });
    const auto* Whetblade = Loot->Contents.Entries.FindByPredicate(
        [&](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId == Drops[1].Item; });
    if (!Remembrance || !Whetblade || !bM7PlayerHit || !bM7BossHit || !bM7PhaseTell)
    { Stop(false, TEXT("Missing core reward, real contact, or phase-two tell")); return; }
    const FGuid Taken = Remembrance->Item.InstanceId;
    const FGuid Remaining = Whetblade->Item.InstanceId;
    const FGuid Run = Game->GetProgress().ActiveRun.RunId;
    Game->SelectCorpse(Capture->Spawn);
    FString Error;
    if (!Game->QuickMove(EDarkerContainer::Loot, EDarkerContainer::Backpack, Taken, Error)
        || !FFileHelper::SaveStringToFile(Run.ToString() + TEXT("\n") + Taken.ToString() + TEXT("\n") + Remaining.ToString(),
            *(M7Output / TEXT("checkpoint.txt"))))
    { Stop(false, Error); return; }
    Stop(true, TEXT("Live two-way combat, phase two and partial loot saved for process restart"));
}
#endif
