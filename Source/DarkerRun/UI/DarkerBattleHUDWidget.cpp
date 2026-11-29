#include "UI/DarkerBattleHUDWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DungeonDuel.h"
#include "Game/DarkerPlayerController.h"

void UDarkerBattleHUDWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Canvas;

    auto Dock = [Canvas](UWidget* Child, FVector2D Anchor, FVector2D Alignment, FVector2D Offset)
    {
        auto* Slot = Canvas->AddChildToCanvas(Child);
        Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
        Slot->SetAlignment(Alignment);
        Slot->SetPosition(Offset);
        Slot->SetAutoSize(true);
    };
    auto Meter = [this](UVerticalBox* Parent, FLinearColor Color, float Width, float Height)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(Width);
        Size->SetHeightOverride(Height);
        auto* Bar = WidgetTree->ConstructWidget<UProgressBar>();
        Bar->SetWidgetStyle(DarkerUI::BarStyle(Color));
        Bar->SetPercent(1.f);
        Size->AddChild(Bar);
        Parent->AddChildToVerticalBox(Size)->SetPadding(FMargin(0, 4, 0, 0));
        return Bar;
    };

    auto* PlayerPanel = DarkerUI::Frame(*WidgetTree, FMargin(15, 10));
    auto* PlayerRows = WidgetTree->ConstructWidget<UVerticalBox>();
    PlayerPanel->AddChild(PlayerRows);
    VitalityText = DarkerUI::Text(*WidgetTree, TEXT("生命   100 / 100"), 15);
    PlayerRows->AddChild(VitalityText);
    Vitality = Meter(PlayerRows, DarkerUI::Health, 206, 9);
    PlayerRows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, TEXT("体力"), 13, DarkerUI::Muted))
        ->SetPadding(FMargin(0, 6, 0, 0));
    Exertion = Meter(PlayerRows, DarkerUI::Stamina, 206, 6);
    TierText = DarkerUI::Text(*WidgetTree, TEXT(""), 13, DarkerUI::Gold);
    PlayerRows->AddChildToVerticalBox(TierText)->SetPadding(FMargin(0, 7, 0, 0));
    Dock(PlayerPanel, {0, 1}, {0, 1}, {24, -24});

    EnemyPanel = DarkerUI::Frame(*WidgetTree, FMargin(15, 8));
    auto* EnemyRows = WidgetTree->ConstructWidget<UVerticalBox>();
    EnemyPanel->AddChild(EnemyRows);
    auto* EnemyName = DarkerUI::Text(*WidgetTree, TEXT("石廊守卫"), 17, DarkerUI::Gold);
    EnemyName->SetJustification(ETextJustify::Center);
    EnemyRows->AddChild(EnemyName);
    EnemyVitality = Meter(EnemyRows, DarkerUI::Health, 258, 8);
    Dock(EnemyPanel, {.5, 0}, {.5, 0}, {0, 26});

    auto* Dot = DarkerUI::Frame(*WidgetTree, FMargin(0), DarkerUI::Ink, DarkerUI::Gold, 1.f);
    auto* DotSize = WidgetTree->ConstructWidget<USizeBox>();
    DotSize->SetWidthOverride(4.f);
    DotSize->SetHeightOverride(4.f);
    DotSize->AddChild(Dot);
    Dock(DotSize, {.5, .5}, {.5, .5}, {0, 0});

    EventPanel = DarkerUI::Frame(*WidgetTree, FMargin(15, 4), DarkerUI::Iron, DarkerUI::Gold, 12.f);
    EventText = DarkerUI::Text(*WidgetTree, TEXT(""), 19, DarkerUI::Gold);
    EventPanel->AddChild(EventText);
    EventPanel->SetVisibility(ESlateVisibility::Collapsed);
    Dock(EventPanel, {.5, .5}, {.5, 1}, {0, -29});

    PromptPanel = DarkerUI::Frame(*WidgetTree, FMargin(17, 7), DarkerUI::Iron, DarkerUI::Gold, 12.f);
    PromptText = DarkerUI::Text(*WidgetTree, TEXT(""), 17);
    PromptPanel->AddChild(PromptText);
    PromptPanel->SetVisibility(ESlateVisibility::Collapsed);
    Dock(PromptPanel, {.5, 1}, {.5, 1}, {0, -55});

    ExitPanel = DarkerUI::Frame(*WidgetTree, FMargin(15,9), DarkerUI::Iron, DarkerUI::Gold);
    auto* ExitRows = WidgetTree->ConstructWidget<UVerticalBox>();
    ExitPanel->AddChild(ExitRows);
    ExitText = DarkerUI::Text(*WidgetTree, TEXT("撤离"), 18, DarkerUI::Gold);
    ExitText->SetJustification(ETextJustify::Center);
    ExitRows->AddChild(ExitText);
    ExitProgress = Meter(ExitRows, DarkerUI::Gold, 290, 8);
    ExitPanel->SetVisibility(ESlateVisibility::Collapsed);
    Dock(ExitPanel, {.5, 1}, {.5, 1}, {0, -108});
}

