#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Core/DarkerSaveGame.h"
#include "DungeonDuel.h"
#include "Engine/GameViewportClient.h"
#include "Extraction/ExtractionZoneActor.h"
#include "Extraction/LootContainerActor.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Hideout/HideoutManagerActor.h"
#include "Misc/CommandLine.h"
#include "UI/DarkerStationPanelWidget.h"
#include "UI/DarkerInventoryScreenWidget.h"
#include "UI/DarkerRunSummaryWidget.h"
#include "UnrealClient.h"

namespace
{
using K = EDarkerContainer;
constexpr TCHAR LootShot[] = TEXT("01_dungeon_loot_overlay.png");
constexpr TCHAR BreakConfirmShot[] = TEXT("02_field_break_confirm.png");
constexpr TCHAR BreakResultShot[] = TEXT("02a_field_break_result.png");
constexpr TCHAR ExitShot[] = TEXT("03_extraction_progress.png");
constexpr TCHAR SuccessShot[] = TEXT("04_hideout_extract_summary.png");
constexpr TCHAR OpenedShot[] = TEXT("05_hideout_open_reliquary.png");
constexpr TCHAR DeathShot[] = TEXT("06_death_loss_summary.png");
constexpr TCHAR StarterShot[] = TEXT("07_hideout_after_death_and_starter.png");
constexpr TCHAR AfterLossShot[] = TEXT("07a_hideout_before_starter.png");
constexpr TCHAR UpgradeShot[] = TEXT("08_hideout_real_upgrade.png");
constexpr TCHAR ExpandedPouchShot[] = TEXT("09_expanded_pouch_tab.png");

FGuid ProtectedId;
TArray<FDarkerGridEntry> PreviousWarehouse;
int64 PreviousWarehouseVersion = 0;
int32 OriginalHealth = 0;
int64 GearClaimGeneration = 0;
FGuid ExitRunId;
bool bLeftExitCircle = false;
bool bQAHasFailed = false;

void FailM2(const TCHAR* Reason)
{
    bQAHasFailed = true;
    UE_LOG(LogTemp, Error, TEXT("M2 QA failed: %s"), Reason);
    FPlatformMisc::RequestExitWithStatus(false, 1);
}

bool Check(bool bPassed, const TCHAR* Name, const FString& Evidence = FString())
{
    if (!bPassed)
    {
        UE_LOG(LogTemp, Warning, TEXT("M2 assertion evidence %s %s"), Name, *Evidence);
        FailM2(Name);
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("M2 ASSERT %s %s"), Name, *Evidence);
    return true;
}

const FDarkerGridEntry* FindItem(const FDarkerInventoryContainer& Container, FName Id)
{
    return Container.Entries.FindByPredicate([Id](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId == Id; });
}

bool SameWarehouse(const FDarkerInventoryContainer& Current)
{
    if (PreviousWarehouse.Num() != Current.Entries.Num() || PreviousWarehouseVersion != Current.Version)
        return false;
    for (const auto& Entry : PreviousWarehouse)
    {
        const auto* Existing = Current.Find(Entry.Item.InstanceId);
        if (!Existing || Existing->Cell != Entry.Cell || Existing->bRotated != Entry.bRotated
            || Existing->Item.StackCount != Entry.Item.StackCount || !Existing->Item.CanStackWith(Entry.Item))
            return false;
    }
    return true;
}

void SlateKey(FKey Key)
{
    auto& Slate = FSlateApplication::Get();
    const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
    Slate.ProcessKeyDownEvent(Event);
    Slate.ProcessKeyUpEvent(Event);
}

void Pointer(APlayerController& Controller, FVector2D Position, FKey Button, bool bDown, bool bHeld = false)
{
    auto& Slate = FSlateApplication::Get();
    const TSet<FKey> Held = bDown || bHeld ? TSet<FKey>({Button}) : TSet<FKey>();
    Slate.ProcessMouseMoveEvent(FPointerEvent(0, Position, Slate.GetCursorPos(), Held, EKeys::Invalid, 0.f, FModifierKeysState()));
    if (bHeld)
        return;
    const FPointerEvent Event(0, Position, Position, Held, Button, 0.f, FModifierKeysState());
    if (bDown)
    {
        if (const auto Window = Controller.GetWorld()->GetGameViewport()->GetWindow())
            Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), Event);
    }
    else
        Slate.ProcessMouseButtonUpEvent(Event);
}

