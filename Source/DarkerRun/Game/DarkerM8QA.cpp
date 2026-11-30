#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "Algo/Find.h"
#include "AssetCompilingManager.h"
#include "Blueprint/UserWidget.h"
#include "CombatAttributeComponent.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Extraction/DarkerSaveSlots.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/PlayerInput.h"
#include "Hideout/HideoutManagerActor.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Misc/CommandLine.h"
#include "Monsters/MonsterCharacter.h"
#include "UI/DarkerBattleHUDWidget.h"
#include "UI/DarkerBestiaryWidget.h"
#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerInventoryScreenWidget.h"
#include "UI/DarkerStationPanelWidget.h"
#include "UI/DarkerUIStyle.h"
#include "UnrealClient.h"

namespace
{
using K = EDarkerContainer;
const TCHAR* HudShot = TEXT("01_elden_hud_boss_status_skill.png");
const TCHAR* InventoryShot = TEXT("02_inventory_8slot_paperdoll.png");
const TCHAR* UpgradeShot = TEXT("03_forge_upgrade_infusion.png");
const TCHAR* BlueprintShot = TEXT("04_forge_remembrance.png");
const TCHAR* BoardShot = TEXT("05_expedition_board_v2.png");
const TCHAR* BestiaryShot = TEXT("06_bestiary_20_monsters.png");

bool ContainsText(const UWidget* Widget, const FString& Snippet, bool bExact = false)
{
    if (const auto* Text = Cast<UTextBlock>(Widget))
        return bExact ? Text->GetText().ToString() == Snippet : Text->GetText().ToString().Contains(Snippet);
    if (const auto* Panel = Cast<UPanelWidget>(Widget))
        for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
            if (ContainsText(Panel->GetChildAt(Index), Snippet, bExact))
                return true;
    return false;
}

UButton* FindButton(UWidget* Widget, const FString& Text)
{
    if (auto* Button = Cast<UButton>(Widget); Button && ContainsText(Button, Text, true))
        return Button;
    if (auto* Panel = Cast<UPanelWidget>(Widget))
        for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
            if (auto* Button = FindButton(Panel->GetChildAt(Index), Text))
                return Button;
    return nullptr;
}

void SlatePointer(APlayerController& PC, FVector2D Position, FKey Button, bool bDown)
{
    const auto Window = PC.GetWorld()->GetGameViewport()->GetWindow();
    auto& Slate = FSlateApplication::Get();
    const TSet<FKey> Held = bDown ? TSet<FKey>{Button} : TSet<FKey>{};
    const FPointerEvent Event(0, Position, Position, Held, Button, 0.f, FModifierKeysState());
    if (bDown)
        Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), Event);
    else
        Slate.ProcessMouseButtonUpEvent(Event);
}

void SlateMove(FVector2D Position, const TSet<FKey>& Held = {})
{
    auto& Slate = FSlateApplication::Get();
    Slate.ProcessMouseMoveEvent(FPointerEvent(0, Position, Slate.GetCursorPos(), Held, EKeys::Invalid, 0.f, FModifierKeysState()));
}

bool SlateClick(APlayerController& PC, UButton* Button)
{
    if (!Button || !Button->IsVisible() || !Button->GetIsEnabled()) return false;
    const FGeometry& Geometry = Button->GetCachedGeometry();
    if (Geometry.GetLocalSize().IsNearlyZero()) return false;
    const auto Pos = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
    SlateMove(Pos);
    SlatePointer(PC, Pos, EKeys::LeftMouseButton, true);
    SlatePointer(PC, Pos, EKeys::LeftMouseButton, false);
    return true;
}

const FDarkerGridEntry* FindItem(const FDarkerInventoryContainer& Container, FName Item)
{
    return Algo::FindBy(Container.Entries, Item, [](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId; });
}
}

