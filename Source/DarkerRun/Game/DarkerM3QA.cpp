#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "CombatAttributeComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InputComponent.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/GameViewportClient.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/SpringArmComponent.h"
#include "Monsters/MonsterAIController.h"
#include "Monsters/MonsterCharacter.h"
#include "UI/DarkerInventoryScreenWidget.h"
#include "WeaponTraceComponent.h"

void ADarkerPlayerController::TickM3QA(float Delta)
{
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    auto* QAPlayer = Cast<ADarkSwordCharacter>(GetPawn());
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (!Instance || !QAPlayer || !Mode) return;
    ++M3Frame;
    QAElapsed += Delta;
    M3ActionTime += Delta;
    auto Key = [this](FKey K, bool bDown)
    {
        InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1. : 0., false));
    };
    auto Tap = [&Key](FKey K) { Key(K, true); Key(K, false); };
    auto Step = [this](int32 Next)
    {
        QAStep = Next;
        M3ActionTime = 0.f;
        UE_LOG(LogTemp, Display, TEXT("M3 QA %s step=%d"), *M3Phase, QAStep);
    };
    auto Stop = [this](const TCHAR* Reason, bool bPassed)
    {
        UE_LOG(LogTemp, Display, TEXT("M3 QA %s %s: %s"), *M3Phase, bPassed ? TEXT("PASS") : TEXT("FAIL"), Reason);
        ConsoleCommand(TEXT("quit"));
    };
    auto Capture = [this](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(M3Output / Name, true, false);
        UE_LOG(LogTemp, Display, TEXT("M3 QA capture %s"), Name);
    };
    auto PointAt = [this, QAPlayer](const AActor& Target)
    {
        const FVector Offset = Target.GetActorLocation() - QAPlayer->GetActorLocation();
        SetControlRotation(FRotator(0, Offset.Rotation().Yaw, 0));
    };
    auto FindItem = [Instance](EDarkerContainer Container, FName Id)
    {
        const auto* Entry = Instance->GetInventory().Get(Container).Entries.FindByPredicate([Id](const FDarkerGridEntry& Item)
        {
            return Item.Item.ItemId == Id;
        });
        return Entry ? Entry->Item.InstanceId : FGuid();
    };
    if (QAElapsed > 65.f)
    {
        UE_LOG(LogTemp, Display, TEXT("M3 QA timeout step=%d PlayerHP=%.1f guard=%.1f"), QAStep, QAPlayer->Combat->GetHP(), QAPlayer->Combat->GetGuardPoise());
        Stop(TEXT("scenario timed out"), false);
        return;
    }
    if (Instance->GetCurrentMap() == EDarkerMap::Hideout)
    {
        if (M3Phase == TEXT("resume")) return;
        if (Instance->GetProgress().LastReceipt.bPending)
        {
            Stop(TEXT("run returned before the M3 scenario finished"), false);
            return;
        }
        if (QAStep != 0 || QAElapsed < 1.f) return;
        FString Error;
        const EDarkerMap Next = M3Phase == TEXT("village") ? EDarkerMap::ChurchVillage : EDarkerMap::DepthsBelow;
        if (!Instance->QuickMove(EDarkerContainer::Stash, EDarkerContainer::Backpack,
            FindItem(EDarkerContainer::Stash, TEXT("t2_battle_axe")), Error) || !Instance->BeginRun(Next, Error))
        {
            Stop(*Error, false);
            return;
        }
        Step(1);
        Travel(Next);
        return;
    }
    if (M3Phase == TEXT("resume"))
    {
        const auto& Items = Instance->GetInventory();
        const auto* Saved = Items.Corpses.Find(TEXT("heavy_axeman"));
        if (!Saved || QAElapsed < 1.f) return;
        const bool bRecovered = Mode->HasCorpseBox(TEXT("heavy_axeman")) && !Mode->GetMonster(TEXT("heavy_axeman"))
            && Items.Backpack.Count(TEXT("reliquary_iron")) == 1
            && !Saved->Contents.Count(TEXT("reliquary_iron"));
        Stop(TEXT("two-slot reload retained the picked item and empty corpse slot without respawning the heavy"), bRecovered);
        return;
    }
    if (M3Phase == TEXT("village"))
    {
        auto* Raider = Mode->GetMonster(TEXT("village_raider_road"));
        if (!Raider || QAElapsed < .9f) return;
        PointAt(*Raider);
        if (QAStep == 0)
        {
            Step(1);
        }
        if (QAStep == 1 && !IsSwinging() && FVector::Dist2D(QAPlayer->GetActorLocation(), Raider->GetActorLocation()) < 165.)
            Tap(EKeys::LeftMouseButton);
        if (QAStep == 1 && QAElapsed > 3.4f && Raider->Combat->GetHP() < Raider->Combat->GetMaxHP())
        {
            Capture(TEXT("05_village_raider_combat.png"));
            Step(2);
        }
        if (QAStep == 2 && M3ActionTime > .3f)
        {
            Tap(EKeys::E);
            Step(3);
        }
        if (QAStep == 3 && M3ActionTime > .15f)
        {
            FString Error;
            const FGuid Bandage = FindItem(EDarkerContainer::Loot, TEXT("cons_bandage"));
            if (!Panel || !Bandage.IsValid() || !Instance->QuickMove(EDarkerContainer::Loot, EDarkerContainer::Backpack, Bandage, Error))
            {
                Stop(TEXT("village bandage could not be picked up from the field chest"), false);
                return;
            }
            ClosePanel();
            M3LastHP = QAPlayer->Combat->GetHP();
            Tap(EKeys::Four);
            Step(4);
        }
        if (QAStep == 4 && M3ActionTime > .15f)
        {
            const bool bHealed = QAPlayer->Combat->GetHP() > M3LastHP && !FindItem(EDarkerContainer::Backpack, TEXT("cons_bandage")).IsValid();
            UE_LOG(LogTemp, Display, TEXT("M3 QA village bandage HP %.1f -> %.1f"), M3LastHP, QAPlayer->Combat->GetHP());
            Stop(TEXT("village AI melee, live blade contact and direct bandage recovery"), bHealed);
        }
        return;
    }

    auto* ShieldGuard = Mode->GetMonster(TEXT("guard_shield"));
    auto* Heavy = Mode->GetMonster(TEXT("heavy_axeman"));
    if (!ShieldGuard || !Heavy || QAElapsed < .8f) return;
    if (((QAStep >= 1 && QAStep <= 7) || QAStep >= 11) && M3Frame % 3 == 0
        && !FParse::Param(FCommandLine::Get(), TEXT("M3NoVideo")))
        FScreenshotRequest::RequestScreenshot(M3Output / FString::Printf(TEXT("frames/frame_%05d.png"), M3VideoFrame++), true, false);

    switch (QAStep)
    {
    case 0:
        PointAt(*ShieldGuard);
        Key(EKeys::RightMouseButton, true);
        Step(1);
        break;
    case 1:
        PointAt(*ShieldGuard);
        if (QAPlayer->Combat->GetEvent() == EWeaponCombatEvent::Block
            && QAPlayer->Combat->GetGuardPoise() < QAPlayer->Combat->GetMaxGuardPoise()
            && QAPlayer->Combat->GetHP() < QAPlayer->Combat->GetMaxHP())
        {
            Capture(TEXT("02_sword_guard_deflect.png"));
            UE_LOG(LogTemp, Display, TEXT("M3 QA shield block HP=%.1f guard=%.1f attacker_event=%d"),
                QAPlayer->Combat->GetHP(), QAPlayer->Combat->GetGuardPoise(), static_cast<int32>(ShieldGuard->Combat->GetEvent()));
            Tap(EKeys::LeftMouseButton);
            Step(2);
        }
        break;
    case 2:
        if (M3ActionTime > .89f)
        {
            Key(EKeys::RightMouseButton, false);
            // Keep a fixed target for repeatable measurements of the blade and combo.
            ShieldGuard->GetController()->SetActorTickEnabled(false);
            ShieldGuard->SetActorEnableCollision(false);
            ShieldGuard->SetActorHiddenInGame(true);
            ShieldGuard->WeaponTrace->CloseSwing();
            Heavy->GetController()->SetActorTickEnabled(false);
            Heavy->GetCharacterMovement()->StopMovementImmediately();
            Heavy->WeaponTrace->CloseSwing();
            const FVector Arena = QAPlayer->GetActorLocation() + QAPlayer->GetActorForwardVector() * 105.;
            Heavy->SetActorLocationAndRotation(Arena, FRotator(0, QAPlayer->GetActorRotation().Yaw + 180., 0.), false, nullptr, ETeleportType::ResetPhysics);
            FString Error;
            if (!Instance->QuickMove(EDarkerContainer::Backpack, EDarkerContainer::Equipment,
                FindItem(EDarkerContainer::Backpack, TEXT("t2_battle_axe")), Error))
            {
                Stop(*Error, false);
                break;
            }
            // Hold the target in an action with slightly depleted poise. The M6 axe must still
            // break body poise on a nonlethal hit before this scenario checks death and loot.
            FCombatHitSpec Setup;
            Setup.PoiseDamage = 5.f;
            Heavy->Combat->ApplyCombatHit(Setup);
            Heavy->Combat->SetBusy(true);
            Tap(EKeys::V);
            QAPlayer->Boom->SocketOffset = FVector(0, 78, 12);
            SetControlRotation(FRotator(0, QAPlayer->GetActorRotation().Yaw + 180., 0));
            M3LastHP = Heavy->Combat->GetHP();
            Step(3);
        }
        break;
    case 3:
        if (M3ActionTime > 1.25f)
        {
            Tap(EKeys::C);
            Key(EKeys::W, true);
            Tap(EKeys::LeftMouseButton);
            Step(4);
        }
        break;
    case 4:
        if (M3ActionTime >= .32f && M3ActionTime - Delta < .32f)
        {
            Key(EKeys::W, false);
            Key(EKeys::S, true);
        }
        if (M3ActionTime >= .64f && M3ActionTime - Delta < .64f) Key(EKeys::S, false);
        if (M3ActionTime > 2.4f)
        {
            if (Heavy->Combat->GetHP() != M3LastHP) { Stop(TEXT("swing away from the target caused damage"), false); break; }
            UE_LOG(LogTemp, Display, TEXT("M3 QA crouched whiff retained target HP %.1f"), M3LastHP);
            Tap(EKeys::C);
            PointAt(*Heavy);
            Step(5);
        }
        break;
    case 5:
        PointAt(*Heavy);
        if (M3ActionTime > .3f)
        {
            Tap(EKeys::LeftMouseButton);
            Step(6);
        }
        break;
    case 6:
        PointAt(*Heavy);
        if (Heavy->Combat->GetHP() < M3LastHP)
        {
            M3LastHP = Heavy->Combat->GetHP();
            if (!bM3CapturedHit && M3LastHP > 0.f)
            {
                Capture(TEXT("03_axe_hit.png"));
                bM3CapturedHit = true;
            }
        }
        if (!bM3SawBreak && Heavy->Combat->GetEvent() == EWeaponCombatEvent::GuardBroken)
        {
            Capture(TEXT("03_axe_hit_and_guardbreak.png"));
            bM3SawBreak = true;
        }
        if (Heavy->Combat->GetHP() <= 0.f) { Step(7); break; }
        if (M3Frame % 21 == 0) Tap(EKeys::LeftMouseButton);
        break;
    case 7:
        if (const auto* Corpse = Instance->GetInventory().Corpses.Find(TEXT("heavy_axeman")); Corpse && M3ActionTime > .7f)
        {
            if (!bM3SawBreak || !Corpse->Contents.Count(TEXT("reliquary_iron")))
            {
                Stop(TEXT("missing guard break or guaranteed heavy axe drop"), false);
                break;
            }
            PointAt(*Heavy);
            Tap(EKeys::E);
            Step(8);
        }
        break;
    case 8:
        if (M3ActionTime > .3f)
        {
            if (!Panel || !Panel->IsA<UDarkerInventoryScreenWidget>() || Instance->GetInventory().SelectedCorpse != TEXT("heavy_axeman"))
            {
                Stop(TEXT("E did not open the corpse inventory"), false);
                break;
            }
            Capture(TEXT("04_corpse_loot_container.png"));
            Step(9);
        }
        break;
    case 9:
        if (M3ActionTime > .3f)
        {
            M3Picked = FindItem(EDarkerContainer::Loot, TEXT("reliquary_iron"));
            FString Error;
            if (!Instance->QuickMove(EDarkerContainer::Loot, EDarkerContainer::Backpack, M3Picked, Error)) { Stop(*Error, false); break; }
            ClosePanel();
            Tap(EKeys::E);
            Step(10);
        }
        break;
    case 10:
        if (M3ActionTime > .3f)
        {
            const auto& Items = Instance->GetInventory();
            const bool bLootRetained = Panel && Items.SelectedCorpse == TEXT("heavy_axeman")
                && Items.Backpack.Find(M3Picked) && !Items.Get(EDarkerContainer::Loot).Find(M3Picked);
            if (!bLootRetained) { Stop(TEXT("corpse content changed after reopening"), false); break; }
            ClosePanel();
            const FVector Front = QAPlayer->GetActorForwardVector();
            const FVector Position = QAPlayer->GetActorLocation() - Front * 105.;
            ShieldGuard->SetActorLocationAndRotation(Position, Front.Rotation(), false, nullptr, ETeleportType::ResetPhysics);
            ShieldGuard->SetActorHiddenInGame(false);
            ShieldGuard->SetActorEnableCollision(true);
            // The preceding swings exercise the torso. Isolate the real shield collider for the guard-poise sample.
            for (auto* Target : TInlineComponentArray<UBoxComponent*>(ShieldGuard))
                if (Target->GetFName() == TEXT("CombatTorso"))
                    Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            ShieldGuard->SetWeaponGuard(true);
            ShieldGuard->UpdateLocomotion(true);
            PointAt(*ShieldGuard);
            M3LastHP = ShieldGuard->Combat->GetHP();
            Step(11);
        }
        break;
    case 11:
        PointAt(*ShieldGuard);
        for (const auto* Target : TInlineComponentArray<UBoxComponent*>(ShieldGuard))
        {
            if (Target->GetFName() != TEXT("CombatGuard")) continue;
            const FVector Offset = Target->GetComponentLocation() - QAPlayer->GetActorLocation();
            const FVector Front = (ShieldGuard->GetActorLocation() - QAPlayer->GetActorLocation()).GetSafeNormal2D();
            const FVector Across = FVector::CrossProduct(FVector::UpVector, Front);
            const FVector TowardShield = Front * 100. + Across * FVector::DotProduct(Offset, Across) * .75;
            SetControlRotation(FRotator(0, TowardShield.Rotation().Yaw, 0));
            if (M3Frame % 30 == 0)
                UE_LOG(LogTemp, Display, TEXT("M3 QA raised shield offset %s, guard %.1f, poise %.1f"),
                    *Offset.ToCompactString(), ShieldGuard->Combat->GetGuardPoise(), ShieldGuard->Combat->GetPoise());
        }
        if (ShieldGuard->Combat->GetEvent() == EWeaponCombatEvent::GuardBroken && ShieldGuard->Combat->GetHP() < M3LastHP
            && ShieldGuard->Combat->GetGuardPoise() == 0.f && !ShieldGuard->Combat->IsGuarding())
        {
            Capture(TEXT("03b_axe_breaks_raised_shield.png"));
            Step(12);
            break;
        }
        if (M3ActionTime > 13.f || ShieldGuard->Combat->GetEvent() == EWeaponCombatEvent::ReceivedHit
            || ShieldGuard->Combat->GetHP() <= 0.f)
        {
            Stop(TEXT("raised shield did not break from a frontal prop contact"), false);
            break;
        }
        if (M3ActionTime >= .35f && M3Frame % 21 == 0) Tap(EKeys::LeftMouseButton);
        break;
    case 12:
        if (M3ActionTime > .25f)
            Stop(TEXT("live defense and riposte, axe whiff and hit, poise break and raised-shield break, idempotent corpse pickup"), true);
        break;
    default: break;
    }
}
#endif
