#include "UI/DarkerBattleHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CombatAttributeComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DungeonDuel.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Game/DarkerGameMode.h"
#include "Game/DarkerPlayerController.h"
#include "Monsters/MonsterCharacter.h"
#include "UI/DarkerUIStyle.h"

namespace
{
constexpr ECombatStatus Statuses[] = {ECombatStatus::Bleed, ECombatStatus::Frostbite, ECombatStatus::ScarletRot};

void Show(UWidget& Widget, bool bShow)
{
    Widget.SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

UOverlaySlot* Overlay(UOverlay& Parent, UWidget& Child, EHorizontalAlignment H = HAlign_Fill, EVerticalAlignment V = VAlign_Fill)
{
    auto* LayoutSlot = Parent.AddChildToOverlay(&Child);
    LayoutSlot->SetHorizontalAlignment(H);
    LayoutSlot->SetVerticalAlignment(V);
    return LayoutSlot;
}

void Dock(UCanvasPanel& Canvas, UWidget& Child, FVector2D Anchor, FVector2D Alignment, FVector2D Offset)
{
    auto* LayoutSlot = Canvas.AddChildToCanvas(&Child);
    LayoutSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
    LayoutSlot->SetAlignment(Alignment);
    LayoutSlot->SetPosition(Offset);
    LayoutSlot->SetAutoSize(true);
}

void Label(UTextBlock& Text, const FString& Value)
{
    if (Text.GetText().ToString() != Value)
        Text.SetText(FText::FromString(Value));
}
}

float FDarkerHUDTrail::Update(float Value, double Time)
{
    if (Target < 0.f || Value > Target)
        Start = Target = Value;
    const auto Sample = [&]
    {
        return FMath::InterpEaseOut(Start, Target, FMath::Clamp(float((Time - ChangedAt) / .65), 0.f, 1.f), 2.f);
    };
    if (Value < Target)
    {
        Start = Sample();
        Target = Value;
        ChangedAt = Time;
    }
    return Sample();
}

void UDarkerBattleHUDWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto& Tree = *WidgetTree;
    auto* Canvas = Tree.ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Canvas;

    auto Meter = [&](float Width, float Height, FLinearColor Color, TObjectPtr<UProgressBar>& Fill,
        TObjectPtr<UProgressBar>* Trail = nullptr)
    {
        auto* Box = Tree.ConstructWidget<USizeBox>();
        Box->SetWidthOverride(Width);
        Box->SetHeightOverride(Height);
        auto* Frame = DarkerUI::Frame(Tree, FMargin(1.f), DarkerUI::Hex(0x0a0908, 220), DarkerUI::Hairline);
        Box->AddChild(Frame);
        auto* Layers = Tree.ConstructWidget<UOverlay>();
        Frame->AddChild(Layers);
        auto MakeFill = [&](FLinearColor Tint)
        {
            auto* Bar = Tree.ConstructWidget<UProgressBar>();
            Bar->SetWidgetStyle(DarkerUI::BarStyle(Tint));
            Bar->SetFillColorAndOpacity(FLinearColor::White);
            Bar->SetBorderPadding(FVector2D::ZeroVector);
            Overlay(*Layers, *Bar);
            return Bar;
        };
        if (Trail) *Trail = MakeFill(DarkerUI::DamageTrail);
        Fill = MakeFill(Color);
        return Box;
    };

    auto* Vitals = Tree.ConstructWidget<UVerticalBox>();
    auto* Life = Tree.ConstructWidget<UHorizontalBox>();
    Vitals->AddChild(Life);
    auto* LifeSlot = Life->AddChildToHorizontalBox(Meter(340.f, 12.f, DarkerUI::Health, Vitality, &VitalityTrail));
    Vitality->Rename(TEXT("M8Health"));
    VitalityTrail->Rename(TEXT("M8HealthTrail"));
    LifeSlot->SetVerticalAlignment(VAlign_Center);
    LifeSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
    VitalityText = DarkerUI::Text(Tree, TEXT(""), 13.f);
    Life->AddChild(VitalityText);
    Talismans = Tree.ConstructWidget<UHorizontalBox>();
    Vitals->AddChildToVerticalBox(Talismans)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
    Dock(*Canvas, *Vitals, {0,0}, {0,0}, {56,44});

