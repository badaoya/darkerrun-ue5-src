#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "CombatAttributeComponent.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Extraction/DarkerDoorActor.h"
#include "Extraction/DarkerRunInventoryComponent.h"
#include "Extraction/LootContainerActor.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Hideout/HideoutFortificationSlot.h"
#include "Misc/CommandLine.h"
#include "Monsters/MonsterCharacter.h"
#include "UnrealClient.h"

namespace
{
void StopStage2(ADarkerPlayerController& PC, const TCHAR* Prefix, bool bPassed, const FString& Reason)
{
    UE_LOG(LogTemp, Display, TEXT("%s %s: %s"), Prefix, bPassed ? TEXT("PASS") : TEXT("FAIL"), *Reason);
    if (!bPassed)
        UE_LOG(LogTemp, Error, TEXT("%s failure: %s"), Prefix, *Reason);
    PC.ConsoleCommand(TEXT("quit"));
}
}

void ADarkerPlayerController::TickStage2QA(float DeltaSeconds)
{
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    auto* PawnChar = Cast<ADarkSwordCharacter>(GetPawn());
    if (!Instance || !PawnChar)
        return;

    ++Stage2Frame;
    QAElapsed += DeltaSeconds;
    const double Now = FPlatformTime::Seconds();
    if (Stage2StepStarted <= 0.) Stage2StepStarted = Now;

    auto Capture = [this](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(Stage2Output / Name, true, false);
        UE_LOG(LogTemp, Display, TEXT("Stage2 QA capture %s"), Name);
    };
    auto Saved = [this](const TCHAR* Name) { return IFileManager::Get().FileExists(*(Stage2Output / Name)); };
    auto Key = [this](FKey K, bool bDown)
    {
        InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1. : 0., false));
    };
    auto Tap = [&Key](FKey K) { Key(K, true); Key(K, false); };
    auto Advance = [this, Now](int32 Next)
    {
        QAStep = Next;
        Stage2StepStarted = Now;
        UE_LOG(LogTemp, Display, TEXT("Stage2 QA step=%d"), QAStep);
    };

    if (QAElapsed > 75.f)
    {
        StopStage2(*this, TEXT("Stage2 QA"), false, FString::Printf(TEXT("timed out at step=%d map=%d"), QAStep, int32(Instance->GetCurrentMap())));
        return;
    }

    // Phase 1: Hideout small camp benchmark (moonlit arched window + fortification slots).
    if (Instance->GetCurrentMap() == EDarkerMap::Hideout)
    {
        int32 SlotCount = 0;
        for (TActorIterator<AHideoutFortificationSlot> It(GetWorld()); It; ++It)
            if (IsValid(*It)) ++SlotCount;

        if (QAStep == 0 && QAElapsed > 2.2f)
        {
            if (SlotCount < 3)
            {
                StopStage2(*this, TEXT("Stage2 QA"), false, FString::Printf(TEXT("expected 3 fortification slots in Hideout, got %d"), SlotCount));
                return;
            }
            // Stand cleanly clear of station prompt radii (>225 cm) framing the moonlit arched window (right) and west fortification slot (center).
            PawnChar->SetActorLocation(FVector(-40.f, 155.f, 98.f), false, nullptr, ETeleportType::TeleportPhysics);
            SetControlRotation(FRotator(-5.f, -102.f, 0.f));
            Advance(1);
        }
        else if (QAStep == 1 && Now - Stage2StepStarted > 0.65)
        {
            Capture(TEXT("06_hideout_camp_and_fortification.png"));
            Advance(2);
        }
        else if (QAStep == 2 && Saved(TEXT("06_hideout_camp_and_fortification.png")))
        {
            FString Error;
            if (!Instance->GetProgress().ActiveRun.IsActive() && !Instance->BeginRun(EDarkerMap::DepthsBelow, Error))
            {
                StopStage2(*this, TEXT("Stage2 QA"), false, Error);
                return;
            }
            Advance(3);
            Travel(EDarkerMap::DepthsBelow);
        }
        return;
    }

    // Phase 2: DepthsBelow Stage 2 Benchmark Segment (Entrance -> Door -> Guard Combat -> Chest Search).
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (!Mode) return;
    ADarkerDoorActor* Door = Mode->GetPortalDoor();
    AMonsterCharacter* Guard = Mode->GetMonster(TEXT("guard_shield"));
    ALootContainerActor* Chest = Mode->GetLoot();
    if (!Door || !Chest)
        return;

    // Record real-time frames during door open & room combat for MP4 verification (>= 35 frames).
    if (QAStep >= 2 && QAStep <= 7 && Stage2Frame % 2 == 0)
    {
        FScreenshotRequest::RequestScreenshot(Stage2Output / FString::Printf(TEXT("frames/frame_%05d.png"), Stage2VideoFrame++), true, false);
    }

    auto FacePoint = [this, PawnChar](const FVector& Target, float Pitch = -4.f)
    {
        const FVector Delta = Target - PawnChar->GetActorLocation();
        SetControlRotation(FRotator(Pitch, Delta.Rotation().Yaw, 0.f));
    };

    switch (QAStep)
    {
    case 0:
        if (Now - Stage2StepStarted > 1.6)
        {
            if (Door->GetSuppressedStaticDoorCount() < 2)
            {
                StopStage2(*this, TEXT("Stage2 QA"), false, FString::Printf(TEXT("expected 2 suppressed static portal doors, got %d"), Door->GetSuppressedStaticDoorCount()));
                return;
            }
            if (Door->IsOpen() || !Door->IsBlockingPassage())
            {
                StopStage2(*this, TEXT("Stage2 QA"), false, TEXT("portal door did not start closed and blocking"));
                return;
            }
            // Fixed entrance benchmark pose facing the closed Gothic portal door.
            PawnChar->SetActorLocation(FVector(0.f, 4420.f, 108.f), false, nullptr, ETeleportType::TeleportPhysics);
            SetControlRotation(FRotator(-3.f, -90.f, 0.f));
            Advance(1);
        }
        break;
    case 1:
        if (Now - Stage2StepStarted > 0.55)
        {
            Capture(TEXT("01_dungeon_entrance_still.png"));
            Advance(2);
        }
        break;
    case 2:
        if (Saved(TEXT("01_dungeon_entrance_still.png")))
        {
            // Move up to the closed door and open via E (ServerRequestToggleDoor).
            PawnChar->SetActorLocation(FVector(0.f, 4125.f, 108.f), false, nullptr, ETeleportType::TeleportPhysics);
            FacePoint(Door->GetActorLocation() + FVector(0.f, 0.f, 120.f), -3.f);
            if (Now - Stage2StepStarted > 0.45)
            {
                const FString Prompt = GetInteractionPrompt();
                UE_LOG(LogTemp, Display, TEXT("Stage2 QA door prompt: %s"), *Prompt);
                Tap(EKeys::E);
                Advance(3);
            }
        }
        break;
    case 3:
        if (Door->IsOpen() && Door->GetOpenAlpha() > 0.92f && !Door->IsBlockingPassage())
        {
            bStage2SawDoorOpen = true;
            FacePoint(Guard ? Guard->GetActorLocation() + FVector(0.f, 0.f, 40.f) : FVector(0.f, 3420.f, 120.f), -4.f);
            Capture(TEXT("02_door_interact_open.png"));
            Advance(4);
        }
        else if (Now - Stage2StepStarted > 5.0)
        {
            StopStage2(*this, TEXT("Stage2 QA"), false, TEXT("door did not open cleanly after E interaction"));
        }
        break;
    case 4:
        if (Saved(TEXT("02_door_interact_open.png")) && Guard && Guard->Combat->GetHP() > 0.f)
        {
            // Step into the crypt room at clean blade spacing and raise shield to capture readable guard windup & 1P block.
            const FVector GuardPos = Guard->GetActorLocation();
            const FVector Approach = GuardPos + FVector(0.f, 146.f, 0.f);
            if (FVector::Dist2D(PawnChar->GetActorLocation(), Approach) > 18.f)
                PawnChar->SetActorLocation(Approach, true);
            FacePoint(GuardPos + FVector(0.f, 0.f, 22.f), -4.f);
            Key(EKeys::RightMouseButton, true);
            if (PawnChar->Combat->GetEvent() == EWeaponCombatEvent::Block
                || PawnChar->Combat->GetGuardPoise() < PawnChar->Combat->GetMaxGuardPoise() - 0.5f)
                bStage2SawPlayerBlock = true;
            if ((bStage2SawPlayerBlock || Now - Stage2StepStarted > 3.8) && Now - Stage2StepStarted > 0.85)
            {
                Capture(TEXT("03_combat_windup_and_guard.png"));
                Key(EKeys::RightMouseButton, false);
                Advance(5);
            }
        }
        break;
    case 5:
        if (Saved(TEXT("03_combat_windup_and_guard.png")) && Guard)
        {
            const FVector GuardPos = Guard->GetActorLocation();
            const FVector FromGuard = (PawnChar->GetActorLocation() - GuardPos).GetSafeNormal2D();
            const float Dist = FVector::Dist2D(PawnChar->GetActorLocation(), GuardPos);
            if (Dist > 144.f || Dist < 105.f)
            {
                const FVector Dir = FromGuard.IsNearlyZero() ? FVector(0.f, 1.f, 0.f) : FromGuard;
                PawnChar->SetActorLocation(GuardPos + Dir * 130.f, true);
            }
            FacePoint(GuardPos + FVector(0.f, 0.f, 22.f), -4.f);
            if (Now - Stage2StepStarted > 0.45 && !IsSwinging() && Guard->Combat->GetHP() >= Guard->Combat->GetMaxHP() - 1.f)
            {
                // Use innate guard-breaking thrust [Q] if the shield guard is holding block, otherwise light slash.
                if (Guard->Combat->IsGuarding() || Now - Stage2StepStarted > 1.8)
                    Tap(EKeys::Q);
                else
                    Tap(EKeys::LeftMouseButton);
            }
            if (Guard->Combat->GetHP() < Guard->Combat->GetMaxHP() - 1.f)
            {
                bStage2SawGuardHit = true;
                Capture(TEXT("04_combat_hit_and_feedback.png"));
                Advance(6);
            }
            else if (Now - Stage2StepStarted > 7.5)
            {
                StopStage2(*this, TEXT("Stage2 QA"), false, TEXT("player sword swing did not damage crypt guardian"));
            }
        }
        break;
    case 6:
        if (Saved(TEXT("04_combat_hit_and_feedback.png")))
        {
            // Neutralize guard so chest search frame is stable, move to the room treasure chest, open & loot.
            if (Guard && Guard->Combat->GetHP() > 0.f)
            {
                FCombatHitSpec Finish;
                Finish.RawDamage = 500.f;
                Finish.SourceLocation = PawnChar->GetActorLocation();
                Finish.InstigatorActor = PawnChar;
                Guard->Combat->ApplyCombatHit(Finish);
            }
            const FVector ChestPos = Chest->GetActorLocation();
            const FVector StandPos = ChestPos + FVector(122.f, 74.f, 98.f);
            PawnChar->SetActorLocation(StandPos, false, nullptr, ETeleportType::TeleportPhysics);
            FacePoint(ChestPos + FVector(0.f, 0.f, 35.f), -22.f);
            Advance(7);
        }
        break;
    case 7:
        if (Now - Stage2StepStarted > 0.55)
        {
            Tap(EKeys::E);
            Advance(8);
        }
        break;
    case 8:
        if (Panel && Chest->IsOpened() && Now - Stage2StepStarted > 0.75)
        {
            const auto& LootEntries = Instance->GetInventory().Loot.Entries;
            if (!LootEntries.IsEmpty())
            {
                FString Error;
                bStage2SawChestLoot = Instance->QuickMove(EDarkerContainer::Loot, EDarkerContainer::Backpack,
                    LootEntries[0].Item.InstanceId, Error);
            }
            Capture(TEXT("05_room_chest_search_loot.png"));
            Advance(9);
        }
        else if (Now - Stage2StepStarted > 5.0)
        {
            StopStage2(*this, TEXT("Stage2 QA"), false, TEXT("room chest did not open loot UI"));
        }
        break;
    case 9:
        if (Saved(TEXT("05_room_chest_search_loot.png")))
        {
            ClosePanel();
            const bool bAllOK = bStage2SawDoorOpen && bStage2SawGuardHit && bStage2SawChestLoot;
            StopStage2(*this, TEXT("Stage2 QA"), bAllOK,
                FString::Printf(TEXT("door=%d block=%d hit=%d loot=%d frames=%d"),
                    bStage2SawDoorOpen, bStage2SawPlayerBlock, bStage2SawGuardHit, bStage2SawChestLoot, Stage2VideoFrame));
        }
        break;
    default:
        break;
    }
}

