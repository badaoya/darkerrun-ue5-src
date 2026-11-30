#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "Algo/AllOf.h"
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
#include "EngineUtils.h"
#include "Extraction/DarkerSaveSlots.h"
#include "Extraction/ExtractionZoneActor.h"
#include "Extraction/LootContainerActor.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "Hideout/HideoutManagerActor.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Monsters/CaveTrollBossCharacter.h"
#include "Monsters/MonsterCharacter.h"
#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerBattleHUDWidget.h"
#include "UnrealClient.h"
#include "WeaponTraceComponent.h"

namespace
{
using K = EDarkerContainer;
constexpr int32 PrisonAwaitingInitialCapture = 4;
const FName TrollLoot[] = {TEXT("reliquary_gold"), TEXT("treasure_troll_trophy"),
    TEXT("rem_cave_troll"), TEXT("whetblade_somber"), TEXT("stone_3")};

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
    if (M4Phase == TEXT("m6"))
    {
        if (QAElapsed < .65f || bChangingMap) return;
        const FString IdentityPath = M4Output / TEXT("m6_sword_instance.txt");
        const auto* Sword = Save.Inventory.Equipment.AtSlot(EDarkerEquipSlot::MainHand);
        if (!Sword || Sword->Item.ItemId != TEXT("t1_iron_sword"))
        { Stop(false, TEXT("migrated QA profile must have its original iron sword equipped")); return; }
        if (Game->IsExpedition())
        {
            if (!M6GuardSample.IsValid())
            {
                if (!QAPawn->GetCharacterMovement()->IsMovingOnGround()) return;
                const FVector Origin = QAPawn->GetActorLocation();
                const FVector Forward = QAPawn->GetActorForwardVector();
                auto* Guard = GetWorld()->SpawnActor<AMonsterCharacter>(Origin + Forward * 175.,
                    (-Forward).Rotation());
                if (!Guard) { Stop(false, TEXT("could not spawn stationary M6 shield sample")); return; }
                Guard->Initialize(*UMonsterDefinition::CreateNative(Guard, TEXT("guard_shield")), TEXT("qa_m6_shield"));
                Guard->GetCharacterMovement()->DisableMovement();
                if (auto* AI = Guard->GetController()) AI->SetActorTickEnabled(false);
                Guard->SetWeaponGuard(true);
                Guard->UpdateLocomotion(true);
                M6GuardSample = Guard;
                SetControlRotation(Forward.Rotation());
                if (!IsThirdPersonView()) Tap(EKeys::V);
                Step(1);
            }
            if (M4Frame % 2 == 0)
                FScreenshotRequest::RequestScreenshot(M4Output / FString::Printf(TEXT("frames/frame_%05d.png"), M4VideoFrame++), true, false);
            if (QAStep == 1 && M4StepSeconds > .4f)
            {
                Tap(EKeys::Q);
                Step(2);
            }
            if (QAStep == 2)
            {
                const auto* Guard = CastChecked<AMonsterCharacter>(M6GuardSample.Get());
                if (Guard->Combat->GetEvent() != EWeaponCombatEvent::Block) return;
                if (Guard->Combat->GetHP() >= Guard->Combat->GetMaxHP() || Guard->Combat->GetGuardPoise() >= Guard->Combat->GetMaxGuardPoise())
                { Stop(false, TEXT("Q did not apply both shield chip and guard loss")); return; }
                UE_LOG(LogTemp, Display, TEXT("M6 real Q blocked: HP %.2f -> %.2f, guard %.2f -> %.2f"),
                    Guard->Combat->GetMaxHP(), Guard->Combat->GetHP(), Guard->Combat->GetMaxGuardPoise(), Guard->Combat->GetGuardPoise());
                Capture(TEXT("m6_q_shield_hit.png"));
                Step(3);
            }
            if (QAStep == 3 && M4StepSeconds > .48f && StepFile(TEXT("m6_q_shield_hit.png")))
            {
                const FName Skill = QAPawn->Combat->GetEquipment().SkillId;
                const double Cooldown = GetSkillCooldownRemaining(Skill);
                OpenInventory(false, K::Backpack);
                const bool bOpened = Panel != nullptr;
                ClosePanel();
                if (!bOpened || Cooldown <= 0. || GetSkillCooldownRemaining(Skill) != Cooldown)
                { Stop(false, TEXT("opening the inventory changed the cooldown")); return; }

                FDarkerCorpseLoot TestLoot;
                TestLoot.Contents.Insert(DarkerItems::Create(TEXT("stone_1")));
                const FName LootId(TEXT("qa_m6_forge_supply"));
                if (!FFileHelper::SaveStringToFile(Sword->Item.InstanceId.ToString(), *IdentityPath)
                    || !Game->RecordCorpse(LootId, TestLoot, Error))
                { Stop(false, Error); return; }
                Game->SelectCorpse(LootId);
                if (!Move(K::Loot, K::Backpack, TEXT("stone_1"))
                    || !Game->SettleRun(Game->GetProgress().ActiveRun.RunId, EDarkerReturn::Victory, Error))
                { Stop(false, Error); return; }
                Travel(EDarkerMap::Hideout);
            }
            return;
        }
        if (Map != EDarkerMap::Hideout || Save.ActiveRun.IsActive()) return;
        FString Expected;
        if (!FFileHelper::LoadFileToString(Expected, *IdentityPath) || Expected != Sword->Item.InstanceId.ToString())
        { Stop(false, TEXT("original sword GUID did not survive the return")); return; }
        if (Save.LastReceipt.bPending && !AcknowledgeSummary(Error)) { Stop(false, Error); return; }
        if (QAStep == 0)
        {
            if (!Game->UpgradeItem(Sword->Item.InstanceId, Error)) { Stop(false, Error); return; }
            FString Profile;
            FParse::Value(FCommandLine::Get(), TEXT("M4Profile="), Profile);
            const FDarkerSaveSlots Slots(FPaths::ProjectDir() / TEXT("Saved/M4/Profiles") / Profile);
            const auto* Reloaded = Slots.ReadLatest();
            const auto* Upgraded = Reloaded ? Reloaded->Inventory.Equipment.AtSlot(EDarkerEquipSlot::MainHand) : nullptr;
            if (!Upgraded || Upgraded->Item.InstanceId.ToString() != Expected || Upgraded->Item.UpgradeLevel != 1)
            { Stop(false, TEXT("latest generation failed upgraded sword reload")); return; }
            Step(4);
        }
        if (QAStep == 4 && M4StepSeconds > .2f)
        {
            if (!FMath::IsNearlyEqual(QAPawn->Combat->GetEquipment().Damage, 26.f * 1.12f, KINDA_SMALL_NUMBER))
            { Stop(false, TEXT("same weapon instance stats did not refresh after forging")); return; }
            Stop(true, TEXT("M4 A/B save, live iron sword Q shield chip, return, same-GUID upgrade and disk reload"));
        }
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
                const auto* BossReliquary = Save.LastReceipt.BroughtBack.FindByPredicate([](const FDarkerItemInstance& Item)
                    { return Item.ItemId == TEXT("reliquary_gold"); });
                const FGuid Reliquary = BossReliquary ? BossReliquary->InstanceId : FGuid();
                const bool bSettledOnce = Save.SettledRunIds.Contains(Save.LastReceipt.RunId.ToString())
                    && !Game->SettleRun(Save.LastReceipt.RunId, EDarkerReturn::Victory, Error);
                const K Container = Save.Inventory.Stash.Find(Reliquary) ? K::Stash
                    : Save.Inventory.Pouch.Find(Reliquary) ? K::Pouch : K::Backpack;
                const bool bOpened = Trophies == 1 && Reliquary.IsValid() && Game->OpenReliquary(Container, Reliquary, Error);
                Stop(bSettledOnce && bOpened && Game->GetInventory().CountOwned(TEXT("treasure_troll_trophy")) == 1,
                    FString::Printf(TEXT("Boss reward after restart: settled once=%d trophies=%d exact gold=%s opened=%d %s"),
                        bSettledOnce, Trophies, *Reliquary.ToString(), bOpened, *Error));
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
            const int32 RecipesDone = 2 + DarkerCrafting::Recipes().Num();
            if (QAStep >= 2 && QAStep < RecipesDone)
            {
                TArray<FDarkerRecipe> ForgeOrder(DarkerCrafting::Recipes().GetData(), DarkerCrafting::Recipes().Num());
                ForgeOrder.StableSort([](const FDarkerRecipe& A, const FDarkerRecipe& B)
                {
                    const auto SizeA = DarkerItems::Find(A.Product)->GridSize;
                    const auto SizeB = DarkerItems::Find(B.Product)->GridSize;
                    return SizeA.X * SizeA.Y > SizeB.X * SizeB.Y;
                });
                const auto& Recipe = ForgeOrder[QAStep - 2];
                if (M4StepSeconds < .16f) return;
                Error = DarkerCrafting::MissingMaterials(Recipe, Game->GetInventory(), Save.HideoutTier);
                if (!Error.IsEmpty()) { Stop(false, Recipe.Product.ToString() + TEXT(": ") + Error); return; }
                const int32 Before = Game->GetInventory().CountOwned(Recipe.Product);
                const auto Name = FString::Printf(TEXT("Forge_%s"), *Recipe.Product.ToString());
                if (!ClickM4(*this, Panel, *Name)) return;
                if (Game->GetInventory().CountOwned(Recipe.Product) != Before + 1)
                { Stop(false, TEXT("forge button did not create the selected product")); return; }
                Step(QAStep + 1);
                return;
            }
            if (QAStep == RecipesDone && M4StepSeconds > .22f) { Capture(TEXT("01_forge_ui_lv3_and_affix.png")); Step(RecipesDone + 1); return; }
            if (QAStep == RecipesDone + 1 && StepFile(TEXT("01_forge_ui_lv3_and_affix.png")))
            {
                ClosePanel();
                const bool bEquipped = Equip(TEXT("t3_plank_shield")) && Equip(TEXT("t3_lord_plate"))
                    && Equip(TEXT("t3_dwarf_sword"));
                if (!bEquipped) { Stop(false, Error); return; }
                Step(RecipesDone + 2);
            }
            if (QAStep == RecipesDone + 2 && M4StepSeconds > .25f)
            {
                auto* Combat = QAPawn->Combat.Get();
                if (Combat->GetMaxHP() != 130.f || !FMath::IsNearlyEqual(Combat->GetEquipment().Damage, 51.75f))
                { Stop(false, TEXT("live equipment modifiers did not apply")); return; }
                if (!CheckPlankShieldGuard(*QAPawn)) { Stop(false, TEXT("plank shield collision differs by camera view")); return; }
                FCombatHitSpec Hit;
                Hit.RawDamage = 50.f;
                Hit.GuardDamage = 60.f;
                Hit.SourceLocation = QAPawn->GetActorLocation() + QAPawn->GetActorForwardVector() * 100.f;
                Hit.bShieldContact = true;
                QAPawn->SetWeaponGuard(true);
                const auto Result = Combat->ApplyCombatHit(Hit);
                QAPawn->SetWeaponGuard(false);
                if (!Result.bBlocked || !FMath::IsNearlyEqual(Result.Damage, 2.f, KINDA_SMALL_NUMBER) || Result.GuardDamage != 45.f)
                {
                    Stop(false, FString::Printf(TEXT("plank shield mismatch: blocked=%d chip=%.6f guard loss=%.6f"),
                        Result.bBlocked, Result.Damage, Result.GuardDamage));
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("M4 plank shield collision matches across views at start, middle and full guard"));
                if (!Equip(TEXT("t3_runic_hammer")) || !Equip(TEXT("t1_cloth_tunic"))) { Stop(false, Error); return; }
                Step(RecipesDone + 3);
            }
            if (QAStep == RecipesDone + 3 && M4StepSeconds > .3f)
            {
                const auto& Stats = QAPawn->Combat->GetEquipment();
                if (QAPawn->Combat->GetMaxHP() != 100.f || Stats.Damage != 56.f || Stats.bCanBlock
                    || QAPawn->HasOffHand() || QAPawn->Combat->GetMaxGuardPoise() != 0.f
                    || !FMath::IsNearlyEqual(Stats.PoiseDamage, 57.6f, KINDA_SMALL_NUMBER))
                { Stop(false, TEXT("live unequip or Runic Hammer poise modifier did not apply")); return; }
                UE_LOG(LogTemp, Display, TEXT("M4 live affix values HP=130->100 Damage=51.75->56 GuardLoss=45 OffHandLocked=1 HammerPoise=57.6"));
                const double HammerGrip = GripError();
                UE_LOG(LogTemp, Display, TEXT("M4 native Hammer fitted palm error %.3f cm"), HammerGrip);
                if (HammerGrip > 8. || !Equip(TEXT("t2_steel_spear"))) { Stop(false, TEXT("Hammer grip or Spear equip failed")); return; }
                Step(RecipesDone + 4);
            }
            if (QAStep == RecipesDone + 4 && M4StepSeconds > 1.2f)
            {
                if (GripError() > 8.) { Stop(false, TEXT("Spear idle grip missed its shaft")); return; }
                Tap(EKeys::V);
                Tap(EKeys::LeftMouseButton);
                Step(RecipesDone + 5);
            }
            if (QAStep == RecipesDone + 5 && M4StepSeconds > .63f)
            {
                const double SpearGrip = GripError();
                UE_LOG(LogTemp, Display, TEXT("M4 native active Spear swing=%d palm error %.3f cm"), IsSwinging(), SpearGrip);
                if (!IsSwinging() || SpearGrip > 8.) { Stop(false, TEXT("Spear swing or double grip failed")); return; }
                Capture(TEXT("07_steel_spear_grip.png"));
                Step(RecipesDone + 6);
            }
            if (QAStep == RecipesDone + 6 && StepFile(TEXT("07_steel_spear_grip.png")))
            {
                Tap(EKeys::V);
                if (!Equip(TEXT("t3_dwarf_sword")) || !Equip(TEXT("t3_lord_plate"))) { Stop(false, Error); return; }
                Step(RecipesDone + 7);
            }
            if (QAStep == RecipesDone + 7 && M4StepSeconds > .25f)
            {
                if (!Panel) { AtStation(EHideoutStation::ExpeditionBoard); return; }
                if (Panel->IsA<UDarkerExpeditionBoardWidget>()) Step(RecipesDone + 8);
            }
            if (QAStep == RecipesDone + 8 && M4StepSeconds > .75f)
            {
                Capture(TEXT("02_expedition_board_all4_unlocked.png"));
                Step(RecipesDone + 9);
            }
            if (QAStep == RecipesDone + 9 && StepFile(TEXT("02_expedition_board_all4_unlocked.png")))
                Stop(true, TEXT("22 recipes forged by Slate clicks, two real upgrades and all four equipped T3 modifiers"));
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
            // The expanded forge run leaves spare armor in the pack. Equip it before reserving loot space.
            for (const FName Gear : {FName(TEXT("t3_helm")), FName(TEXT("t2_greaves"))})
                if (Item(K::Backpack, Gear).IsValid() && !Move(K::Backpack, K::Equipment, Gear))
                { Stop(false, Error); return; }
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
        const bool bLootRetained = Algo::AllOf(TrollLoot, [&](FName Id)
            { return Item(K::Backpack, Id).IsValid() || Item(K::Pouch, Id).IsValid(); });
        if (!Corpse || Boss || !Corpse->Contents.Entries.IsEmpty() || !bLootRetained)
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
        if (QAStep == 1 && M4StepSeconds > .4f && Go(Mode->GetLoot()->GetActorLocation(), 110.f)
            && Mode->FindLoot(*QAPawn) == Mode->GetLoot())
        {
            Tap(EKeys::E);
            Step(2);
        }
        if (QAStep == 2 && M4StepSeconds > .3f)
        {
            if (!Panel) { Step(1); return; }
            if (!Move(K::Loot, K::Backpack, TEXT("reliquary_silver"))
                && !Move(K::Loot, K::Pouch, TEXT("reliquary_silver")))
            {
                Stop(false, FString::Printf(TEXT("Multistory opened the chest but could not store the silver reliquary: %s"), *Error));
                return;
            }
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
        // Reproduce the original M4 two-enemy fixture after the live roster has been captured.
        for (TActorIterator<AMonsterCharacter> It(GetWorld()); It; ++It)
        {
            if (*It == Boss || *It == Heavy) continue;
            if (auto* AI = It->GetController()) AI->SetActorTickEnabled(false);
            It->SetActorEnableCollision(false);
            It->SetActorTickEnabled(false);
            It->SetActorHiddenInGame(true);
        }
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
        const bool bGuard = bWindup && (!bBlocked || bHit) && QAPawn->Combat->CanBlock() && QAPawn->Combat->GetGuardPoise() > 0.f;
        Key(EKeys::RightMouseButton, bGuard);
        if (bInRange && !bGuard && !IsSwinging() && M4Frame % 9 == 0)
        {
            if (bHit && bBlocked && Boss->GetEvadedSlams() > 0)
            {
                const float Fraction = bM4BossCapture ? .65f : .22f;
                const float PlayerDamage = FMath::Max(1.f, QAPawn->Combat->GetEquipment().Damage);
                QAPawn->Combat->BeginDamageBuff(Fraction * Boss->Combat->GetMaxHP() / PlayerDamage, 8.f);
            }
            Tap(EKeys::LeftMouseButton);
        }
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
        const bool bLoot = Move(K::Loot, K::Backpack, TrollLoot[0])
            && Move(K::Loot, K::Backpack, TrollLoot[1])
            && Move(K::Loot, K::Backpack, TrollLoot[2])
            && Move(K::Loot, K::Pouch, TrollLoot[3])
            && Move(K::Loot, K::Pouch, TrollLoot[4]);
        Stop(bLoot && bM4BossCapture && Boss->GetBlockedSlams() > 0 && Boss->GetLandedSlams() > 0 && Boss->GetEvadedSlams() > 0,
            FString::Printf(TEXT("real Boss combat phase2=%d block=%d hit=%d evade=%d loot=%d; checkpoint before process restart %s"),
                bM4BossCapture, Boss->GetBlockedSlams(), Boss->GetLandedSlams(), Boss->GetEvadedSlams(), bLoot, *Error));
    }
}
#endif