    auto* Stack = Tree.ConstructWidget<UVerticalBox>();
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Statuses); ++Index)
    {
        auto* Row = Tree.ConstructWidget<UVerticalBox>();
        StatusRows[Index] = Row;
        Row->Rename(*FString::Printf(TEXT("M8Status_%d"), Index));
        const auto Color = DarkerUI::StatusColor(Statuses[Index]);
        StatusLabels[Index] = DarkerUI::Text(Tree, TEXT(""), 12.f, Color);
        Row->AddChild(StatusLabels[Index]);
        Row->AddChildToVerticalBox(Meter(300.f, 6.f, Color, StatusMeters[Index]))->SetPadding(FMargin(0, 3, 0, 0));
        Stack->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 8));
        Row->SetRenderOpacity(0.f);
        Show(*Row, false);
    }
    Dock(*Canvas, *Stack, {.5,.56}, {.5,0}, {0,0});

    auto* Cross = Tree.ConstructWidget<UHorizontalBox>();
    auto* CrossSize = Tree.ConstructWidget<USizeBox>();
    CrossSize->SetWidthOverride(214.f);
    CrossSize->SetHeightOverride(214.f);
    Cross->AddChildToHorizontalBox(CrossSize)->SetPadding(FMargin(0,0,24,0));
    auto* CrossGrid = Tree.ConstructWidget<UCanvasPanel>();
    CrossSize->AddChild(CrossGrid);
    const FVector2D Positions[] = {{74,0}, {0,74}, {148,74}, {74,148}};
    const TCHAR* Keys[] = {TEXT("RMB"), TEXT("LMB"), TEXT("4"), TEXT("Q")};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
    {
        auto* Tile = DarkerUI::Frame(Tree, FMargin(1), DarkerUI::Iron, Index == 1 ? DarkerUI::BrightGold : DarkerUI::Hairline);
        auto* LayoutSlot = CrossGrid->AddChildToCanvas(Tile);
        LayoutSlot->SetPosition(Positions[Index]);
        LayoutSlot->SetSize({66,66});
        auto* Art = Tree.ConstructWidget<UOverlay>();
        Tile->AddChild(Art);
        auto* Content = Tree.ConstructWidget<UOverlay>();
        Overlay(*Art, *Content);
        if (Index < 3) CrossSlots[Index] = Content;
        else
        {
            auto* Icon = Tree.ConstructWidget<UImage>();
            if (auto* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Items/Icons/skill_blade.skill_blade")))
            {
                FSlateBrush Brush;
                Brush.SetResourceObject(Texture);
                Brush.ImageSize = FVector2D(46,46);
                Icon->SetBrush(Brush);
            }
            Overlay(*Content, *Icon, HAlign_Center, VAlign_Center);
            CooldownShade = DarkerUI::Frame(Tree, FMargin(0), DarkerUI::Hex(0x050404, 215), FLinearColor::Transparent);
            CooldownShade->SetHorizontalAlignment(HAlign_Center);
            CooldownShade->SetVerticalAlignment(VAlign_Center);
            CooldownCount = DarkerUI::DisplayText(Tree, TEXT(""), 17.f, DarkerUI::PaleGold);
            CooldownShade->AddChild(CooldownCount);
            Overlay(*Art, *CooldownShade);
            Show(*CooldownShade, false);
        }
        Overlay(*Art, *DarkerUI::Text(Tree, Keys[Index], 10.f, DarkerUI::BrightGold), HAlign_Left, VAlign_Top)
            ->SetPadding(FMargin(3,1,0,0));
    }
    auto* Readout = Tree.ConstructWidget<UVerticalBox>();
    auto* ReadoutSlot = Cross->AddChildToHorizontalBox(Readout);
    ReadoutSlot->SetVerticalAlignment(VAlign_Bottom);
    ReadoutSlot->SetPadding(FMargin(0,0,0,5));
    WeaponTitle = DarkerUI::DisplayText(Tree, TEXT(""), 19.f, DarkerUI::PaleGold);
    SkillText = DarkerUI::Text(Tree, TEXT(""), 13.f, DarkerUI::BrightGold);
    HealText = DarkerUI::Text(Tree, TEXT(""), 12.f, DarkerUI::Muted);
    for (auto* Text : {WeaponTitle.Get(), SkillText.Get(), HealText.Get()})
    {
        Text->SetWrapTextAt(280.f);
        Readout->AddChildToVerticalBox(Text)->SetPadding(FMargin(0,2,0,0));
    }
    Dock(*Canvas, *Cross, {0,1}, {0,1}, {56,-48});

    EnemyPanel = Tree.ConstructWidget<UVerticalBox>();
    EnemyName = DarkerUI::DisplayText(Tree, TEXT(""), 18.f, DarkerUI::PaleGold);
    EnemyPanel->AddChildToVerticalBox(EnemyName)->SetPadding(FMargin(0,0,0,6));
    EnemyPanel->AddChild(Meter(700.f, 12.f, DarkerUI::Health, EnemyVitality, &EnemyTrail));
    EnemyTrail->Rename(TEXT("M8BossHealthTrail"));
    EnemyNumber = DarkerUI::Text(Tree, TEXT(""), 12.f, DarkerUI::Muted);
    EnemyNumber->SetJustification(ETextJustify::Right);
    EnemyPanel->AddChildToVerticalBox(EnemyNumber)->SetPadding(FMargin(0,4,0,0));
    Dock(*Canvas, *EnemyPanel, {.5,1}, {.5,1}, {0,-60});

    auto* Tier = DarkerUI::ObsidianPanel(Tree, FMargin(12,7));
    TierText = DarkerUI::Text(Tree, TEXT(""), 13.f, DarkerUI::PaleGold);
    TierText->SetJustification(ETextJustify::Right);
    Tier->AddChild(TierText);
    Dock(*Canvas, *Tier, {1,1}, {1,1}, {-56,-48});

    auto* DotSize = Tree.ConstructWidget<USizeBox>();
    DotSize->SetWidthOverride(4);
    DotSize->SetHeightOverride(4);
    DotSize->AddChild(DarkerUI::Frame(Tree, FMargin(0), DarkerUI::Hex(0xe5d8b8,140), FLinearColor::Transparent, 2));
    Dock(*Canvas, *DotSize, {.5,.5}, {.5,.5}, {0,0});

    EventPanel = DarkerUI::RibbonFrame(Tree, FMargin(28,5));
    EventText = DarkerUI::DisplayText(Tree, TEXT(""), 17.f);
    EventPanel->AddChild(EventText);
    Show(*EventPanel, false);
    Dock(*Canvas, *EventPanel, {.5,.5}, {.5,1}, {0,-32});

    PromptPanel = DarkerUI::RibbonFrame(Tree, FMargin(24,8));
    PromptText = DarkerUI::Text(Tree, TEXT(""), 15.f);
    PromptPanel->AddChild(PromptText);
    Show(*PromptPanel, false);
    Dock(*Canvas, *PromptPanel, {.5,1}, {.5,1}, {0,-248});

    ExitPanel = Tree.ConstructWidget<UVerticalBox>();
    ExitText = DarkerUI::DisplayText(Tree, TEXT(""), 16.f, DarkerUI::PaleGold);
    ExitText->SetJustification(ETextJustify::Center);
    ExitPanel->AddChildToVerticalBox(ExitText)->SetPadding(FMargin(0,0,0,6));
    ExitPanel->AddChildToVerticalBox(Meter(220, 3, DarkerUI::BrightGold, ExitProgress))->SetHorizontalAlignment(HAlign_Center);
    Show(*ExitPanel, false);
    Dock(*Canvas, *ExitPanel, {.5,0}, {.5,0}, {0,42});
}

