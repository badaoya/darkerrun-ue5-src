#include "Game/DarkerPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DungeonDuel.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerStationPanelWidget.h"
#include "UnrealClient.h"

namespace
{
int32 HideoutVisits = 0;
FVector OriginalStart;
float OriginalYaw = 0.f;
bool bSawDungeon = false;
bool bSawVillage = false;

constexpr TCHAR TierOne[] = TEXT("01_hideout_lv1.png");
constexpr TCHAR TierTwo[] = TEXT("02_hideout_lv2.png");
constexpr TCHAR TierThree[] = TEXT("03_hideout_lv3.png");
constexpr TCHAR Board[] = TEXT("04_expedition_board.png");
constexpr TCHAR Dungeon[] = TEXT("05_dungeon_umg.png");
constexpr TCHAR Village[] = TEXT("06_village_expedition.png");
constexpr TCHAR DungeonPreview[] = TEXT("source_depths.png");
constexpr TCHAR VillagePreview[] = TEXT("source_village.png");
constexpr TCHAR StashPanel[] = TEXT("stash_panel.png");
constexpr const TCHAR* SweepShots[] = {TEXT("room_right.png"), TEXT("room_rear.png"), TEXT("room_left.png")};

void Fail(const TCHAR* Reason)
{
    UE_LOG(LogTemp, Error, TEXT("M1 QA failure: %s"), Reason);
    FPlatformMisc::RequestExitWithStatus(false, 1);
}

bool PointAt(APlayerController& PC, UButton* Button, bool bClick)
{
    if (!Button || !Button->GetIsEnabled())
        return false;
    const FGeometry& Geometry = Button->GetCachedGeometry();
    if (Geometry.GetLocalSize().IsNearlyZero())
        return false;

    auto& Slate = FSlateApplication::Get();
    const FVector2D Position = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
    const FModifierKeysState Modifiers;
    const TSet<FKey> NoButtons;
    const TSet<FKey> LeftButton = {EKeys::LeftMouseButton};
    Slate.ProcessMouseMoveEvent(FPointerEvent(0, Position, Slate.GetCursorPos(), NoButtons, EKeys::Invalid, 0.f, Modifiers));
    if (!bClick)
        return Button->IsHovered();

    const auto Window = PC.GetWorld()->GetGameViewport()->GetWindow();
    if (!Window)
        return false;
    Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),
        FPointerEvent(0, Position, Position, LeftButton, EKeys::LeftMouseButton, 0.f, Modifiers));
    Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, Position, Position, NoButtons, EKeys::LeftMouseButton, 0.f, Modifiers));
    return true;
}
}