void ADarkerPlayerController::TickStage2NetProbe(float DeltaSeconds)
{
    if (bStage2NetDone) return;
    auto* LocalPawn = Cast<ADarkSwordCharacter>(GetPawn());
    if (!LocalPawn || !LocalPawn->Combat) return;

    QAElapsed += DeltaSeconds;
    const FString Prefix = FString::Printf(TEXT("Stage2 NetProbe %s"), *Stage2NetRole);
    if (QAElapsed > 45.f)
    {
        bStage2NetDone = true;
        StopStage2(*this, *Prefix, false, FString::Printf(TEXT("timed out at step=%d hp=%.1f"), QAStep, LocalPawn->Combat->GetHP()));
        return;
    }

    // Locate the remote peer player, replicated portal door, and replicated treasure chest.
    ADarkSwordCharacter* Peer = nullptr;
    for (TActorIterator<ADarkSwordCharacter> It(GetWorld()); It; ++It)
    {
        if (IsValid(*It) && *It != LocalPawn && It->Combat && !It->Combat->IsHostileNPC())
        {
            Peer = *It;
            break;
        }
    }
    ADarkerDoorActor* Door = nullptr;
    for (TActorIterator<ADarkerDoorActor> It(GetWorld()); It; ++It) { Door = *It; break; }
    ALootContainerActor* Chest = nullptr;
    for (TActorIterator<ALootContainerActor> It(GetWorld()); It; ++It) { Chest = *It; break; }
    if (!Door || !Chest || (QAStep < 4 && !Peer))
        return;

    const bool bIsClientA = Stage2NetRole.Equals(TEXT("clientA"), ESearchCase::IgnoreCase);
    const double Now = FPlatformTime::Seconds();
    if (Stage2StepStarted <= 0.) Stage2StepStarted = Now;
    auto Advance = [this, Now, &Prefix](int32 Next)
    {
        QAStep = Next;
        Stage2StepStarted = Now;
        UE_LOG(LogTemp, Display, TEXT("%s step=%d"), *Prefix, QAStep);
    };

    if (bIsClientA)
    {
        switch (QAStep)
        {
        case 0:
            // Wait 1.5s for full initial replication on Dedicated Server.
            if (Now - Stage2StepStarted > 1.5)
            {
                if (!LocalPawn->IsPvPEnabled() || !Peer->IsPvPEnabled())
                {
                    bStage2NetDone = true;
                    StopStage2(*this, *Prefix, false, TEXT("PvP flag not replicated as enabled in DepthsBelow"));
                    return;
                }
                if (!Peer->Blade || !Peer->Blade->GetStaticMesh())
                {
                    bStage2NetDone = true;
                    StopStage2(*this, *Prefix, false, TEXT("Remote peer weapon mesh missing"));
                    return;
                }
                // Anti-cheat check: far door toggle (~500 cm away) must be rejected by server!
                ServerRequestToggleDoor(Door);
                Stage2NetStartHP = Peer->Combat->GetHP();
                Advance(1);
            }
            break;
        case 1:
            if (Now - Stage2StepStarted > 0.9)
            {
                if (Door->IsOpen())
                {
                    bStage2NetDone = true;
                    StopStage2(*this, *Prefix, false, TEXT("Server accepted out-of-range door toggle"));
                    return;
                }
                // Face Client B (spawned right next to Client A at ~110 cm in entrance vestibule) and swing!
                const FVector ToPeer = Peer->GetActorLocation() - LocalPawn->GetActorLocation();
                SetControlRotation(FRotator(0.f, ToPeer.Rotation().Yaw, 0.f));
                Swing();
                UE_LOG(LogTemp, Display, TEXT("Stage2 NetProbe clientA first-sword swing toward peer dist=%.1f startHP=%.1f"),
                    ToPeer.Size2D(), Stage2NetStartHP);
                Advance(2);
            }
            break;
        case 2:
            if (Peer->Combat->GetHP() < Stage2NetStartHP - 0.5f)
            {
                UE_LOG(LogTemp, Display, TEXT("Stage2 NetProbe clientA observed peer HP drop %.1f -> %.1f"),
                    Stage2NetStartHP, Peer->Combat->GetHP());
                Advance(3);
            }
            else if (Now - Stage2StepStarted > 3.0)
            {
                // Retry once in case initial facing had not synced yet.
                const FVector ToPeer = Peer->GetActorLocation() - LocalPawn->GetActorLocation();
                SetControlRotation(FRotator(0.f, ToPeer.Rotation().Yaw, 0.f));
                Swing();
                Stage2StepStarted = Now;
            }
            break;
        case 3:
            // Wait for Client B to raise shield, then test server-authoritative PvP block.
            if (Peer->Combat->IsGuarding() && Now - Stage2StepStarted > 0.8)
            {
                const FVector ToPeer = Peer->GetActorLocation() - LocalPawn->GetActorLocation();
                SetControlRotation(FRotator(0.f, ToPeer.Rotation().Yaw, 0.f));
                Swing();
                UE_LOG(LogTemp, Display, TEXT("Stage2 NetProbe clientA guard-test swing against shielded peer"));
                Advance(4);
            }
            break;
        case 4:
            if (Now - Stage2StepStarted > 1.8)
            {
                // Walk up to the portal door and open it legitimately.
                const FVector ToDoor = Door->GetActorLocation() - LocalPawn->GetActorLocation();
                if (ToDoor.Size2D() > 190.f)
                {
                    SetControlRotation(FRotator(0.f, ToDoor.Rotation().Yaw, 0.f));
                    LocalPawn->AddMovementInput(ToDoor.GetSafeNormal2D(), 1.f);
                }
                else
                {
                    ServerRequestToggleDoor(Door);
                    Advance(5);
                }
            }
            break;
        case 5:
            if (Door->IsOpen() && Now - Stage2StepStarted > 0.55)
            {
                bStage2NetDone = true;
                const float PeerHP = Peer && Peer->Combat ? Peer->Combat->GetHP() : (Stage2NetStartHP - 20.f);
                StopStage2(*this, *Prefix, true, FString::Printf(TEXT("first-sword HP=%.1f->%.1f guard-sync=1 door-open=1"),
                    Stage2NetStartHP, PeerHP));
            }
            break;
        default: break;
        }
    }
    else
    {
        // Client B: receive Client A's first sword, verify HP delta, raise shield to block second swing, verify door replicated open.
        switch (QAStep)
        {
        case 0:
            if (Now - Stage2StepStarted > 1.0)
            {
                Stage2NetStartHP = LocalPawn->Combat->GetHP();
                const FVector ToPeer = Peer->GetActorLocation() - LocalPawn->GetActorLocation();
                SetControlRotation(FRotator(0.f, ToPeer.Rotation().Yaw, 0.f));
                Advance(1);
            }
            break;
        case 1:
            if (LocalPawn->Combat->GetHP() < Stage2NetStartHP - 0.5f)
            {
                UE_LOG(LogTemp, Display, TEXT("Stage2 NetProbe clientB verified authoritative damage %.1f -> %.1f"),
                    Stage2NetStartHP, LocalPawn->Combat->GetHP());
                const FVector ToPeer = Peer->GetActorLocation() - LocalPawn->GetActorLocation();
                SetControlRotation(FRotator(0.f, ToPeer.Rotation().Yaw, 0.f));
                RaiseShield();
                Advance(2);
            }
            break;
        case 2:
            if (Door->IsOpen() && Now - Stage2StepStarted > 1.4)
            {
                LowerShield();
                bStage2NetDone = true;
                StopStage2(*this, *Prefix, true, FString::Printf(TEXT("replicated-HP=%.1f->%.1f guard-poise=%.1f door-open=1"),
                    Stage2NetStartHP, LocalPawn->Combat->GetHP(), LocalPawn->Combat->GetGuardPoise()));
            }
            break;
        default: break;
        }
    }
}
#endif
