#include "UI/DarkerBattleHUDWidget.h"
#include "Monsters/CaveTrollBossCharacter.h"
#include "CombatAttributeComponent.h"
#include "Game/DarkerGameMode.h"
#include "Monsters/MonsterCharacter.h"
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
    StaminaText = DarkerUI::Text(*WidgetTree, TEXT("体力"), 13, DarkerUI::Muted);
    PlayerRows->AddChildToVerticalBox(StaminaText)
        ->SetPadding(FMargin(0, 6, 0, 0));
    Exertion = Meter(PlayerRows, DarkerUI::Stamina, 206, 6);
    TierText = DarkerUI::Text(*WidgetTree, TEXT(""), 13, DarkerUI::Gold);
    PlayerRows->AddChildToVerticalBox(TierText)->SetPadding(FMargin(0, 7, 0, 0));
    Dock(PlayerPanel, {0, 1}, {0, 1}, {24, -24});

    EnemyPanel = DarkerUI::Frame(*WidgetTree, FMargin(15, 8));
    auto* EnemyRows = WidgetTree->ConstructWidget<UVerticalBox>();
    EnemyPanel->AddChild(EnemyRows);
    EnemyName = DarkerUI::Text(*WidgetTree, TEXT("石廊守卫"), 17, DarkerUI::Gold);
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
    const auto* Attributes = Controller.GetCombatAttributes();
    const int32 Health = Controller.GetPlayerHealth();
    const int32 MaxHealth = Attributes ? FMath::RoundToInt(Attributes->GetMaxHP()) : ADungeonDuel::MaxHealth;
    if (Health != LastHealth || MaxHealth != LastMaxHealth)
    {
        LastHealth = Health;
        LastMaxHealth = MaxHealth;
        VitalityText->SetText(FText::FromString(FString::Printf(TEXT("生命   %d / %d"), Health, MaxHealth)));
        Vitality->SetPercent(static_cast<float>(Health) / MaxHealth);
    }
    Exertion->SetPercent(Controller.GetStaminaFraction());
    const int32 MaxStamina = Attributes ? FMath::RoundToInt(Attributes->GetMaxStamina()) : 100;
    const int32 Stamina = Attributes ? FMath::FloorToInt(Attributes->GetStamina()) : MaxStamina;
    if (Stamina != LastStamina)
    {
        LastStamina = Stamina;
        StaminaText->SetText(FText::FromString(FString::Printf(TEXT("体力   %d / %d"), Stamina, MaxStamina)));
    }

    const auto* Instance = Controller.GetGameInstance<UDarkerGameInstance>();
    if (Instance && Instance->GetHideoutTier() != LastTier)
    {
        LastTier = Instance->GetHideoutTier();
        TierText->SetText(FText::FromString(FString::Printf(TEXT("Lv%d 营地  ·  %s"), Instance->GetHideoutTier(),
            *DarkerUI::Pouch(Instance->GetSafePouchDimensions()))));
    }

    const auto* Pawn = Controller.GetPawn();
    const auto* Mode = Pawn ? GetWorld()->GetAuthGameMode<ADarkerGameMode>() : nullptr;
    const auto* Monster = Attributes && Pawn && Mode ? Mode->FindEnemy(*Pawn) : nullptr;
    const auto* Boss = Cast<ACaveTrollBossCharacter>(Monster);
    const bool bEnemyVisible = Monster || (Duel && Duel->IsEnemyAlive() && Duel->GetPhase() != EDuelPhase::Lost);
    EnemyPanel->SetVisibility(bEnemyVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (Monster)
    {
        if (Boss)
        {
            const FText Hint = Boss->CombatHint();
            const FString Phase = Boss->IsPhaseTwo() ? TEXT("二阶段") : TEXT("一阶段");
            EnemyName->SetText(FText::FromString(TEXT("洞穴巨魔  ·  ") + Phase
                + (Hint.IsEmpty() ? FString() : TEXT("  ·  ") + Hint.ToString())));
        }
        else if (const auto* Definition = Monster->GetDefinition())
            EnemyName->SetText(Definition->DisplayName);
        EnemyVitality->SetPercent(Monster->Combat->GetHP() / Monster->Combat->GetMaxHP());
    }
    else if (bEnemyVisible)
        EnemyVitality->SetPercent(static_cast<float>(Duel->GetEnemyHealth()) / ADungeonDuel::MaxHealth);

    FString Event;
    if (Attributes)
    {
        switch (Attributes->GetEvent())
        {
        case EWeaponCombatEvent::Block: Event = TEXT("格挡"); break;
        case EWeaponCombatEvent::InflictedHit: Event = TEXT("击中"); break;
        case EWeaponCombatEvent::ReceivedHit: Event = TEXT("受击"); break;
        case EWeaponCombatEvent::Deflected: Event = TEXT("弹刀"); break;
        case EWeaponCombatEvent::GuardBroken: Event = TEXT("破防"); break;
        default: break;
        }
    }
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
    if (Monster && Monster->Combat->GetEvent() == EWeaponCombatEvent::GuardBroken && (Event.IsEmpty() || Event == TEXT("击中")))
        Event = TEXT("敌人破防");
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