void UDarkerBattleHUDWidget::RefreshEquipment(const ADarkerPlayerController& Controller)
{
    const auto* Game = Controller.GetGameInstance<UDarkerGameInstance>();
    const auto& Inventory = Game->GetInventory();
    const auto& Equip = Inventory.Equipment;
    const auto* Main = Equip.AtSlot(EDarkerEquipSlot::MainHand);
    const auto* Def = Main ? DarkerItems::Find(Main->Item.ItemId) : nullptr;
    EDarkerContainer HealFrom = EDarkerContainer::Backpack;
    const auto* Heal = Controller.GetQuickHeal(HealFrom);
    const FDarkerGridEntry* Entries[] = {Equip.IsOffHandLocked() ? nullptr : Equip.AtSlot(EDarkerEquipSlot::OffHand), Main, Heal};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Entries); ++Index)
    {
        const auto* Entry = Entries[Index];
        const FString Key = Entry ? DarkerUI::ItemTitle(Entry->Item) + FString::FromInt(Entry->Item.StackCount) : FString();
        if (Key == SlotKeys[Index]) continue;
        SlotKeys[Index] = Key;
        auto& Host = *CrossSlots[Index];
        Host.ClearChildren();
        if (Entry)
        {
            Overlay(Host, *DarkerUI::ItemIconTile(*WidgetTree, Entry->Item.ItemId, 48, false), HAlign_Center, VAlign_Center);
            DarkerUI::ItemBadges(*WidgetTree, Host, Entry->Item);
        }
    }

    const FDarkerGridEntry* TalismanEntries[] = {Equip.AtSlot(EDarkerEquipSlot::Talisman1), Equip.AtSlot(EDarkerEquipSlot::Talisman2)};
    const FName Names[] = {TalismanEntries[0] ? TalismanEntries[0]->Item.ItemId : NAME_None,
        TalismanEntries[1] ? TalismanEntries[1]->Item.ItemId : NAME_None};
    if (Names[0] != LastTalismans[0] || Names[1] != LastTalismans[1])
    {
        Talismans->ClearChildren();
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
        {
            LastTalismans[Index] = Names[Index];
            if (Names[Index].IsNone()) continue;
            auto* Chip = DarkerUI::Frame(*WidgetTree, FMargin(5,3), DarkerUI::Iron, DarkerUI::Hairline);
            auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
            Chip->AddChild(Row);
            Row->AddChildToHorizontalBox(DarkerUI::ItemIconTile(*WidgetTree, Names[Index], 14, false))->SetPadding(FMargin(0,0,5,0));
            Row->AddChild(DarkerUI::Text(*WidgetTree, DarkerItems::Name(Names[Index]), 11.f, DarkerUI::PaleGold));
            Talismans->AddChildToHorizontalBox(Chip)->SetPadding(FMargin(0,0,6,0));
        }
    }

    const auto* Attributes = Controller.GetCombatAttributes();
    const float CD = Attributes && Def ? Attributes->GetEquipment().SkillCooldown : 0.f;
    const double Remaining = Def ? Controller.GetSkillCooldownRemaining(Def->SkillId) : 0.;
    Show(*CooldownShade, Remaining > 0.);
    Label(*CooldownCount, FString::Printf(TEXT("%.1f"), Remaining));
    Label(*WeaponTitle, Main ? DarkerUI::ItemTitle(Main->Item) : TEXT("空手"));
    Label(*SkillText, Def && !Def->SkillId.IsNone()
        ? FString::Printf(TEXT("战技 [Q] %s · CD %.1fs"), *Def->SkillName, CD) : FString());
    Label(*HealText, Heal ? TEXT("[4] ") + DarkerItems::Name(Heal->Item.ItemId) : TEXT("[4] 无治疗补给"));
    Label(*TierText, FString::Printf(TEXT("%s · %.1f kg\nLv%d  ·  %s"), *DarkerUI::Encumbrance(Inventory.CarriedWeight()),
        Inventory.CarriedWeight(), Game->GetHideoutTier(), *DarkerUI::Pouch(Game->GetSafePouchDimensions())));
}

