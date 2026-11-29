#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "AssetCompilingManager.h"
#include "Blueprint/UserWidget.h"
#include "CombatAttributeComponent.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Extraction/ExtractionZoneActor.h"
#include "Extraction/LootContainerActor.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "Hideout/HideoutManagerActor.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Monsters/CaveTrollBossCharacter.h"
#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerBattleHUDWidget.h"
#include "UnrealClient.h"
#include "WeaponTraceComponent.h"

namespace
{
using K = EDarkerContainer;
constexpr int32 PrisonAwaitingInitialCapture = 4;

FGuid FindM4Item(const FDarkerInventoryState& Items, K Where, FName Id)
{
    for (const auto& Entry : Items.Get(Where).Entries)
        if (Entry.Item.ItemId == Id) return Entry.Item.InstanceId;
    return FGuid();
}

bool ClickM4(APlayerController& PC, UUserWidget* Panel, const TCHAR* Name)
{
    auto* Button = Panel ? Cast<UButton>(Panel->GetWidgetFromName(FName(Name))) : nullptr;
    auto Window = PC.GetWorld()->GetGameViewport()->GetWindow();
    if (!Button || !Window || !Button->GetIsEnabled() || !Button->IsVisible()) return false;
    const FGeometry& Geometry = Button->GetCachedGeometry();
    if (Geometry.GetLocalSize().IsNearlyZero()) return false;
    auto& Slate = FSlateApplication::Get();
    const FVector2D Pos = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
    const FModifierKeysState Modifiers;
    Slate.ProcessMouseMoveEvent(FPointerEvent(0, Pos, Slate.GetCursorPos(), {}, EKeys::Invalid, 0.f, Modifiers));
    Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),
        FPointerEvent(0, Pos, Pos, {EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0.f, Modifiers));
    Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, Pos, Pos, {}, EKeys::LeftMouseButton, 0.f, Modifiers));
    return true;
}

bool CheckPlankShieldGuard(ADarkSwordCharacter& Player)
{
    const auto* Shield = FindObjectFast<UStaticMeshComponent>(&Player, TEXT("OffhandShield"));
    if (!Shield || !Shield->GetStaticMesh() || Shield->GetStaticMesh()->GetFName() != TEXT("SM_Giant_PlankShield"))
        return false;
    UBoxComponent* Guard = nullptr;
    for (auto* Box : TInlineComponentArray<UBoxComponent*>(&Player))
        if (Player.WeaponTrace->IsGuardComponent(Box)) { Guard = Box; break; }
    if (!Guard || !Player.HasOffHand()) return false;

    auto Measure = [&](bool bFirstPerson, TArray<FTransform>& Frames)
    {
        Player.SetView(!bFirstPerson);
        Player.SetWeaponGuard(true);
        Frames.Add(Guard->GetComponentTransform());
        for (int32 Frame = 0; Frame < 2; ++Frame)
        {
            Player.UpdateGuardView(true, 0.f, .09f, bFirstPerson);
            Frames.Add(Guard->GetComponentTransform());
        }
        const bool bActive = Guard->GetCollisionEnabled() == ECollisionEnabled::QueryOnly;
        Player.SetWeaponGuard(false);
        return bActive;
    };
    TArray<FTransform> FirstPerson, ThirdPerson;
    const bool bFirstActive = Measure(true, FirstPerson);
    const bool bThirdActive = Measure(false, ThirdPerson);
    Player.SetView(false);
    return bFirstActive && bThirdActive && FirstPerson[0].Equals(ThirdPerson[0], .01)
        && FirstPerson[1].Equals(ThirdPerson[1], .01) && FirstPerson[2].Equals(ThirdPerson[2], .01);
}
}