void ADarkerPlayerController::TickM8QA(float Delta)
{
    auto* Hero = Cast<ADarkSwordCharacter>(GetPawn());
    auto* Game = GetGameInstance<UDarkerGameInstance>();
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (!Hero || !Game || !Mode || !GetWorld()->GetGameViewport()->GetWindow()) return;

    const double Now = FPlatformTime::Seconds();
    if (M8StepStarted == 0.) M8StepStarted = Now;
    QAElapsed += Delta;
    auto Stop = [&](bool bPassed, const FString& Reason)
    {
        UE_LOG(LogTemp, Display, TEXT("M8 QA %s %s: %s"), bM8Combat ? TEXT("combat") : TEXT("ui"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), *Reason);
        M8Output.Reset();
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    };
    auto Next = [&](int32 Step)
    {
        QAStep = Step;
        M8StepStarted = Now;
        UE_LOG(LogTemp, Display, TEXT("M8 QA step %d"), Step);
    };
    auto Check = [&](bool bPass, const TCHAR* Reason)
    {
        if (!bPass) Stop(false, Reason);
        return bPass;
    };
    auto Tap = [this](FKey Key)
    {
        InputKey(FInputKeyParams(Key, IE_Pressed, 1., false));
        InputKey(FInputKeyParams(Key, IE_Released, 0., false));
    };
    auto Escape = []
    {
        auto& Slate = FSlateApplication::Get();
        const FKeyEvent Event(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
        Slate.ProcessKeyDownEvent(Event);
        Slate.ProcessKeyUpEvent(Event);
    };
    auto Click = [&](const TCHAR* Name)
    {
        return Panel && SlateClick(*this, Cast<UButton>(Panel->GetWidgetFromName(FName(Name))));
    };
    auto Capture = [&](const TCHAR* File) { FScreenshotRequest::RequestScreenshot(M8Output / File, true, false); };
    auto Saved = [&](const TCHAR* File) { return FPaths::FileExists(M8Output / File); };
    auto AtStation = [&](EHideoutStation Wanted)
    {
        if (Panel) return;
        if (FindStation() == Wanted)
        {
            Tap(EKeys::E);
            return;
        }
        const FVector Target = Wanted == EHideoutStation::Forge ? FVector(180,0,0)
            : FVector(155, Wanted == EHideoutStation::Stash ? -204 : 204, 0);
        Hero->AddMovementInput((Target - Hero->GetActorLocation()).GetSafeNormal2D(), 1.f);
    };
    const double StepTimeout = bM8Combat && QAStep == 104 ? 120. : 55.;
    if (Now - M8StepStarted > StepTimeout)
    {
        Stop(false, FString::Printf(TEXT("step=%d timeout, pawn=%s, hp=%d, bossHit=%d, playerHit=%d"),
            QAStep, *Hero->GetActorLocation().ToString(), GetPlayerHealth(), bM8BossWasHit, bM8PlayerWasHit));
        return;
    }

    const auto CurrentWeapon = [&]() { return Game->GetInventory().Equipment.AtSlot(EDarkerEquipSlot::MainHand); };
    const auto Count = [&](FName Item) { return DarkerCrafting::CountMaterials(Game->GetInventory(), Item); };
    const auto VerifyUpgrade = [&](int32 Level)
    {
        auto* Button = Panel ? Cast<UButton>(Panel->GetWidgetFromName(TEXT("M8UpgradeCommit"))) : nullptr;
        const auto* Upgrade = DarkerCrafting::Upgrade(Level);
        if (!Button || !Upgrade || !ContainsText(Button, FString::Printf(TEXT("强化至 +%d"), Level), true))
            return false;
        const int32 Gold = Count(TEXT("currency_gold"));
        const int32 Stone = Count(Upgrade->Stone);
        const int32 Cost = DarkerCrafting::UpgradeGoldCost(*Upgrade, Game->GetProgress().UnlockedWhetblades.Contains(TEXT("whetblade_somber")));
        if (!SlateClick(*this, Button)) return false;
        const auto* Item = CurrentWeapon();
        return Check(Item && Item->Item.InstanceId == M8WeaponId && Item->Item.UpgradeLevel == Level
            && Count(TEXT("currency_gold")) == Gold - Cost && Count(Upgrade->Stone) == Stone - Upgrade->StoneCount,
            TEXT("Slate upgrade did not update the same weapon and pay the displayed rule"));
    };
    const auto VerifyInfusion = [&](EDarkerInfusion Infusion)
    {
        auto* Preview = Panel->GetWidgetFromName(TEXT("M8WeaponPreview"));
        auto* Button = FindButton(Preview, DarkerUI::InfusionName(Infusion));
        const int32 Gold = Count(TEXT("currency_gold"));
        const int32 Ore = Count(TEXT("mat_iron_ore"));
        if (!SlateClick(*this, Button)) return false;
        const auto* Item = CurrentWeapon();
        return Check(Item && Item->Item.InstanceId == M8WeaponId && Item->Item.Infusion == Infusion
            && Count(TEXT("currency_gold")) == Gold - DarkerCrafting::InfusionGoldCost
            && Count(TEXT("mat_iron_ore")) == Ore - DarkerCrafting::InfusionOreCost
            && ContainsText(Preview, DarkerUI::ItemTitle(Item->Item)),
            TEXT("Slate infusion, preview, or material deduction disagrees with inventory"));
    };

    if (QAStep == 0 && Game->GetCurrentMap() == EDarkerMap::Hideout)
    {
#if WITH_EDITOR
        FAssetCompilingManager::Get().FinishAllCompilation();
#endif
        FString Error;
        if (!Game->SeedM8QA(Error) || !CurrentWeapon()) { Stop(false, Error); return; }
        M8WeaponId = CurrentWeapon()->Item.InstanceId;
        Next(bM8Combat ? 100 : 50);
        return;
    }
    if (Now - M8StepStarted < .25 && QAStep < 104) return;

    if (bM8Combat)
    {
        if (Game->GetCurrentMap() == EDarkerMap::Hideout)
        {
            if (QAStep == 100 && !Panel) AtStation(EHideoutStation::ExpeditionBoard);
            else if (QAStep == 100 && Click(TEXT("VillageCard"))) Next(101);
            else if (QAStep == 101 && Click(TEXT("DepartButton"))) Next(102);
            return;
        }
        auto* Boss = Mode->GetMonster(TEXT("village_mordred"));
        if (!Boss) return;
        if (QAStep == 0 || QAStep == 102)
        {
#if WITH_EDITOR
            FAssetCompilingManager::Get().FinishAllCompilation();
#endif
            for (TActorIterator<AMonsterCharacter> It(GetWorld()); It; ++It)
            {
                if (*It == Boss) continue;
                if (auto* AI = It->GetController()) AI->SetActorTickEnabled(false);
                It->SetActorTickEnabled(false);
                It->SetActorEnableCollision(false);
                It->SetActorHiddenInGame(true);
            }
            M8BossStartHP = Boss->Combat->GetHP();
            Next(103);
        }

        const FVector Offset = Boss->GetActorLocation() - Hero->GetActorLocation();
        SetControlRotation((Offset + FVector(0,0,18)).Rotation());
        auto* PlayerCombat = Hero->Combat.Get();
        if (PlayerCombat->GetHP() <= 0.f) { Stop(false, TEXT("Live boss killed player before the HUD capture")); return; }
        if (QAStep == 103)
        {
            if (Offset.Size2D() > 115.) Hero->AddMovementInput(Offset.GetSafeNormal2D(), 1.f);
            else if (PlayerCombat->CanAct() && Mode->FindEngagedBoss(*Hero) == Boss)
            {
                Tap(EKeys::Q);
                Next(104);
            }
            return;
        }
        if (QAStep == 104)
        {
            const double Cooldown = GetSkillCooldownRemaining(PlayerCombat->GetEquipment().SkillId);
            const auto& Blood = PlayerCombat->GetStatus(ECombatStatus::Bleed);
            const auto& Frost = PlayerCombat->GetStatus(ECombatStatus::Frostbite);
            const auto* Fill = Cast<UProgressBar>(BattleHUD->GetWidgetFromName(TEXT("M8Health")));
            const auto* Trail = Cast<UProgressBar>(BattleHUD->GetWidgetFromName(TEXT("M8HealthTrail")));
            bM8BossWasHit |= Boss->Combat->GetHP() < M8BossStartHP;
            bM8PlayerWasHit |= PlayerCombat->GetHP() < PlayerCombat->GetMaxHP();
            const auto* BleedRow = BattleHUD->GetWidgetFromName(TEXT("M8Status_0"));
            const auto* FrostRow = BattleHUD->GetWidgetFromName(TEXT("M8Status_1"));
            const bool bStatus = ((Blood.Buildup > 1.f || Blood.ActiveRemaining > 0.f) && BleedRow && BleedRow->GetRenderOpacity() >= .75f)
                || ((Frost.Buildup > 1.f || Frost.ActiveRemaining > 0.f) && FrostRow && FrostRow->GetRenderOpacity() >= .75f);
            if (bM8BossWasHit && bM8PlayerWasHit && Fill && Trail && Trail->GetPercent() > Fill->GetPercent() + .005f
                && bStatus && Cooldown > .5 && M8VideoFrame >= 16)
            {
                Capture(HudShot);
                UE_LOG(LogTemp, Display, TEXT("M8 combat HP %.1f/%.1f trail %.3f boss %.1f/%.1f bleed %.1f frost %.1f Q %.2fs"),
                    PlayerCombat->GetHP(), PlayerCombat->GetMaxHP(), Trail->GetPercent(), Boss->Combat->GetHP(), M8BossStartHP,
                    Blood.Buildup, Frost.Buildup, Cooldown);
                Next(105);
                return;
            }
            if (PlayerCombat->GetHP() < PlayerCombat->GetMaxHP() * .40f)
                Tap(EKeys::Four);
            if (Offset.Size2D() > 115.)
                Hero->AddMovementInput(Offset.GetSafeNormal2D(), 1.f);
            else if (Cooldown <= 0. && PlayerCombat->CanAct())
                Tap(EKeys::Q);

            if (QAElapsed - M8LastFrame >= 1. / 15. && M8VideoFrame < 180)
            {
                M8LastFrame = QAElapsed;
                FScreenshotRequest::RequestScreenshot(M8Output / FString::Printf(TEXT("frames/frame_%05d.png"), M8VideoFrame++), true, false);
            }
            return;
        }
        if (QAStep == 105 && Saved(HudShot))
            Stop(true, TEXT("Real combat damage, status buildup, Q cooldown, Boss engagement and health trail"));
        return;
    }

    const auto* Main = CurrentWeapon();
    auto SelectStashItem = [&](FName Item)
    {
        const auto* Screen = Cast<UDarkerInventoryScreenWidget>(Panel);
        const auto* Grid = Screen ? Screen->GridWidget(K::Stash) : nullptr;
        if (!Grid || Grid->GetCachedGeometry().GetLocalSize().IsNearlyZero()) return false;
        const auto* Entry = FindItem(Game->GetInventory().Stash, Item);
        if (!Check(Entry != nullptr, TEXT("Missing stash item for the inspection action"))) return false;
        const auto Position = Screen->CellCenter(K::Stash, Entry->Cell);
        SlateMove(Position);
        SlatePointer(*this, Position, EKeys::LeftMouseButton, true);
        SlatePointer(*this, Position, EKeys::LeftMouseButton, false);
        return true;
    };
    auto UpgradeLocked = [this]()
    {
        const auto* Button = Cast<UButton>(Panel->GetWidgetFromName(TEXT("M8UpgradeCommit")));
        return Button && !Button->GetIsEnabled();
    };
    switch (QAStep)
    {
    case 50:
        if (!Panel) AtStation(EHideoutStation::Stash);
        else if (SelectStashItem(TEXT("whetblade_somber"))) Next(51);
        break;
    case 51:
        if (Click(TEXT("M8InspectSacrifice")))
        {
            if (Check(Game->GetProgress().UnlockedWhetblades.Contains(TEXT("whetblade_somber"))
                && Game->GetInventory().CountOwned(TEXT("whetblade_somber")) == 0,
                TEXT("Inventory Whetblade action did not consume and unlock"))) Next(52);
        }
        break;
    case 52:
        Escape();
        if (!Panel) Next(1);
        break;
    case 1:
        if (!Panel) AtStation(EHideoutStation::Forge);
        else if (Click(TEXT("M8UpgradeTab"))) Next(2);
        break;
    case 2:
        if (VerifyUpgrade(1)) Next(3);
        break;
    case 3:
        if (Check(UpgradeLocked(), TEXT("Lv1 should cap at +1"))) Escape();
        if (!M8Output.IsEmpty() && !Panel) Next(4);
        break;
    case 4:
        if (!Panel) AtStation(EHideoutStation::Forge);
        else if (Click(TEXT("M2Upgrade")))
        {
            if (Check(Game->GetSavedHideoutTier() == 2 && Game->GetInventory().Pouch.Dimensions == FIntPoint(2,3),
                TEXT("Tier 2 upgrade or 2x3 pouch did not commit"))) Next(5);
        }
        break;
    case 5:
        if (Click(TEXT("M8UpgradeTab"))) Next(6);
        break;
    case 6:
        if (VerifyUpgrade(2)) Next(7);
        break;
    case 7:
        if (VerifyUpgrade(3)) Next(8);
        break;
    case 8:
        if (Check(UpgradeLocked(), TEXT("Lv2 should cap at +3")) && Click(TEXT("M8SacrificeWhetblade")))
        {
            if (Check(Game->GetProgress().UnlockedWhetblades.Contains(TEXT("whetblade_iron")), TEXT("Iron Whetblade receipt missing")))
                Next(9);
        }
        break;
    case 9:
        if (VerifyInfusion(EDarkerInfusion::Heavy)) Next(10);
        break;
    case 10:
        if (VerifyInfusion(EDarkerInfusion::Keen)) Next(11);
        break;
    case 11:
        Escape();
        if (!Panel) Next(12);
        break;
    case 12:
        if (!Panel) AtStation(EHideoutStation::Forge);
        else if (Click(TEXT("M2Upgrade")))
        {
            if (Check(Game->GetSavedHideoutTier() == 3 && Game->GetInventory().Pouch.Dimensions == FIntPoint(3,3),
                TEXT("Tier 3 upgrade or 3x3 pouch did not commit"))) Next(13);
        }
        break;
    case 13:
        if (Click(TEXT("M8UpgradeTab"))) Next(14);
        break;
    case 14:
        if (Click(TEXT("M8SacrificeWhetblade"))) Next(15);
        break;
    case 15:
        if (VerifyInfusion(EDarkerInfusion::Blood)) Next(16);
        break;
    case 16:
        if (Click(TEXT("M8SacrificeWhetblade"))) Next(17);
        break;
    case 17:
        if (VerifyInfusion(EDarkerInfusion::Frost)) Next(19);
        break;
    case 19:
        if (Check(Game->GetProgress().UnlockedWhetblades.Num() == 4
            && ContainsText(Panel->GetWidgetFromName(TEXT("M8WeaponCosts")), TEXT("135"))
            && ContainsText(Panel->GetWidgetFromName(TEXT("M8WeaponPreview")), TEXT("寒冷 · ")),
            TEXT("Frost or discounted +4 cost absent from forge view")))
        {
            Capture(UpgradeShot);
            Next(20);
        }
        break;
    case 20:
        if (Saved(UpgradeShot) && VerifyUpgrade(4)) Next(21);
        break;
    case 21:
        if (VerifyUpgrade(5)) Next(22);
        break;
    case 22:
        if (Check(Main && Main->Item.UpgradeLevel == 5 && Main->Item.Infusion == EDarkerInfusion::Frost,
            TEXT("Max rank or Frost was lost")) && Click(TEXT("M8RemembranceTab"))) Next(23);
        break;
    case 23:
        if (Click(TEXT("M8SacrificeRemembrance")))
        {
            if (Check(Game->GetProgress().UnlockedBossBlueprints.Contains(TEXT("boss_tomb_greatsword"))
                && Game->GetInventory().CountOwned(TEXT("boss_tomb_greatsword")) == 1
                && Game->GetInventory().CountOwned(TEXT("rem_tomb_knight")) == 0, TEXT("Blueprint transaction mismatch"))) Next(24);
        }
        break;
    case 24:
        if (Check(ContainsText(Panel->GetWidgetFromName(TEXT("M8WeaponCosts")), TEXT("永久图纸")), TEXT("Missing unlocked blueprint state")))
        {
            Capture(BlueprintShot);
            Next(25);
        }
        break;
    case 25:
        if (Saved(BlueprintShot))
        {
            const auto Blueprint = DarkerCrafting::BossBlueprints()[0];
            const int32 Ore = Count(TEXT("mat_iron_ore"));
            const int32 Gold = Count(TEXT("currency_gold"));
            const int32 Stone = Count(Blueprint.Stone);
            if (Click(TEXT("M8RecastBossWeapon")) && Check(Game->GetInventory().CountOwned(Blueprint.Weapon) == 2
                && Count(Blueprint.Stone) == Stone - Blueprint.StoneCount && Count(TEXT("mat_iron_ore")) == Ore - Blueprint.Ore
                && Count(TEXT("currency_gold")) == Gold - Blueprint.Gold, TEXT("Recast cost or result mismatch"))) Next(26);
        }
        break;
    case 26:
        Escape();
        if (!Panel) Next(27);
        break;
    case 27:
        if (!Panel) AtStation(EHideoutStation::Stash);
        else if (const auto* Screen = Cast<UDarkerInventoryScreenWidget>(Panel))
        {
            const auto* Grid = Screen->GridWidget(K::Equipment);
            if (!Grid || Grid->GetCachedGeometry().GetLocalSize().IsNearlyZero()) break;
            const auto Cell = FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot::Head);
            const auto Pos = Screen->CellCenter(K::Equipment, Cell);
            SlateMove(Pos);
            SlatePointer(*this, Pos, EKeys::RightMouseButton, true);
            SlatePointer(*this, Pos, EKeys::RightMouseButton, false);
            if (Check(Game->GetInventory().Equipment.At(Cell) == nullptr, TEXT("Right-click did not unequip paperdoll head"))) Next(28);
        }
        break;
    case 28:
        if (const auto* Screen = Cast<UDarkerInventoryScreenWidget>(Panel))
        {
            const auto* Head = FindItem(Game->GetInventory().Stash, TEXT("t2_helm"));
            if (!Check(Head != nullptr, TEXT("Unequipped head did not move to stash"))) return;
            const auto From = Screen->CellCenter(K::Stash, Head->Cell);
            const auto To = Screen->CellCenter(K::Equipment, FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot::Head));
            const auto Id = Head->Item.InstanceId;
            SlateMove(From);
            SlatePointer(*this, From, EKeys::LeftMouseButton, true);
            SlateMove(To, {EKeys::LeftMouseButton});
            SlatePointer(*this, To, EKeys::LeftMouseButton, false);
            if (Check(Game->GetInventory().Equipment.Find(Id) != nullptr && Game->GetInventory().Equipment.Entries.Num() == 8,
                TEXT("Slate drag did not re-equip the same instance in the paperdoll"))) Next(29);
        }
        break;
    case 29:
        if (const auto* Screen = Cast<UDarkerInventoryScreenWidget>(Panel))
        {
            const auto Pos = Screen->CellCenter(K::Equipment, FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot::MainHand));
            SlateMove(Pos);
            SlatePointer(*this, Pos, EKeys::LeftMouseButton, true);
            SlatePointer(*this, Pos, EKeys::LeftMouseButton, false);
            Next(30);
        }
        break;
    case 30:
        if (!Check(ContainsText(Panel->GetWidgetFromName(TEXT("M8InspectInfo")),
            FString::Printf(TEXT("%.1f 秒"), DarkerCrafting::EquipmentBonuses(Game->GetInventory()).SkillCooldown)),
            TEXT("Inspection cooldown disagrees with equipped weapon and talismans"))) return;
        SlateMove({30,30});
        Capture(InventoryShot);
        Next(31);
        break;
    case 31:
        if (Saved(InventoryShot) && SelectStashItem(TEXT("rem_blood_prelate"))) Next(53);
        break;
    case 53:
        if (Click(TEXT("M8InspectSacrifice")))
        {
            if (Check(Game->GetProgress().UnlockedBossBlueprints.Contains(TEXT("boss_blood_scythe"))
                && Game->GetInventory().CountOwned(TEXT("rem_blood_prelate")) == 0,
                TEXT("Inventory Remembrance action did not consume and unlock"))) Next(54);
        }
        break;
    case 54:
        Escape();
        if (!Panel) Next(32);
        break;
    case 32:
        if (!Panel) AtStation(EHideoutStation::ExpeditionBoard);
        else if (Click(TEXT("DepthsCard"))) Next(33);
        break;
    case 33:
        Capture(BoardShot);
        Next(34);
        break;
    case 34:
        if (Saved(BoardShot) && Click(TEXT("M8OpenBestiary"))) Next(35);
        break;
    case 35: case 37: case 39: case 41:
        if (Check(Panel && Panel->IsA<UDarkerBestiaryWidget>(), TEXT("Expedition Board failed to open Bestiary")))
        {
            const int32 Map = (QAStep - 35) / 2 + 1;
            if (Click(*FString::Printf(TEXT("M8BestiaryMap_%d"), Map))) Next(QAStep + 1);
        }
        break;
    case 36: case 38: case 40: case 42:
        {
            auto* List = Cast<UPanelWidget>(Panel->GetWidgetFromName(TEXT("M8MonsterList")));
            auto* Dossier = Panel->GetWidgetFromName(TEXT("M8MonsterDossier"));
            const int32 Map = (QAStep - 36) / 2;
            const auto Ids = UMonsterDefinition::RegionalIds(DarkerRegions()[Map].Map);
            if (!Check(List && List->GetChildrenCount() == 5 && Ids.Num() == 5
                && ContainsText(Dossier, TEXT("二阶段")), TEXT("Bestiary regional entries or Boss phase missing"))) return;
            for (int32 Index = 0; Index < Ids.Num(); ++Index)
            {
                const auto* Def = UMonsterDefinition::CreateNative(this, Ids[Index], false);
                auto* Button = Cast<UButton>(List->GetChildAt(Index));
                if (!SlateClick(*this, Button) || !Check(ContainsText(Dossier, Def->DisplayName.ToString(), true)
                    && ContainsText(Dossier, TEXT("韧性破防阈值"), true) && ContainsText(Dossier, TEXT("战利品"), true),
                    TEXT("Bestiary dossier does not match the selected live definition"))) return;
            }
            Next(QAStep + 1);
            break;
        }
    case 43:
        if (Click(TEXT("M8BestiaryMap_1"))) Next(44);
        break;
    case 44:
        Capture(BestiaryShot);
        Next(45);
        break;
    case 45:
        if (Saved(BestiaryShot))
        {
            Escape();
            if (Check(!Panel && !bShowMouseCursor && !IsMoveInputIgnored() && !IsLookInputIgnored(),
                TEXT("Esc did not restore game input"))) Next(46);
        }
        break;
    case 46:
        if (!Panel) Tap(EKeys::B);
        else if (Check(Panel->IsA<UDarkerBestiaryWidget>(), TEXT("Hideout B key did not open Bestiary"))) Next(47);
        break;
    case 47:
        {
            Escape();
            FString Profile;
            FParse::Value(FCommandLine::Get(), TEXT("M8Profile="), Profile);
            const auto* Disk = FDarkerSaveSlots(FPaths::ProjectSavedDir() / TEXT("M8/Profiles") / Profile).ReadLatest();
            const auto* Item = Disk ? Disk->Inventory.Equipment.Find(M8WeaponId) : nullptr;
            Stop(!Panel && Disk && Item && Item->Item.UpgradeLevel == 5 && Item->Item.Infusion == EDarkerInfusion::Frost
                && Disk->UnlockedWhetblades.Num() == 4 && Disk->UnlockedBossBlueprints.Contains(TEXT("boss_tomb_greatsword"))
                && Disk->UnlockedBossBlueprints.Contains(TEXT("boss_blood_scythe"))
                && Disk->Inventory.CountOwned(TEXT("boss_tomb_greatsword")) == 2,
                TEXT("Slate inputs verified all tier caps, four infusions, costs, paperdoll, Bestiary and saved forge state"));
            break;
        }
    default:
        Stop(false, TEXT("Invalid M8 QA step"));
        break;
    }
}
#endif