void UDarkerBattleHUDWidget::Refresh(const ADarkerPlayerController& Controller)
{
    const auto* Duel = Controller.GetDuel();
    const auto* Attributes = Controller.GetCombatAttributes();
    const float Health = Attributes ? Attributes->GetHP() : Controller.GetPlayerHealth();
    const float MaxHealth = Attributes ? Attributes->GetMaxHP() : ADungeonDuel::MaxHealth;
    const double Now = FPlatformTime::Seconds();
    const float Fraction = FMath::Clamp(Health / FMath::Max(1.f, MaxHealth), 0.f, 1.f);
    Vitality->SetPercent(Fraction);
    VitalityTrail->SetPercent(PlayerDamage.Update(Fraction, Now));
    Label(*VitalityText, FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(Health), FMath::RoundToInt(MaxHealth)));
    RefreshEquipment(Controller);

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Statuses); ++Index)
    {
        const auto* State = Attributes ? &Attributes->GetStatus(Statuses[Index]) : nullptr;
        const bool bActive = State && State->ActiveRemaining > 0.f;
        const bool bVisible = State && (State->Buildup > KINDA_SMALL_NUMBER || bActive);
        auto& Row = *StatusRows[Index];
        const float Alpha = FMath::FInterpConstantTo(Row.GetRenderOpacity(), bVisible ? 1.f : 0.f, FApp::GetDeltaTime(), 1.f / .26f);
        Row.SetRenderOpacity(Alpha);
        Show(Row, bVisible || Alpha > 0.f);
        if (bVisible)
        {
            StatusMeters[Index]->SetPercent(bActive ? 1.f : FMath::Clamp(State->Buildup / UCombatAttributeComponent::StatusThreshold, 0.f, 1.f));
            Label(*StatusLabels[Index], DarkerUI::StatusName(Statuses[Index]) + (bActive
                ? FString::Printf(TEXT("   %.1fs"), State->ActiveRemaining)
                : FString::Printf(TEXT("   %.0f / %.0f"), State->Buildup, UCombatAttributeComponent::StatusThreshold)));
        }
    }

    const auto* Pawn = Controller.GetPawn();
    const auto* Mode = Pawn ? GetWorld()->GetAuthGameMode<ADarkerGameMode>() : nullptr;
    const auto* Boss = Attributes && Health > 0.f && Mode ? Mode->FindEngagedBoss(*Pawn) : nullptr;
    const auto* Monster = Boss ? Boss : (Attributes && Health > 0.f && Mode ? Mode->FindEnemy(*Pawn) : nullptr);
    if (!Monster && !Mode && Pawn && Attributes && Health > 0.f && GetWorld())
    {
        double ClosestSq = FMath::Square(650.);
        for (TActorIterator<AMonsterCharacter> It(GetWorld()); It; ++It)
        {
            const auto* Candidate = *It;
            if (!IsValid(Candidate) || !Candidate->Combat || Candidate->Combat->GetHP() <= 0.f) continue;
            const FVector Offset = Candidate->GetActorLocation() - Pawn->GetActorLocation();
            if (FVector::DotProduct(Offset.GetSafeNormal2D(), Pawn->GetActorForwardVector()) < .28 || Offset.SizeSquared2D() >= ClosestSq)
                continue;
            Monster = Candidate;
            ClosestSq = Offset.SizeSquared2D();
        }
    }
    const bool bDuelVisible = Duel && Duel->IsEnemyAlive() && Duel->GetPhase() != EDuelPhase::Lost;
    Show(*EnemyPanel, Monster || bDuelVisible);
    if (Monster || bDuelVisible)
    {
        const AActor* Identity = Monster ? static_cast<const AActor*>(Monster) : Duel;
        if (LastEnemy.Get() != Identity)
        {
            LastEnemy = Identity;
            EnemyDamage = {};
        }
        const float EnemyHP = Monster ? Monster->Combat->GetHP() : Duel->GetEnemyHealth();
        const float EnemyMax = Monster ? Monster->Combat->GetMaxHP() : ADungeonDuel::MaxHealth;
        const float EnemyFraction = FMath::Clamp(EnemyHP / FMath::Max(1.f, EnemyMax), 0.f, 1.f);
        EnemyVitality->SetPercent(EnemyFraction);
        EnemyTrail->SetPercent(EnemyDamage.Update(EnemyFraction, Now));
        const auto* Definition = Monster ? Monster->GetDefinition() : nullptr;
        FString Name = Definition ? Definition->DisplayName.ToString() : TEXT("石廊守卫");
        if (Boss) Name += Boss->IsPhaseTwo() ? TEXT("  ·  二阶段") : TEXT("  ·  一阶段");
        Label(*EnemyName, Name);
        Label(*EnemyNumber, FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(EnemyHP), FMath::RoundToInt(EnemyMax)));
    }
    else LastEnemy.Reset();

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
        case EWeaponCombatEvent::Staggered: Event = TEXT("失  衡"); EventColor = DarkerUI::Crimson; break;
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
