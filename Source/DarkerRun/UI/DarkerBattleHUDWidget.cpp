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
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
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

    auto BuildMeter = [this](float Width, float Height, const TCHAR* FillTex, TObjectPtr<UTextBlock>* OutLabel, float FontSize, TObjectPtr<USizeBox>* OutSizeBox = nullptr)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(Width);
        Size->SetHeightOverride(Height);
        if (OutSizeBox) *OutSizeBox = Size;

        auto* Stack = WidgetTree->ConstructWidget<UOverlay>();
        Size->AddChild(Stack);

        auto* Housing = WidgetTree->ConstructWidget<UBorder>();
        Housing->SetBrush(DarkerUI::BoxBrush(TEXT("T_UI_Bar_Frame"), 0.16f));
        Housing->SetPadding(FMargin(7.f, 3.f));
        auto* HousingSlot = Stack->AddChildToOverlay(Housing);
        HousingSlot->SetHorizontalAlignment(HAlign_Fill);
        HousingSlot->SetVerticalAlignment(VAlign_Fill);

        auto* Bar = WidgetTree->ConstructWidget<UProgressBar>();
        Bar->SetWidgetStyle(DarkerUI::TexturedBarStyle(FillTex));
        Bar->SetPercent(1.f);
        Housing->AddChild(Bar);

        if (FontSize > 0.f && OutLabel)
        {
            auto* Label = DarkerUI::Text(*WidgetTree, TEXT(""), FontSize, DarkerUI::Ink);
            Label->SetJustification(ETextJustify::Center);
            *OutLabel = Label;
            auto* LabelSlot = Stack->AddChildToOverlay(Label);
            LabelSlot->SetHorizontalAlignment(HAlign_Center);
            LabelSlot->SetVerticalAlignment(VAlign_Center);
        }
        return TPair<USizeBox*, UProgressBar*>(Size, Bar);
    };

    // Bottom-center Dark and Darker forged combat bar cluster (no clunky box!)
    auto* PlayerCluster = WidgetTree->ConstructWidget<UVerticalBox>();
    auto [VitalityBox, VitalityBar] = BuildMeter(368.f, 26.f, TEXT("T_UI_Bar_Fill_Health"), &VitalityText, 12.f);
    Vitality = VitalityBar;
    auto* VitSlot = PlayerCluster->AddChildToVerticalBox(VitalityBox);
    VitSlot->SetHorizontalAlignment(HAlign_Center);

    auto [StaminaBox, StaminaBar] = BuildMeter(308.f, 20.f, TEXT("T_UI_Bar_Fill_Stamina"), &StaminaText, 11.f);
    Exertion = StaminaBar;
    auto* StamSlot = PlayerCluster->AddChildToVerticalBox(StaminaBox);
    StamSlot->SetHorizontalAlignment(HAlign_Center);
    StamSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

    auto* TierRibbon = DarkerUI::RibbonFrame(*WidgetTree, FMargin(28.f, 3.f), FLinearColor(1.f, 1.f, 1.f, 0.68f));
    TierText = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 12.f, DarkerUI::BrightGold);
    TierText->SetJustification(ETextJustify::Center);
    TierRibbon->AddChild(TierText);
    auto* TierSlot = PlayerCluster->AddChildToVerticalBox(TierRibbon);
    TierSlot->SetHorizontalAlignment(HAlign_Center);
    TierSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    Dock(PlayerCluster, {0.5f, 1.f}, {0.5f, 1.f}, {0.f, -18.f});

    // Top-center Souls / Dark-and-Darker floating boss & enemy nameplate (no hard box!)
    auto* EnemyBox = WidgetTree->ConstructWidget<UVerticalBox>();
    EnemyPanel = EnemyBox;
    auto* NameRibbon = DarkerUI::RibbonFrame(*WidgetTree, FMargin(48.f, 4.f));
    EnemyName = DarkerUI::DisplayText(*WidgetTree, TEXT("石廊守卫"), 19.f, DarkerUI::BrightGold);
    EnemyName->SetJustification(ETextJustify::Center);
    NameRibbon->AddChild(EnemyName);
    auto* NameSlot = EnemyBox->AddChildToVerticalBox(NameRibbon);
    NameSlot->SetHorizontalAlignment(HAlign_Center);

    auto [EnemyBarContainer, EnemyBar] = BuildMeter(360.f, 16.f, TEXT("T_UI_Bar_Fill_Health"), nullptr, 0.f, &EnemyBarSize);
    EnemyVitality = EnemyBar;
    auto* EBarSlot = EnemyBox->AddChildToVerticalBox(EnemyBarContainer);
    EBarSlot->SetHorizontalAlignment(HAlign_Center);
    EBarSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

    EnemySubtitle = DarkerUI::Text(*WidgetTree, TEXT(""), 13.f, DarkerUI::Gold);
    EnemySubtitle->SetJustification(ETextJustify::Center);
    auto* SubSlot = EnemyBox->AddChildToVerticalBox(EnemySubtitle);
    SubSlot->SetHorizontalAlignment(HAlign_Center);
    SubSlot->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
    EnemySubtitle->SetVisibility(ESlateVisibility::Collapsed);
    Dock(EnemyBox, {0.5f, 0.f}, {0.5f, 0.f}, {0.f, 22.f});

    // Minimal ringed reticle visible over both dark crypts and bright snow/sky
    auto* Dot = DarkerUI::Frame(*WidgetTree, FMargin(0), DarkerUI::BrightGold, FLinearColor(0.02f, 0.02f, 0.02f, 0.92f), 2.f);
    auto* DotSize = WidgetTree->ConstructWidget<USizeBox>();
    DotSize->SetWidthOverride(5.f);
    DotSize->SetHeightOverride(5.f);
    DotSize->AddChild(Dot);
    Dock(DotSize, {0.5f, 0.5f}, {0.5f, 0.5f}, {0.f, 0.f});

    // Combat callout feathered ribbon
    EventPanel = DarkerUI::RibbonFrame(*WidgetTree, FMargin(44.f, 6.f));
    EventText = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 22.f, DarkerUI::BrightGold);
    EventText->SetJustification(ETextJustify::Center);
    EventPanel->AddChild(EventText);
    EventPanel->SetVisibility(ESlateVisibility::Collapsed);
    Dock(EventPanel, {0.5f, 0.5f}, {0.5f, 1.f}, {0.f, -34.f});

    // Interaction prompt feathered ribbon cleanly above bottom combat cluster
    PromptPanel = DarkerUI::RibbonFrame(*WidgetTree, FMargin(44.f, 7.f));
    PromptText = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 16.f, DarkerUI::Ink);
    PromptText->SetJustification(ETextJustify::Center);
    PromptPanel->AddChild(PromptText);
    PromptPanel->SetVisibility(ESlateVisibility::Collapsed);
    Dock(PromptPanel, {0.5f, 1.f}, {0.5f, 1.f}, {0.f, -102.f});

    // Extraction countdown golden ribbon
    ExitPanel = DarkerUI::RibbonFrame(*WidgetTree, FMargin(42.f, 10.f));
    auto* ExitRows = WidgetTree->ConstructWidget<UVerticalBox>();
    ExitPanel->AddChild(ExitRows);
    ExitText = DarkerUI::DisplayText(*WidgetTree, TEXT("正在撤离"), 18.f, DarkerUI::BrightGold);
    ExitText->SetJustification(ETextJustify::Center);
    ExitRows->AddChild(ExitText);
    auto [ExitBarContainer, ExitBar] = BuildMeter(310.f, 14.f, TEXT("T_UI_Bar_Fill_Gold"), nullptr, 0.f);
    ExitProgress = ExitBar;
    auto* ExitBarSlot = ExitRows->AddChildToVerticalBox(ExitBarContainer);
    ExitBarSlot->SetHorizontalAlignment(HAlign_Center);
    ExitBarSlot->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
    ExitPanel->SetVisibility(ESlateVisibility::Collapsed);
    Dock(ExitPanel, {0.5f, 1.f}, {0.5f, 1.f}, {0.f, -158.f});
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
        Vitality->SetPercent(static_cast<float>(Health) / FMath::Max(1, MaxHealth));
    }
    Exertion->SetPercent(Controller.GetStaminaFraction());
    const int32 MaxStamina = Attributes ? FMath::RoundToInt(Attributes->GetMaxStamina()) : 100;
    const int32 Stamina = Attributes ? FMath::FloorToInt(Attributes->GetStamina()) : MaxStamina;
    if (Stamina != LastStamina)
    {
        LastStamina = Stamina;
        StaminaText->SetText(FText::FromString(FString::Printf(TEXT("体力  %d / %d"), Stamina, MaxStamina)));
    }

    const auto* Instance = Controller.GetGameInstance<UDarkerGameInstance>();
    if (Instance && Instance->GetHideoutTier() != LastTier)
    {
        LastTier = Instance->GetHideoutTier();
        TierText->SetText(FText::FromString(FString::Printf(TEXT("%s   ◆   %s"),
            *DarkerUI::TierName(Instance->GetHideoutTier()),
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
            EnemyBarSize->SetWidthOverride(480.f);
            EnemyName->SetText(FText::FromString(TEXT("洞 穴 巨 魔")));
            const FText Hint = Boss->CombatHint();
            const FString Phase = Boss->IsPhaseTwo() ? TEXT("二阶段  ·  狂暴") : TEXT("一阶段");
            EnemySubtitle->SetText(FText::FromString(Hint.IsEmpty() ? Phase : Phase + TEXT("  ·  ") + Hint.ToString()));
            EnemySubtitle->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            EnemyBarSize->SetWidthOverride(330.f);
            if (const auto* Definition = Monster->GetDefinition())
                EnemyName->SetText(Definition->DisplayName);
            EnemySubtitle->SetVisibility(ESlateVisibility::Collapsed);
        }
        EnemyVitality->SetPercent(Monster->Combat->GetHP() / FMath::Max(1.f, Monster->Combat->GetMaxHP()));
    }
    else if (bEnemyVisible)
    {
        EnemyBarSize->SetWidthOverride(330.f);
        EnemyName->SetText(FText::FromString(TEXT("石廊守卫")));
        EnemySubtitle->SetVisibility(ESlateVisibility::Collapsed);
        EnemyVitality->SetPercent(static_cast<float>(Duel->GetEnemyHealth()) / ADungeonDuel::MaxHealth);
    }

    FString Event;
    FLinearColor EventColor = DarkerUI::BrightGold;
    if (Attributes)
    {
        switch (Attributes->GetEvent())
        {
        case EWeaponCombatEvent::Block: Event = TEXT("格  挡"); EventColor = DarkerUI::BrightGold; break;
        case EWeaponCombatEvent::InflictedHit: Event = TEXT("击  中"); EventColor = DarkerUI::Ink; break;
        case EWeaponCombatEvent::ReceivedHit: Event = TEXT("受  击"); EventColor = DarkerUI::Crimson; break;
        case EWeaponCombatEvent::Deflected: Event = TEXT("弹  刀"); EventColor = DarkerUI::Gold; break;
        case EWeaponCombatEvent::GuardBroken: Event = TEXT("破  防"); EventColor = DarkerUI::Crimson; break;
        default: break;
        }
    }
    if (Duel && Duel->GetEventTimeRemaining() > 0.f)
    {
        switch (Duel->GetLastEvent())
        {
        case EDuelEvent::Blocked: Event = TEXT("格  挡"); EventColor = DarkerUI::BrightGold; break;
        case EDuelEvent::EnemyHit: Event = TEXT("击  中"); EventColor = DarkerUI::Ink; break;
        case EDuelEvent::PlayerHit: Event = TEXT("受  击"); EventColor = DarkerUI::Crimson; break;
        default: break;
        }
    }
    if (Monster && Monster->Combat->GetEvent() == EWeaponCombatEvent::GuardBroken && (Event.IsEmpty() || Event == TEXT("击  中")))
    {
        Event = TEXT("敌 人 破 防");
        EventColor = DarkerUI::BrightGold;
    }
    if (Event != LastEvent)
    {
        LastEvent = Event;
        EventText->SetText(FText::FromString(Event));
        EventText->SetColorAndOpacity(FSlateColor(EventColor));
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
        ExitText->SetText(FText::FromString(FString::Printf(TEXT("正 在 撤 离   ·   %.1f 秒"), (1.f - Progress) * 3.f)));
    }
}