void ADarkerPlayerController::TickM1QA(float DeltaSeconds)
{
    auto* PawnCharacter = Cast<ADarkSwordCharacter>(GetPawn());
    if (!PawnCharacter || !PawnCharacter->GetCharacterMovement())
        return;

    FString Output;
    if (!FParse::Value(FCommandLine::Get(), TEXT("M1Output="), Output))
    {
        Fail(TEXT("missing M1Output"));
        return;
    }

    const auto* Instance = GetGameInstance<UDarkerGameInstance>();
    const bool bCapturePreviews = FParse::Param(FCommandLine::Get(), TEXT("M1PreviewSources"));
    QAElapsed += DeltaSeconds;
    const FVector Position = PawnCharacter->GetActorLocation();
    const auto* Movement = PawnCharacter->GetCharacterMovement();
    auto Next = [this]()
    {
        ++QAStep;
        QAElapsed = 0.f;
    };
    auto Key = [this](const FKey& Input, bool bDown)
    {
        InputKey(FInputKeyParams(Input, bDown ? IE_Pressed : IE_Released, bDown ? 1. : 0., false));
    };
    auto Tap = [&Key](const FKey& Input)
    {
        Key(Input, true);
        Key(Input, false);
    };
    auto Capture = [&Output](const TCHAR* Name, bool bUI = true)
    {
        FScreenshotRequest::RequestScreenshot(Output / Name, bUI, false);
        UE_LOG(LogTemp, Display, TEXT("M1 QA capture %s"), Name);
    };
    auto Saved = [&Output](const TCHAR* Name) { return IFileManager::Get().FileExists(*(Output / Name)); };
    auto BeginPreview = [&](const TCHAR* RequiredShot, const TCHAR* PreviewShot)
    {
        if (!Saved(RequiredShot))
            return;
        if (bCapturePreviews)
        {
            PawnCharacter->SetEquipmentStowed(true);
            Capture(PreviewShot, false);
        }
        Next();
    };
    auto EndPreview = [&](const TCHAR* PreviewShot)
    {
        const bool bReady = !bCapturePreviews || Saved(PreviewShot);
        if (bReady)
            PawnCharacter->SetEquipmentStowed(false);
        return bReady;
    };
    auto Mouse = [this](const TCHAR* Name, bool bClick = true)
    {
        return Panel && PointAt(*this, Cast<UButton>(Panel->GetWidgetFromName(FName(Name))), bClick);
    };
    auto Escape = []()
    {
        FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
    };

    if (QAElapsed > 38.f)
    {
        UE_LOG(LogTemp, Error, TEXT("M1 QA timed out map=%s visit=%d step=%d position=%s panel=%s ground=%d"),
            *GetWorld()->GetPackage()->GetName(), HideoutVisits, QAStep, *Position.ToString(),
            *GetNameSafe(Panel), Movement->IsMovingOnGround());
        Fail(TEXT("route step timeout"));
        return;
    }

    if (Instance->GetCurrentMap() == EDarkerMap::DepthsBelow)
    {
        const auto* Battle = GetDuel();
        switch (QAStep)
        {
        case 0:
            if (QAElapsed > 3.2f && Battle && Battle->IsEnemyAlive())
            {
                bSawDungeon = true;
                Capture(Dungeon);
                Next();
            }
            break;
        case 1:
            BeginPreview(Dungeon, DungeonPreview);
            break;
        case 2:
            if (EndPreview(DungeonPreview) && Battle && Battle->GetPhase() == EDuelPhase::Lost)
            {
                UE_LOG(LogTemp, Display, TEXT("M1 QA live duel defeat"));
                Tap(EKeys::E);
                Next();
            }
            break;
        default: break;
        }
        return;
    }

    if (Instance->GetCurrentMap() == EDarkerMap::ChurchVillage)
    {
        switch (QAStep)
        {
        case 0:
            if (QAElapsed > 5.f && Movement->IsMovingOnGround() && Position.Z > -12600)
            {
                bSawVillage = true;
                UE_LOG(LogTemp, Display, TEXT("M1 QA village outdoors grounded %s"), *Position.ToString());
                Capture(Village);
                Next();
            }
            break;
        case 1:
            BeginPreview(Village, VillagePreview);
            break;
        case 2:
            if (EndPreview(VillagePreview))
            {
                Tap(EKeys::E);
                Next();
            }
            break;
        default: break;
        }
        return;
    }

    if (Instance->GetCurrentMap() != EDarkerMap::Hideout)
    {
        Fail(TEXT("unknown map"));
        return;
    }

    if (QAStep == 0 && QAElapsed > 3.f && Movement->IsMovingOnGround())
    {
        ++HideoutVisits;
        if (HideoutVisits == 1)
        {
            OriginalStart = Position;
            Capture(TierOne);
        }
        if (Instance->GetHideoutTier() != Instance->GetSavedHideoutTier() ||
            (HideoutVisits == 2 && Instance->GetReturnResult() != EDarkerReturn::Defeat))
        {
            Fail(TEXT("unexpected save tier or expedition result after map load"));
            return;
        }
        Next();
    }

    if (HideoutVisits == 1 && QAStep < 14)
    {
        switch (QAStep)
        {
        case 1:
            if (Saved(TierOne)) { Key(EKeys::W, true); Next(); }
            break;
        case 2:
        case 8:
            if (!Panel && GetInteractionPrompt().Contains(TEXT("打造台")))
            {
                Key(EKeys::W, false);
                Tap(EKeys::E);
            }
            if (Panel && Panel->IsA<UDarkerStationPanelWidget>()) Next();
            break;
        case 3:
        case 9:
            if (QAElapsed > .35f)
            {
                const bool bTwo = QAStep == 3;
                if (!Mouse(bTwo ? TEXT("PreviewTierTwo") : TEXT("PreviewTierThree"))
                    || Instance->GetHideoutTier() != (bTwo ? 2 : 3) || Instance->GetSavedHideoutTier() != 1)
                {
                    Fail(TEXT("preview button did not change the transient tier"));
                    return;
                }
                Escape();
                if (Panel || bShowMouseCursor || IsMoveInputIgnored() || IsLookInputIgnored())
                {
                    Fail(TEXT("Escape did not restore controls"));
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("M1 QA preview %d, persisted tier 1, Escape restored input"), bTwo ? 2 : 3);
                Next();
            }
            break;
        case 4:
        case 10:
            Key(EKeys::S, true);
            Next();
            break;
        case 5:
        case 11:
            if (Position.X <= OriginalStart.X + 12.f)
            {
                Key(EKeys::S, false);
                Next();
            }
            break;
        case 6:
        case 12:
            if (QAElapsed > 2.f)
            {
                if (FVector::Dist2D(Position, OriginalStart) > 22.f)
                {
                    Fail(TEXT("tier camera did not return to the original spawn position"));
                    return;
                }
                Capture(QAStep == 6 ? TierTwo : TierThree);
                Next();
            }
            break;
        case 7:
            if (Saved(TierTwo)) { Key(EKeys::W, true); Next(); }
            break;
        case 13:
            if (Saved(TierThree)) Next();
            break;
        }
        return;
    }

    if (HideoutVisits == 3)
    {
        if (!bSawDungeon || !bSawVillage)
        {
            Fail(TEXT("return before both destinations were visited"));
            return;
        }
        if (QAStep == 1)
        {
            OriginalStart = Position;
            OriginalYaw = GetControlRotation().Yaw;
            SetControlRotation(FRotator(0, OriginalYaw, 0));
            FInputKeyParams Axis;
            Axis.Key = EKeys::MouseX;
            Axis.Event = IE_Axis;
            Axis.NumSamples = 1;
            Axis.DeltaTime = DeltaSeconds;
            Axis.Delta = FVector(15, 0, 0);
            InputKey(Axis);
            Key(EKeys::W, true);
            Next();
        }
        else if (QAStep == 2 && QAElapsed > .75f)
        {
            Key(EKeys::W, false);
            const float YawDelta = FMath::Abs(FRotator::NormalizeAxis(GetControlRotation().Yaw - OriginalYaw));
            if (bShowMouseCursor || IsMoveInputIgnored() || IsLookInputIgnored()
                || FVector::Dist2D(OriginalStart, Position) < 45.f
                || YawDelta < 2.f)
            {
                Fail(TEXT("movement or mouse look did not resume after village return"));
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("M1 QA return controls moved %.1f cm, yaw %.1f -> %.1f (delta %.1f)"),
                FVector::Dist2D(OriginalStart, Position), OriginalYaw, GetControlRotation().Yaw, YawDelta);
            Next();
        }
        else if (QAStep >= 3)
        {
            const int32 Index = QAStep - 3;
            if (Index > 0 && !Saved(SweepShots[Index - 1]))
                return;
            if (Index == UE_ARRAY_COUNT(SweepShots))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            // Render the other three room elevations for the light-leak inspection.
            SetControlRotation(FRotator(0, 90.f * (Index + 1), 0));
            if (QAElapsed > .9f)
            {
                Capture(SweepShots[Index]);
                Next();
            }
        }
        return;
    }

    if (HideoutVisits == 2 && QAStep < 5)
    {
        switch (QAStep)
        {
        case 1:
            Key(EKeys::W, true);
            Key(EKeys::A, true);
            Next();
            break;
        case 2:
            if (Position.Y <= -202.f) Key(EKeys::A, false);
            if (GetInteractionPrompt().Contains(TEXT("永久仓箱")))
            {
                Key(EKeys::W, false);
                Key(EKeys::A, false);
                Tap(EKeys::E);
                Next();
            }
            break;
        case 3:
            if (QAElapsed > .5f && Panel && Panel->IsA<UDarkerStationPanelWidget>())
            {
                Capture(StashPanel);
                Next();
            }
            break;
        case 4:
            if (Saved(StashPanel))
            {
                Escape();
                if (Panel || bShowMouseCursor || IsMoveInputIgnored() || IsLookInputIgnored())
                {
                    Fail(TEXT("stash panel did not restore input"));
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("M1 QA opened permanent stash and restored input"));
                Next();
            }
            break;
        }
        return;
    }

    const int32 StartStep = HideoutVisits == 1 ? 14 : 5;
    switch (QAStep - StartStep)
    {
    case 0:
        if (HideoutVisits == 1) Key(EKeys::W, true);
        Key(EKeys::D, true);
        Next();
        break;
    case 1:
        if (Position.Y >= 202.f)
        {
            Key(EKeys::D, false);
            if (HideoutVisits == 2) Key(EKeys::W, true);
        }
        if (GetInteractionPrompt().Contains(TEXT("出击板")))
        {
            Key(EKeys::W, false);
            Key(EKeys::D, false);
            Tap(EKeys::E);
            Next();
        }
        break;
    case 2:
        if (QAElapsed > .6f)
        {
            const TCHAR* Card = HideoutVisits == 1 ? TEXT("DepthsCard") : TEXT("VillageCard");
            if (!Panel || !Panel->IsA<UDarkerExpeditionBoardWidget>() || !Mouse(Card, false))
            {
                Fail(TEXT("board card was not hovered by Slate pointer"));
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("M1 QA Slate pointer hover %s"), Card);
            if (!Mouse(Card))
            {
                Fail(TEXT("board card did not receive Slate pointer click"));
                return;
            }
            Next();
        }
        break;
    case 3:
        if (QAElapsed > .4f)
        {
            if (HideoutVisits == 1) Capture(Board);
            Next();
        }
        break;
    case 4:
        if (HideoutVisits == 2 || Saved(Board))
        {
            if (!Mouse(TEXT("DepartButton")))
            {
                Fail(TEXT("departure button did not receive Slate pointer click"));
                return;
            }
            Next();
        }
        break;
    default: break;
    }
}
#endif