void UDarkerBattleHUDWidget::Refresh(const ADarkerPlayerController& Controller)
{
    const auto* Duel = Controller.GetDuel();
    const int32 Health = Duel ? Duel->GetPlayerHealth() : ADungeonDuel::MaxHealth;
    if (Health != LastHealth)
    {
        LastHealth = Health;
        VitalityText->SetText(FText::FromString(FString::Printf(TEXT("生命   %d / %d"), Health, ADungeonDuel::MaxHealth)));
        Vitality->SetPercent(static_cast<float>(Health) / ADungeonDuel::MaxHealth);
    }
    Exertion->SetPercent(Controller.GetStaminaFraction());

    const auto* Instance = Controller.GetGameInstance<UDarkerGameInstance>();
    if (Instance && Instance->GetHideoutTier() != LastTier)
    {
        LastTier = Instance->GetHideoutTier();
        TierText->SetText(FText::FromString(FString::Printf(TEXT("Lv%d 营地  ·  %s"), Instance->GetHideoutTier(),
            *DarkerUI::Pouch(Instance->GetSafePouchDimensions()))));
    }

    const bool bEnemyVisible = Duel && Duel->IsEnemyAlive() && Duel->GetPhase() != EDuelPhase::Lost;
    EnemyPanel->SetVisibility(bEnemyVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bEnemyVisible)
        EnemyVitality->SetPercent(static_cast<float>(Duel->GetEnemyHealth()) / ADungeonDuel::MaxHealth);

    FString Event;
    if (Duel && Duel->GetEventTimeRemaining() > 0.f)
    {
        switch (Duel->GetLastEvent())
        {
        case EDuelEvent::Blocked: Event = TEXT("格挡"); break;
        case EDuelEvent::EnemyHit: Event = TEXT("击中"); break;
        case EDuelEvent::PlayerHit: Event = TEXT("受击"); break;
        default: break;
        }
    }
    if (Event != LastEvent)
    {
        LastEvent = Event;
        EventText->SetText(FText::FromString(Event));
        EventPanel->SetVisibility(Event.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }

    const FString Prompt = Controller.GetInteractionPrompt();
    if (Prompt != LastPrompt)
    {
        LastPrompt = Prompt;
        PromptText->SetText(FText::FromString(Prompt));
        PromptPanel->SetVisibility(Prompt.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }

    const float Progress = Controller.GetExtractionProgress();
    ExitPanel->SetVisibility(Progress > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (Progress > 0.f)
    {
        ExitProgress->SetPercent(Progress);
        ExitText->SetText(FText::FromString(FString::Printf(TEXT("正在撤离  %.1f 秒"), (1.f - Progress) * 3.f)));
    }
}