void ADarkerPlayerController::TickM4QA(float Delta)
{
    auto* QAPawn = Cast<ADarkSwordCharacter>(GetPawn());
    auto* Game = GetGameInstance<UDarkerGameInstance>();
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (!QAPawn || !Game || !Mode) return;

    ++M4Frame;
    QAElapsed += Delta;
    M4StepSeconds += Delta;
    const EDarkerMap Map = Game->GetCurrentMap();
    const auto& Save = Game->GetProgress();
    const bool bPreview = M4Phase.StartsWith(TEXT("preview"));
    const bool bMultistory = M4Phase == TEXT("multistory") || M4Phase == TEXT("preview-multistory");
    FString Error;
    auto Step = [this](int32 Next)
    {
        QAStep = Next;
        M4StepSeconds = 0.f;
        UE_LOG(LogTemp, Display, TEXT("M4 QA %s step=%d"), *M4Phase, QAStep);
    };
    auto Stop = [this](bool bPassed, const FString& Reason)
    {
        UE_LOG(LogTemp, Display, TEXT("M4 QA %s %s: %s"), *M4Phase, bPassed ? TEXT("PASS") : TEXT("FAIL"), *Reason);
        M4Output.Reset();
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    };
    auto Key = [this](FKey Input, bool bDown)
    {
        InputKey(FInputKeyParams(Input, bDown ? IE_Pressed : IE_Released, bDown ? 1. : 0., false));
    };
    auto Tap = [&Key](FKey Input) { Key(Input, true); Key(Input, false); };
    auto Capture = [this](const TCHAR* Name, bool bUI = true)
    {
        FScreenshotRequest::RequestScreenshot(M4Output / Name, bUI, false);
    };
    const auto Go = [this, QAPawn](FVector Target, float Distance, float Pitch = 0.f)
    {
        const FVector Offset = Target - QAPawn->GetActorLocation();
        SetControlRotation(FRotator(Pitch, Offset.Rotation().Yaw, 0));
        if (Offset.Size2D() <= Distance) return true;
        QAPawn->AddMovementInput(Offset.GetSafeNormal2D(), 1.f);
        return false;
    };
    auto AtStation = [&](EHideoutStation Wanted)
    {
        if (FindStation() == Wanted)
        {
            Tap(EKeys::E);
            return;
        }
        const float Y = Wanted == EHideoutStation::Forge ? 0.f : 1.f;
        const float Side = QAPawn->GetActorLocation().Y < 196.f ? Y : 0.f;
        QAPawn->AddMovementInput(FVector(1, Side, 0).GetSafeNormal(), 1.f);
    };
    auto Item = [&](K Container, FName Id) { return FindM4Item(Game->GetInventory(), Container, Id); };
    auto Move = [&](K From, K To, FName Id) { return Game->QuickMove(From, To, Item(From, Id), Error); };
    auto Equip = [&](FName Id)
    {
        const K Source = Item(K::Stash, Id).IsValid() ? K::Stash : K::Backpack;
        return Move(Source, K::Equipment, Id);
    };
    auto GripError = [QAPawn]()
    {
        const auto* Mesh = QAPawn->GetMesh();
        const auto& Weapon = QAPawn->Blade->GetComponentTransform();
        double Worst = 0.;
        for (const auto& Bones : {TPair<FName, FName>(TEXT("hand_r"), TEXT("middle_01_r")),
            TPair<FName, FName>(TEXT("hand_l"), TEXT("middle_01_l"))})
        {
            const FVector Palm = FMath::Lerp(Mesh->GetSocketLocation(Bones.Key), Mesh->GetSocketLocation(Bones.Value), .6);
            Worst = FMath::Max(Worst, Weapon.InverseTransformPositionNoScale(Palm).Size2D());
        }
        return Worst;
    };
    auto StepFile = [this](const TCHAR* Name) { return IFileManager::Get().FileExists(*(M4Output / Name)); };

    if (QAElapsed > 115.f)
    {
        Stop(false, FString::Printf(TEXT("timeout map=%d step=%d HP=%d grounded=%d loc=%s"), static_cast<int32>(Map),
            QAStep, GetPlayerHealth(), QAPawn->GetCharacterMovement()->IsMovingOnGround(), *QAPawn->GetActorLocation().ToString()));
        return;
    }
    if (Map == EDarkerMap::Hideout)
    {
        if (Save.ActiveRun.IsActive() || QAElapsed < .65f) return;
        if (Save.LastReceipt.bPending)
        {
            if (Save.LastReceipt.Result != EDarkerReturn::Victory)
            {
                Stop(false, TEXT("expedition ended in defeat"));
                return;
            }
            if (M4Phase == TEXT("resume"))
            {
                const int32 Trophies = Save.Inventory.CountOwned(TEXT("treasure_troll_trophy"));
                const auto* BossSilver = Save.LastReceipt.BroughtBack.FindByPredicate([](const FDarkerItemInstance& Item)
                    { return Item.ItemId == TEXT("reliquary_silver"); });
                const FGuid Silver = BossSilver ? BossSilver->InstanceId : FGuid();
                const bool bSettledOnce = Save.SettledRunIds.Contains(Save.LastReceipt.RunId.ToString())
                    && !Game->SettleRun(Save.LastReceipt.RunId, EDarkerReturn::Victory, Error);
                const K Container = Save.Inventory.Stash.Find(Silver) ? K::Stash : K::Backpack;
                const bool bOpened = Trophies == 1 && Silver.IsValid() && Game->OpenReliquary(Container, Silver, Error);
                Stop(bSettledOnce && bOpened && Game->GetInventory().CountOwned(TEXT("treasure_troll_trophy")) == 1,
                    FString::Printf(TEXT("Boss reward after restart: settled once=%d trophies=%d exact silver=%s opened=%d %s"),
                        bSettledOnce, Trophies, *Silver.ToString(), bOpened, *Error));
            }
            else if (bMultistory)
                Stop(Save.LastReceipt.BroughtBack.ContainsByPredicate([](const FDarkerItemInstance& Entry)
                    { return Entry.ItemId == TEXT("reliquary_silver"); }), TEXT("Multistory loot extracted to camp"));
            else if (M4Phase == TEXT("prison"))
                ClickM4(*this, Panel, TEXT("M2SummaryConfirm"));
            else
                Stop(false, TEXT("unexpected settlement"));
            return;
        }
        if (M4Phase == TEXT("forge"))
        {
            if (QAStep == 0)
            {
                if (!Game->SeedM4QA(Error)) { Stop(false, TEXT("could not seed isolated forge resources")); return; }
                Step(1);
            }
            if (QAStep == 1 && !Panel)
            {
                AtStation(EHideoutStation::Forge);
                return;
            }
            if (QAStep == 1 && Save.HideoutTier < 3)
            {
                if (M4Frame % 18 == 0) ClickM4(*this, Panel, TEXT("M2Upgrade"));
                return;
            }
            if (QAStep == 1 && ClickM4(*this, Panel, TEXT("M4ForgeTab"))) { Step(2); return; }
            if (QAStep >= 2 && QAStep <= 14)
            {
                const auto& Recipe = DarkerCrafting::Recipes()[QAStep - 2];
                if (M4StepSeconds < .16f) return;
                const int32 Before = Game->GetInventory().CountOwned(Recipe.Product);
                const auto Name = FString::Printf(TEXT("Forge_%s"), *Recipe.Product.ToString());
                if (!ClickM4(*this, Panel, *Name)) return;
                if (Game->GetInventory().CountOwned(Recipe.Product) != Before + 1)
                { Stop(false, TEXT("forge button did not create the selected product")); return; }
                Step(QAStep + 1);
                return;
            }
            if (QAStep == 15 && M4StepSeconds > .22f) { Capture(TEXT("01_forge_ui_lv3_and_affix.png")); Step(16); return; }
            if (QAStep == 16 && StepFile(TEXT("01_forge_ui_lv3_and_affix.png")))
            {
                ClosePanel();
                const bool bEquipped = Equip(TEXT("t3_plank_shield")) && Equip(TEXT("t3_lord_plate"))
                    && Equip(TEXT("t3_dwarf_sword"));
                if (!bEquipped) { Stop(false, Error); return; }
                Step(17);
            }
            if (QAStep == 17 && M4StepSeconds > .25f)
            {
                if (QAPawn->Combat->GetMaxHP() != 130.f || !FMath::IsNearlyEqual(QAPawn->Combat->ScaleAttackDamage(100.f), 115.f)
                    || QAPawn->Combat->ScaleGuardCost(60.f) != 45.f)
                { Stop(false, TEXT("live equipment modifiers did not apply")); return; }
                if (!CheckPlankShieldGuard(*QAPawn)) { Stop(false, TEXT("plank shield collision differs by camera view")); return; }
                UE_LOG(LogTemp, Display, TEXT("M4 plank shield collision matches across views at start, middle and full guard"));
                if (!Equip(TEXT("t3_runic_hammer")) || !Equip(TEXT("t1_cloth_tunic"))) { Stop(false, Error); return; }
                Step(18);
            }
            if (QAStep == 18 && M4StepSeconds > .3f)
            {
                if (QAPawn->Combat->GetMaxHP() != 100.f || QAPawn->Combat->ScaleAttackDamage(100.f) != 100.f
                    || QAPawn->Combat->ScaleGuardCost(60.f) != 60.f
                    || !FMath::IsNearlyEqual(QAPawn->Combat->ScalePoiseDamage(50.f), 60.f, KINDA_SMALL_NUMBER))
                { Stop(false, TEXT("live unequip or Runic Hammer poise modifier did not apply")); return; }
                UE_LOG(LogTemp, Display, TEXT("M4 live affix values HP=130->100 Damage=115->100 Guard=45->60 Poise=50->60"));
                const double HammerGrip = GripError();
                UE_LOG(LogTemp, Display, TEXT("M4 native Hammer fitted palm error %.3f cm"), HammerGrip);
                if (HammerGrip > 8. || !Equip(TEXT("t2_steel_spear"))) { Stop(false, TEXT("Hammer grip or Spear equip failed")); return; }
                Step(19);
            }
            if (QAStep == 19 && M4StepSeconds > 1.2f)
            {
                if (GripError() > 8.) { Stop(false, TEXT("Spear idle grip missed its shaft")); return; }
                Tap(EKeys::V);
                Tap(EKeys::LeftMouseButton);
                Step(20);
            }
            if (QAStep == 20 && M4StepSeconds > .63f)
            {
                const double SpearGrip = GripError();
                UE_LOG(LogTemp, Display, TEXT("M4 native active Spear swing=%d palm error %.3f cm"), IsSwinging(), SpearGrip);
                if (!IsSwinging() || SpearGrip > 8.) { Stop(false, TEXT("Spear swing or double grip failed")); return; }
                Capture(TEXT("07_steel_spear_grip.png"));
                Step(21);
            }
            if (QAStep == 21 && StepFile(TEXT("07_steel_spear_grip.png")))
            {
                Tap(EKeys::V);
                if (!Equip(TEXT("t3_dwarf_sword")) || !Equip(TEXT("t3_lord_plate"))) { Stop(false, Error); return; }
                Step(22);
            }
            if (QAStep == 22 && M4StepSeconds > .25f)
            {
                if (!Panel) { AtStation(EHideoutStation::ExpeditionBoard); return; }
                if (Panel->IsA<UDarkerExpeditionBoardWidget>()) Step(23);
            }
            if (QAStep == 23 && M4StepSeconds > .75f)
            {
                Capture(TEXT("02_expedition_board_all4_unlocked.png"));
                Step(24);
            }
            if (QAStep == 24 && StepFile(TEXT("02_expedition_board_all4_unlocked.png")))
                Stop(true, TEXT("13 recipes forged by Slate clicks, two real upgrades and all four equipped T3 modifiers"));
            return;
        }
        if (M4Phase == TEXT("resume")) { Stop(false, TEXT("expected an active Prison RunID")); return; }
        if (M4Phase == TEXT("prison") && Save.LastReceipt.RunId.IsValid() && !Save.ActiveRun.IsActive()
            && Save.Inventory.CountOwned(TEXT("treasure_troll_trophy")) > 0)
        { Stop(false, TEXT("unexpected pre-existing Prison reward")); return; }
        if (Save.LastReceipt.RunId.IsValid() && bMultistory && Save.LastReceipt.Result == EDarkerReturn::Victory)
        { Stop(true, TEXT("Multistory extraction persisted")); return; }
        if (M4Phase == TEXT("prison") && QAStep == 0)
        {
            const FName Bandage(TEXT("cons_bandage"));
            while (Item(K::Stash, Bandage).IsValid() && Game->GetInventory().Backpack.Count(Bandage) < 10)
                if (!Move(K::Stash, K::Backpack, Bandage)) { Stop(false, Error); return; }
        }
        if (!Panel) { AtStation(EHideoutStation::ExpeditionBoard); return; }
        if (QAStep == 0 && ClickM4(*this, Panel, bMultistory ? TEXT("MultistoryCard") : TEXT("PrisonCard"))) Step(1);
        if (QAStep == 1 && M4StepSeconds > .25f) ClickM4(*this, Panel, TEXT("DepartButton"));
        return;
    }

    if (!Game->IsExpedition() || !Mode->GetExit() || !Mode->GetLoot() || QAElapsed < .65f) return;
    auto* Heavy = Mode->GetMonster(TEXT("heavy_axeman"));
    auto* Boss = Cast<ACaveTrollBossCharacter>(Mode->GetMonster(ACaveTrollBossCharacter::SpawnId));
    if (bPreview)
    {
        const TCHAR* Name = bMultistory ? TEXT("T_Multistory.png") : TEXT("T_Prison.png");
        if (M4RenderWarmupStart == 0.)
        {
#if WITH_EDITOR
            auto& Compiling = FAssetCompilingManager::Get();
            UE_LOG(LogTemp, Display, TEXT("M4 preview waits for %d compiling assets"), Compiling.GetNumRemainingAssets());
            Compiling.FinishAllCompilation();
#endif
            for (const FName Id : {FName(TEXT("guard_shield")), FName(TEXT("heavy_axeman")), ACaveTrollBossCharacter::SpawnId})
                if (auto* Mob = Mode->GetMonster(Id))
                {
                    if (auto* AI = Mob->GetController()) AI->SetActorTickEnabled(false);
                    Mob->SetActorTickEnabled(false);
                    Mob->SetActorHiddenInGame(true);
                }
            M4RenderWarmupStart = FPlatformTime::Seconds();
        }
        if (BattleHUD) BattleHUD->SetVisibility(ESlateVisibility::Collapsed);
        if (QAStep == 0 && FPlatformTime::Seconds() - M4RenderWarmupStart > 7.)
        {
            const auto& Flags = GetWorld()->GetGameViewport()->EngineShowFlags;
            UE_LOG(LogTemp, Display, TEXT("M4 QA view Materials=%d LightingOnly=%d DetailLighting=%d Diffuse=%d"),
                Flags.Materials, Flags.LightingOnlyOverride, Flags.OverrideDiffuseAndSpecular, Flags.Diffuse);
            QAPawn->SetEquipmentStowed(true);
            Capture(Name, false);
            Step(1);
        }
        if (QAStep == 1 && StepFile(Name))
            Stop(Heavy && (bMultistory || Boss), TEXT("map rendered at the playable spawn and encounter actors placed"));
        return;
    }
    if (M4Phase == TEXT("resume"))
    {
        const auto* Corpse = Save.Inventory.Corpses.Find(ACaveTrollBossCharacter::SpawnId);
        if (!Corpse || Boss || !Corpse->Contents.Entries.IsEmpty() || !Item(K::Backpack, TEXT("treasure_troll_trophy")).IsValid()
            || !Item(K::Backpack, TEXT("reliquary_silver")).IsValid())
        { Stop(false, TEXT("restarted active RunID did not preserve consumed boss chest")); return; }
        Go(Mode->GetExit()->GetActorLocation(), 65.f);
        return;
    }
    if (Map == EDarkerMap::Multistory)
    {
        auto* Guard = Mode->GetMonster(TEXT("guard_shield"));
        if (!Guard) return;
        if (QAStep == 0 && !IsThirdPersonView() && QAElapsed > .9f)
            Tap(EKeys::V);
        if (QAStep == 0 && QAElapsed > 2.f)
        {
            if (Go(Guard->GetActorLocation(), 140.f) && M4Frame % 15 == 0) Tap(EKeys::LeftMouseButton);
            if (IsSwinging()) { Capture(TEXT("03_multistory_expedition.png")); Step(1); }
        }
        if (QAStep == 1 && M4StepSeconds > .4f && Go(Mode->GetLoot()->GetActorLocation(), 150.f)) { Tap(EKeys::E); Step(2); }
        if (QAStep == 2 && M4StepSeconds > .3f)
        {
            if (!Panel || !Move(K::Loot, K::Backpack, TEXT("reliquary_silver"))) { Stop(false, TEXT("Multistory chest interaction failed")); return; }
            ClosePanel();
            Step(3);
        }
        if (QAStep == 3) Go(Mode->GetExit()->GetActorLocation(), 65.f);
        return;
    }
    if (!Boss || !Heavy) return;
    if (QAStep == 0)
    {
        if (QAElapsed < 2.8f) return;
        Go(Heavy->GetActorLocation(), 150.f, -2.f);
        if (QAElapsed < 3.f) return;
        if (IsThirdPersonView() || IsGuarding() || !Item(K::Equipment, TEXT("t3_plank_shield")).IsValid())
        { Stop(false, TEXT("Prison capture requires the equipped plank shield at first-person rest")); return; }
        UE_LOG(LogTemp, Display, TEXT("M4 plank shield first-person unraised capture speed=%.1f cm/s"), QAPawn->GetVelocity().Size2D());
        Capture(TEXT("04_prison_expedition.png"));
        Step(PrisonAwaitingInitialCapture);
        return;
    }
    if (QAStep == PrisonAwaitingInitialCapture)
    {
        if (!StepFile(TEXT("04_prison_expedition.png"))) return;
        Tap(EKeys::V);
        Step(1);
        return;
    }
    if (M4Frame % 4 == 0 && QAStep < 6)
        Capture(*FString::Printf(TEXT("frames/frame_%05d.png"), M4VideoFrame++));
    if (GetPlayerHealth() <= 100 && M4Frame % 30 == 0) Tap(EKeys::Four);
    if (Heavy->Combat->GetHP() > 0.f)
    {
        if (Go(Heavy->GetActorLocation(), 104.f, -4.f) && !IsSwinging() && M4Frame % 9 == 0)
            Tap(EKeys::LeftMouseButton);
        return;
    }
    if (Boss->Combat->GetHP() > 0.f)
    {
        const FString Hint = Boss->CombatHint().ToString();
        const bool bWindup = Hint.StartsWith(TEXT("重锤蓄力"));
        const bool bBlocked = Boss->GetBlockedSlams() > 0;
        const bool bHit = Boss->GetLandedSlams() > 0;
        if (Boss->IsPhaseTwo() && !bM4BossCapture && M4Frame % 4 != 0)
        {
            Capture(TEXT("05_cave_troll_boss_fight.png"));
            bM4BossCapture = true;
        }
        if (bHit && bBlocked && Boss->GetEvadedSlams() == 0)
        {
            const FVector TowardBoss = Boss->GetActorLocation() - QAPawn->GetActorLocation();
            SetControlRotation(FRotator(-4, TowardBoss.Rotation().Yaw, 0));
            if (bWindup)
                QAPawn->AddMovementInput((QAPawn->GetActorLocation() - Boss->GetSlamPoint()).GetSafeNormal2D(), 1.f);
            else if (TowardBoss.Size2D() < 242.f)
                QAPawn->AddMovementInput(-TowardBoss.GetSafeNormal2D(), 1.f);
            Key(EKeys::RightMouseButton, false);
            return;
        }
        const bool bInRange = Go(Boss->GetActorLocation(), 135.f, -4.f);
        const bool bGuard = bWindup && (!bBlocked || bHit) && QAPawn->Combat->GetStamina() > 46.f;
        Key(EKeys::RightMouseButton, bGuard);
        if (bInRange && !bGuard && !IsSwinging() && M4Frame % 9 == 0)
            Tap(EKeys::LeftMouseButton);
        return;
    }
    if (QAStep == 1)
    {
        Key(EKeys::RightMouseButton, false);
        if (Mode->HasCorpseBox(ACaveTrollBossCharacter::SpawnId)
            && Go(Boss->GetActorLocation(), 147.f, -12.f)) { Tap(EKeys::E); Step(2); }
        return;
    }
    if (QAStep == 2 && M4StepSeconds > .3f)
    {
        if (!Panel || Save.Inventory.SelectedCorpse != ACaveTrollBossCharacter::SpawnId)
        { Stop(false, TEXT("interaction did not select the Boss chest")); return; }
        Capture(TEXT("06_cave_troll_loot_and_extract.png"));
        Step(3);
    }
    if (QAStep == 3 && StepFile(TEXT("06_cave_troll_loot_and_extract.png")))
    {
        const bool bLoot = Move(K::Loot, K::Backpack, TEXT("reliquary_silver"))
            && Move(K::Loot, K::Backpack, TEXT("treasure_troll_trophy"));
        Stop(bLoot && bM4BossCapture && Boss->GetBlockedSlams() > 0 && Boss->GetLandedSlams() > 0 && Boss->GetEvadedSlams() > 0,
            FString::Printf(TEXT("real Boss combat phase2=%d block=%d hit=%d evade=%d loot=%d; checkpoint before process restart"),
                bM4BossCapture, Boss->GetBlockedSlams(), Boss->GetLandedSlams(), Boss->GetEvadedSlams(), bLoot));
    }
}
#endif