void Click(APlayerController& Controller, FVector2D Position, FKey Button)
{
    Pointer(Controller, Position, Button, true);
    Pointer(Controller, Position, Button, false);
}

FVector2D Center(const UWidget& Widget)
{
    const auto& Geometry = Widget.GetCachedGeometry();
    return Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
}

FVector2D CellCenter(const UDarkerInventoryScreenWidget& Widget, K Kind, FIntPoint Cell)
{
    return Widget.GridWidget(Kind)->GetCachedGeometry().LocalToAbsolute((FVector2D(Cell) + FVector2D(.5,.5)) * Widget.GetCellSize());
}

int32 CountReceipt(const TArray<FDarkerItemInstance>& Entries, FName ItemId)
{
    int32 Count = 0;
    for (const auto& Item : Entries)
        if (Item.ItemId == ItemId)
            Count += Item.StackCount;
    return Count;
}
}

void ADarkerPlayerController::TickM2QA(float DeltaSeconds)
{
    if (bQAHasFailed || bChangingMap)
        return;
    auto* PawnCharacter = Cast<ADarkSwordCharacter>(GetPawn());
    if (!PawnCharacter)
        return;
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    FString Phase;
    FString Output;
    FString Profile;
    if (!FParse::Value(FCommandLine::Get(), TEXT("M2Phase="), Phase)
        || !FParse::Value(FCommandLine::Get(), TEXT("M2Output="), Output)
        || !FParse::Value(FCommandLine::Get(), TEXT("M2Profile="), Profile))
    {
        FailM2(TEXT("QA startup parameters missing"));
        return;
    }
    const bool bDeath = Phase == TEXT("death");
    const bool bVillage = Phase == TEXT("village");
    const auto& Save = Instance->GetProgress();
    const auto& Items = Save.Inventory;
    const auto Map = Instance->GetCurrentMap();
    auto* Screen = Cast<UDarkerInventoryScreenWidget>(Panel);
    auto* Movement = PawnCharacter->GetCharacterMovement();
    const FVector Position = PawnCharacter->GetActorLocation();

    QAElapsed += DeltaSeconds;
    if (QAElapsed > 28.f)
    {
        UE_LOG(LogTemp, Error, TEXT("M2 QA timeout phase=%s map=%d step=%d position=%s hp=%d panel=%s"),
            *Phase, int32(Map), QAStep, *Position.ToString(), GetPlayerHealth(), *GetNameSafe(Panel));
        FailM2(TEXT("step timeout"));
        return;
    }
    const auto Next = [this]
    {
        ++QAStep;
        QAElapsed = 0.f;
    };
    const auto Tap = [this](FKey Key)
    {
        InputKey(FInputKeyParams(Key, IE_Pressed, 1.0, false));
        InputKey(FInputKeyParams(Key, IE_Released, 0.0, false));
    };
    const auto PressButton = [this](const TCHAR* Name, bool bAllowDisabled = false)
    {
        const auto* Button = Panel ? Cast<UButton>(Panel->GetWidgetFromName(FName(Name))) : nullptr;
        if (!Button || (!bAllowDisabled && !Button->GetIsEnabled()) || Button->GetCachedGeometry().GetLocalSize().IsNearlyZero())
            return false;
        Click(*this, Center(*Button), EKeys::LeftMouseButton);
        return true;
    };
    const auto PressItem = [&](K Container, FName ItemId, FKey Button)
    {
        const auto* Entry = FindItem(Items.Get(Container), ItemId);
        if (!Screen || !Screen->GridWidget(Container) || !Entry)
            return false;
        Click(*this, CellCenter(*Screen, Container, Entry->Cell), Button);
        return true;
    };
    const auto Capture = [&](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(Output / Name, true, false);
        UE_LOG(LogTemp, Display, TEXT("M2 QA capture %s"), Name);
    };
    const auto Saved = [&](const TCHAR* Name) { return IFileManager::Get().FileExists(*(Output / Name)); };
    const auto MoveTo = [PawnCharacter, Position](FVector Destination, float Tolerance)
    {
        const FVector Offset = Destination - Position;
        if (Offset.SizeSquared2D() <= FMath::Square(Tolerance))
            return true;
        PawnCharacter->AddMovementInput(Offset.GetSafeNormal2D(), 1.f);
        return false;
    };
    const auto AimAt = [this, Position](FVector Target)
    {
        SetControlRotation((Target - Position - FVector(0,0,59)).Rotation());
    };
    const auto ApproachStation = [&](EHideoutStation Station)
    {
        if (FindStation() == Station)
        {
            Tap(EKeys::E);
            return true;
        }
        const float Sign = Station == EHideoutStation::Stash ? -1.f : (Station == EHideoutStation::Forge ? 0.f : 1.f);
        float Side = Position.Y * Sign < 196.f ? Sign : 0.f;
        PawnCharacter->AddMovementInput(FVector(1, Side, 0).GetSafeNormal(), 1.f);
        return false;
    };

    const int32 PreviousRuns = bVillage ? 2 : (bDeath ? 1 : 0);
    if (Map == EDarkerMap::Hideout && !Save.LastReceipt.bPending && Save.SettledRunIds.Num() == PreviousRuns)
    {
        if (QAStep == 0 && QAElapsed > .7f && Movement->IsMovingOnGround())
        {
            UE_LOG(LogTemp, Display, TEXT("M2 QA phase=%s profile=%s"), *Phase, *Profile);
            if (bDeath)
            {
                const auto* Cup = FindItem(Items.Pouch, TEXT("treasure_silver_chalice"));
                const int64 Generation = Save.Generation;
                ExitRunId = Save.LastReceipt.RunId;
                FString Error;
                const bool bBlocked = !Instance->SettleRun(ExitRunId, EDarkerReturn::Victory, Error);
                if (!Check(bBlocked && Cup && Save.Generation == Generation && Save.SettledRunIds.Contains(ExitRunId.ToString())
                    && Save.Sigils == 2 && Save.Gold == 135 && Items.Stash.Count(TEXT("stone_2")) == 1,
                    TEXT("RunIdReplayIdempotent"),
                    FString::Printf(TEXT("runId=%s generation=%lld sigils=%d stone2=%d"),
                        *ExitRunId.ToString(), Generation, Save.Sigils, Items.Stash.Count(TEXT("stone_2")))))
                    return;
                ProtectedId = Cup->Item.InstanceId;
                PreviousWarehouse = Items.Stash.Entries;
                PreviousWarehouseVersion = Items.Stash.Version;
            }
            else if (bVillage)
            {
                const auto* Cup = FindItem(Items.Pouch, TEXT("treasure_silver_chalice"));
                if (!Cup)
                {
                    FailM2(TEXT("village phase could not reload protected silver cup"));
                    return;
                }
                ProtectedId = Cup->Item.InstanceId;
            }
            Next();
        }
        else if (QAStep == 1 && ApproachStation(EHideoutStation::ExpeditionBoard))
            Next();
        else if (QAStep == 2 && QAElapsed > .2f && PressButton(bVillage ? TEXT("VillageCard") : TEXT("DepthsCard")))
            Next();
        else if (QAStep == 3 && QAElapsed > .15f && PressButton(TEXT("DepartButton")))
            Next();
        return;
    }

    if (Map == EDarkerMap::DepthsBelow || Map == EDarkerMap::ChurchVillage)
    {
        const auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
        const auto* LootActor = Mode ? Mode->GetLoot() : nullptr;
        const auto* Exit = Mode ? Mode->GetExit() : nullptr;
        if (!LootActor || !Exit || !Save.ActiveRun.IsActive())
            return;

        if (QAStep == 0 && QAElapsed > .45f)
        {
            const FVector Ground = LootActor->GetActorLocation();
            AimAt(Ground + FVector(0,0,38));
            MoveTo(Ground, 170.f);
            if (LootActor->CanInteract(*PawnCharacter) && QAElapsed > .7f)
            {
                Tap(EKeys::E);
                if (Panel && Panel->IsA<UDarkerInventoryScreenWidget>())
                    Next();
            }
            return;
        }

        if (bVillage)
        {
            if (QAElapsed < .22f)
                return;
            switch (QAStep)
            {
            case 1:
                if (PressItem(K::Loot, TEXT("reliquary_silver"), EKeys::RightMouseButton)) Next();
                break;
            case 2:
                if (PressItem(K::Backpack, TEXT("reliquary_silver"), EKeys::LeftMouseButton)) Next();
                break;
            case 3:
                if (PressButton(TEXT("M2Reliquary"))) Next();
                break;
            case 4:
                if (PressButton(TEXT("M2Confirm"))) Next();
                break;
            case 5:
                if (!Check(Items.Backpack.Count(TEXT("currency_gold")) == 85
                    && Items.Backpack.Count(TEXT("mat_iron_ore")) == 3, TEXT("VillageSilverFieldBreak"), TEXT("ore=3 gold=85")))
                    return;
                SlateKey(EKeys::Escape);
                Next();
                break;
            case 6:
                AimAt(Exit->GetActorLocation());
                MoveTo(Exit->GetActorLocation(), 20.f);
                break;
            default:
                break;
            }
            return;
        }

        if (bDeath)
        {
            if (QAStep == 1 && QAElapsed > .25f && PressItem(K::Loot, TEXT("reliquary_iron"), EKeys::RightMouseButton))
                Next();
            else if (QAStep == 2 && QAElapsed > .2f)
            {
                if (!Check(Items.Backpack.Count(TEXT("reliquary_iron")) == 1 && Items.Equipment.Entries.Num() == 3,
                    TEXT("DeathRunLoadout")))
                    return;
                SlateKey(EKeys::Escape);
                if (GetDuel() && GetDuel()->GetEnemy())
                    AimAt(GetDuel()->GetEnemy()->GetActorLocation() + FVector(0,0,43));
                Next();
            }
            else if (QAStep == 3 && GetDuel() && GetDuel()->IsEnemyAlive())
            {
                const FVector Enemy = GetDuel()->GetEnemy()->GetActorLocation();
                AimAt(Enemy + FVector(0,0,45));
                MoveTo(Enemy, 121.f);
            }
            return;
        }

        if (QAElapsed < .16f)
            return;
        switch (QAStep)
        {
        case 1:
            if (!Screen)
                return;
            {
                const auto* Grid = Screen->GridWidget(K::Loot);
                const auto& Geometry = Grid->GetCachedGeometry();
                const double PixelWidth = FVector2D::Distance(Geometry.LocalToAbsolute(FVector2D::ZeroVector),
                    Geometry.LocalToAbsolute(FVector2D(Screen->GetCellSize(),0)));
                bool bIcons = true;
                for (const auto& Entry : Items.Loot.Entries)
                    bIcons &= DarkerItems::Find(Entry.Item.ItemId)->Icon.LoadSynchronous() != nullptr;
                if (!Check(FMath::IsNearlyEqual(PixelWidth, 48., .1) && bIcons && Items.Loot.Entries.Num() == 4,
                    TEXT("LootGridAndIcons"), FString::Printf(TEXT("cellWidth=%.2f icons=%d"), PixelWidth, bIcons)))
                    return;
                Capture(LootShot);
                Next();
            }
            break;
        case 2:
            if (Saved(LootShot) && Screen)
            {
                const auto* Cup = FindItem(Items.Loot, TEXT("treasure_silver_chalice"));
                if (!Cup)
                {
                    FailM2(TEXT("silver cup missing from box"));
                    return;
                }
                ProtectedId = Cup->Item.InstanceId;
                const auto Source = CellCenter(*Screen, K::Loot, Cup->Cell);
                const auto Target = CellCenter(*Screen, K::Pouch, FIntPoint::ZeroValue);
                Pointer(*this, Source, EKeys::LeftMouseButton, true);
                Pointer(*this, Target, EKeys::LeftMouseButton, true, true);
                SlateKey(EKeys::R);
                Next();
            }
            break;
        case 3:
            if (Screen)
            {
                Pointer(*this, CellCenter(*Screen, K::Pouch, FIntPoint::ZeroValue), EKeys::LeftMouseButton, false);
                const auto* Cup = Instance->GetInventory().Pouch.Find(ProtectedId);
                if (!Check(Cup && Cup->bRotated, TEXT("SlateDragRotatePouch"), FString::Printf(TEXT("guid=%s"), *ProtectedId.ToString())))
                    return;
                Next();
            }
            break;
        case 4:
            if (PressItem(K::Loot, TEXT("reliquary_silver"), EKeys::RightMouseButton)) Next();
            break;
        case 5:
            if (PressItem(K::Loot, TEXT("reliquary_iron"), EKeys::RightMouseButton)) Next();
            break;
        case 6:
            if (PressItem(K::Loot, TEXT("cons_bandage"), EKeys::RightMouseButton)) Next();
            break;
        case 7:
            if (PressItem(K::Backpack, TEXT("reliquary_iron"), EKeys::LeftMouseButton)) Next();
            break;
        case 8:
            if (PressButton(TEXT("M2Reliquary"))) Next();
            break;
        case 9:
            Capture(BreakConfirmShot);
            Next();
            break;
        case 10:
            if (Saved(BreakConfirmShot) && PressButton(TEXT("M2Confirm"))) Next();
            break;
        case 11:
            {
                const float Speed = Movement->MaxWalkSpeed;
                if (!Check(Items.Backpack.Count(TEXT("mat_iron_ore")) == 2 && Items.Backpack.Count(TEXT("currency_gold")) == 35
                    && Items.CountOwned(TEXT("sigil_hearth")) == 0 && Items.CountOwned(TEXT("sigil_ward")) == 0
                    && Items.Backpack.Count(TEXT("reliquary_silver")) == 1 && Items.Backpack.Count(TEXT("reliquary_iron")) == 0,
                    TEXT("FieldBreakQuantities"), TEXT("ore=2 gold=35 sigils=0 intactSilver=1"))
                    || !Check(Items.CarriedWeight() >= 14.f && Items.CarriedWeight() <= 24.f
                        && Items.MovementMultiplier() == 1.f && Items.DodgeMultiplier() == 1.f && FMath::IsNearlyEqual(Speed, 200.f, .05f),
                        TEXT("LiveWeightSlowdown"), FString::Printf(TEXT("kg=%.2f dodge=%.2f cmPerSecond=%.2f"),
                            Items.CarriedWeight(), Items.DodgeMultiplier(), Speed)))
                    return;
                Capture(BreakResultShot);
                Next();
            }
            break;
        case 12:
            if (Saved(BreakResultShot))
            {
                SlateKey(EKeys::Escape);
                Next();
            }
            break;
        case 13:
            if (const auto* Battle = GetDuel(); Battle && Battle->GetEnemy())
            {
                AimAt(Battle->GetEnemy()->GetActorLocation() + FVector(0,0,50));
                if (GetPlayerHealth() == 100)
                    MoveTo(Battle->GetEnemy()->GetActorLocation(), 122.f);
                else
                {
                    OriginalHealth = GetPlayerHealth();
                    Tap(EKeys::Four);
                    Next();
                }
            }
            break;
        case 14:
            if (!Check(GetPlayerHealth() == FMath::Min(100, OriginalHealth + 30)
                && Items.Backpack.Count(TEXT("cons_bandage")) == 0, TEXT("BandageHealing"),
                FString::Printf(TEXT("before=%d after=%d"), OriginalHealth, GetPlayerHealth())))
                return;
            Next();
            break;
        case 15:
            {
                const auto* Battle = GetDuel();
                if (Battle && Battle->GetEnemy())
                    AimAt(Battle->GetEnemy()->GetActorLocation() + FVector(0,0,55));
                MoveTo(Exit->GetActorLocation(), 32.f);
                if (GetExtractionProgress() > .14f)
                    Next();
            }
            break;
        case 16:
            MoveTo(Exit->GetActorLocation() + (Position - Exit->GetActorLocation()).GetSafeNormal2D() * 170.f, 25.f);
            if (GetExtractionProgress() == 0.f)
            {
                bLeftExitCircle = true;
                Next();
            }
            break;
        case 17:
            MoveTo(Exit->GetActorLocation(), 20.f);
            if (GetExtractionProgress() > .33f)
            {
                AimAt(Exit->GetActorTransform().TransformPosition(FVector(0,-133,74)));
                Next();
            }
            break;
        case 18:
            if (QAElapsed > .35f)
            {
                AimAt(Exit->GetActorTransform().TransformPosition(FVector(0,-133,74)));
                if (!Check(bLeftExitCircle && GetPlayerHealth() > 0, TEXT("ExitCountdownCancelAndResume")))
                    return;
                Capture(ExitShot);
                Next();
            }
            break;
        default:
            break;
        }
        return;
    }

    if (Map != EDarkerMap::Hideout || !Save.LastReceipt.RunId.IsValid())
        return;
    const auto& Receipt = Save.LastReceipt;
    if (QAElapsed < .25f)
        return;
    if (bVillage)
    {
        switch (QAStep)
        {
        case 0:
            if (!Check(Receipt.Result == EDarkerReturn::Victory && Save.SettledRunIds.Num() == 3 && Save.Gold == 220
                && Save.Sigils == 2 && Items.Pouch.Find(ProtectedId), TEXT("VillageLootAndExtraction"),
                FString::Printf(TEXT("runId=%s gold=%d"), *Receipt.RunId.ToString(), Save.Gold)))
                return;
            if (PressButton(TEXT("M2SummaryConfirm"))) Next();
            break;
        case 1:
            if (ApproachStation(EHideoutStation::Forge)) Next();
            break;
        case 2:
            if (PressButton(TEXT("M2Upgrade"))) Next();
            break;
        case 3:
            if (!Check(Instance->GetHideoutTier() == 2 && Save.HideoutTier == 2 && Items.Pouch.Dimensions == FIntPoint(2,3)
                && Save.Gold == 20 && Save.Sigils == 0 && Items.Pouch.Find(ProtectedId),
                TEXT("RealHideoutUpgrade"), TEXT("tier=2 pouchWidth=2 pouchHeight=3 goldSpent=200 sigilsSpent=2")))
                return;
            Capture(UpgradeShot);
            Next();
            break;
        case 4:
            if (Saved(UpgradeShot))
            {
                SlateKey(EKeys::Escape);
                Next();
            }
            break;
        case 5:
            Tap(EKeys::Tab);
            Next();
            break;
        case 6:
            if (!Screen || !Screen->GridWidget(K::Pouch))
                return;
            Capture(ExpandedPouchShot);
            Next();
            break;
        case 7:
            if (Saved(ExpandedPouchShot))
                FPlatformMisc::RequestExit(false);
            break;
        default:
            break;
        }
        return;
    }
    switch (QAStep)
    {
    case 0:
        if (Panel && Panel->IsA<UDarkerRunSummaryWidget>())
        {
            if (bDeath)
            {
                if (!Check(Receipt.Result == EDarkerReturn::Defeat && Save.SettledRunIds.Num() == 2
                    && Items.Equipment.Entries.IsEmpty() && Items.Backpack.Entries.IsEmpty()
                    && CountReceipt(Receipt.Lost, TEXT("t1_iron_sword")) == 1
                    && CountReceipt(Receipt.Lost, TEXT("t1_round_shield")) == 1
                    && CountReceipt(Receipt.Lost, TEXT("reliquary_iron")) == 1
                    && CountReceipt(Receipt.Protected, TEXT("treasure_silver_chalice")) == 1
                    && Receipt.Protected[0].InstanceId == ProtectedId && Items.Pouch.Find(ProtectedId)
                    && SameWarehouse(Items.Stash), TEXT("DeathPreservedPouchGuidAndWarehouse"),
                    FString::Printf(TEXT("runId=%s pouchGuid=%s"), *Receipt.RunId.ToString(), *ProtectedId.ToString())))
                    return;
                Capture(DeathShot);
            }
            else
            {
                if (!Check(Receipt.Result == EDarkerReturn::Victory && Save.SettledRunIds.Num() == 1
                    && Save.SettledRunIds.Contains(Receipt.RunId.ToString()) && Receipt.SealedCount == 1
                    && Items.Stash.Count(TEXT("reliquary_silver")) == 1 && Items.Stash.Count(TEXT("mat_iron_ore")) == 2
                    && Items.Stash.Count(TEXT("currency_gold")) == 135 && Items.Backpack.Entries.IsEmpty()
                    && Items.Equipment.Entries.Num() == 3 && Items.Pouch.Find(ProtectedId),
                    TEXT("ExtractionCommitted"), FString::Printf(TEXT("runId=%s pouchGuid=%s generation=%lld"),
                        *Receipt.RunId.ToString(), *ProtectedId.ToString(), Save.Generation)))
                    return;
                Capture(SuccessShot);
            }
            Next();
        }
        break;
    case 1:
        if (Saved(bDeath ? DeathShot : SuccessShot) && PressButton(TEXT("M2SummaryConfirm"))) Next();
        break;
    case 2:
        if (!Panel && ApproachStation(EHideoutStation::Stash)) Next();
        break;
    case 3:
        if (Screen)
        {
            if (bDeath)
            {
                const auto* Warehouse = CastChecked<UCanvasPanel>(Screen->GridWidget(K::Stash));
                const auto& First = Warehouse->GetChildAt(0)->GetCachedGeometry();
                const auto& Last = Warehouse->GetChildAt(99)->GetCachedGeometry();
                const auto PixelSize = Last.LocalToAbsolute(Last.GetLocalSize()) - First.LocalToAbsolute(FVector2D::ZeroVector);
                if (!Check(FVector2D::Distance(PixelSize, FVector2D(480,480)) < .5,
                    TEXT("FullWarehouseGrid"), FString::Printf(TEXT("width=%.1f height=%.1f"), PixelSize.X, PixelSize.Y)))
                    return;
                Capture(AfterLossShot);
                Next();
            }
            else if (PressItem(K::Stash, TEXT("reliquary_silver"), EKeys::LeftMouseButton)) Next();
        }
        break;
    case 4:
        if (bDeath)
        {
            if (Saved(AfterLossShot))
            {
                GearClaimGeneration = Save.Generation;
                if (PressButton(TEXT("M2Starter")))
                {
                    PressButton(TEXT("M2Starter"), true);
                    Next();
                }
            }
        }
        else if (PressButton(TEXT("M2Reliquary"))) Next();
        break;
    case 5:
        if (bDeath)
        {
            FString Error;
            const bool bRejected = !Instance->ClaimStarter(Error);
            if (!Check(bRejected && Save.Generation == GearClaimGeneration + 1
                && Items.Equipment.Count(TEXT("t1_iron_sword")) == 1 && Items.Equipment.Count(TEXT("t1_round_shield")) == 1
                && Items.CountOwned(TEXT("t1_iron_sword")) == 1 && Items.CountOwned(TEXT("t1_round_shield")) == 1
                && Items.Pouch.Find(ProtectedId) && SameWarehouse(Items.Stash) && PawnCharacter->HasMainHand() && PawnCharacter->HasOffHand(),
                TEXT("StarterDoubleClickOnce"), FString::Printf(TEXT("sword=1 shield=1 generation=%lld"), Save.Generation)))
                return;
            Capture(StarterShot);
            Next();
        }
        else if (PressButton(TEXT("M2Confirm"))) Next();
        break;
    case 6:
        if (bDeath)
        {
            if (Saved(StarterShot))
                FPlatformMisc::RequestExit(false);
        }
        else
        {
            const int32 RareTalismans = Items.Stash.Entries.FilterByPredicate([](const FDarkerGridEntry& Entry)
            {
                const auto* Definition = DarkerItems::Find(Entry.Item.ItemId);
                return Definition->Category == EDarkerItemCategory::Talisman && Definition->Rarity == EDarkerItemRarity::Rare;
            }).Num();
            if (!Check(Items.Stash.Count(TEXT("sigil_hearth")) == 1 && Items.Stash.Count(TEXT("sigil_ward")) == 1
                && Items.Stash.Count(TEXT("stone_2")) == 1 && RareTalismans == 1 && Items.Stash.Count(TEXT("reliquary_silver")) == 0
                && Items.Pouch.Count(TEXT("treasure_silver_chalice")) == 1,
                TEXT("HideoutOpenQuantities"), TEXT("hearth=1 ward=1 stone2=1 rareTalisman=1 sealedRemaining=0")))
                return;
            Capture(OpenedShot);
            Next();
        }
        break;
    case 7:
        if (Saved(OpenedShot))
            FPlatformMisc::RequestExit(false);
        break;
    }
}
#endif
