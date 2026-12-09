#include "VaultWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "VaultSaveSubsystem.h"

#define LOCTEXT_NAMESPACE "RuneVaultHUD"

namespace
{
const FLinearColor PanelColor(0.013f, 0.022f, 0.035f, 0.94f);
const FLinearColor RowColor(0.033f, 0.052f, 0.080f, 1.0f);
const FLinearColor Muted(0.50f, 0.62f, 0.75f);
const FLinearColor Ink(0.88f, 0.94f, 1.0f);
const FLinearColor Accent(0.36f, 0.85f, 0.78f);
const FLinearColor Gold(0.94f, 0.72f, 0.34f);
const FLinearColor VitalsColors[] = {
    FLinearColor(0.88f, 0.28f, 0.36f),
    FLinearColor(0.23f, 0.57f, 0.94f),
    FLinearColor(0.34f, 0.80f, 0.61f)
};
const FVector2D MapSize(430.0, 272.0);
const FVector2D MapInset(12.0, 8.0);
const FName StatBarNames[] = { TEXT("HealthBar"), TEXT("ManaBar"), TEXT("StaminaBar") };
const FName StatValueNames[] = { TEXT("HealthValue"), TEXT("ManaValue"), TEXT("StaminaValue") };
constexpr float HealthFeedbackDuration = 0.85f;

UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text, int32 Size, FLinearColor Color, FName Name = NAME_None)
{
    UTextBlock* Block = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Block->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size));
    Block->SetColorAndOpacity(FSlateColor(Color));
    Block->SetText(Text);
    return Block;
}

void SetText(UTextBlock* Text, const FText& Value)
{
    if (Text && !Text->GetText().EqualTo(Value))
    {
        Text->SetText(Value);
    }
}

UBorder* MakePanel(UWidgetTree& Tree, FLinearColor Color, const FMargin& Padding, UWidget* Child)
{
    UBorder* Panel = Tree.ConstructWidget<UBorder>();
    Panel->SetBrushColor(Color);
    Panel->SetPadding(Padding);
    Panel->SetContent(Child);
    return Panel;
}

UCanvasPanelSlot* Place(UCanvasPanel& Canvas, UWidget* Widget, const FVector2D& Anchor,
    const FVector2D& Alignment, const FVector2D& Offset)
{
    UCanvasPanelSlot* Slot = Canvas.AddChildToCanvas(Widget);
    Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
    Slot->SetAlignment(Alignment);
    Slot->SetPosition(Offset);
    Slot->SetAutoSize(true);
    return Slot;
}

UBorder* PlaceMapWall(UWidgetTree& Tree, UCanvasPanel& Canvas, const FVector2D& A, const FVector2D& B, FLinearColor Color)
{
    constexpr double Thickness = 3.0;
    const FVector2D Start(
        MapInset.X + FMath::Min(A.X, B.X) * MapSize.X,
        MapInset.Y + FMath::Min(A.Y, B.Y) * MapSize.Y);
    const FVector2D Size(
        FMath::Max(FMath::Abs(B.X - A.X) * MapSize.X, Thickness),
        FMath::Max(FMath::Abs(B.Y - A.Y) * MapSize.Y, Thickness));
    UBorder* Wall = MakePanel(Tree, Color, FMargin(0.0f), nullptr);
    Wall->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    UCanvasPanelSlot* Slot = Canvas.AddChildToCanvas(Wall);
    Slot->SetPosition(Start - FVector2D(Thickness * 0.5));
    Slot->SetSize(Size);
    return Wall;
}

void AddVertical(UVerticalBox& List, UWidget* Child, float Gap = 0.0f)
{
    List.AddChildToVerticalBox(Child)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Gap));
}

void AddHorizontal(UHorizontalBox& Row, UWidget* Child, float Gap = 0.0f, bool bFill = false)
{
    UHorizontalBoxSlot* Slot = Row.AddChildToHorizontalBox(Child);
    Slot->SetPadding(FMargin(0.0f, 0.0f, Gap, 0.0f));
    Slot->SetVerticalAlignment(VAlign_Center);
    if (bFill)
    {
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
}

FText Number(int32 Value)
{
    return FText::AsNumber(Value);
}

float SafeRatio(float Value, float Maximum)
{
    return Maximum > 0.0f ? FMath::Clamp(Value / Maximum, 0.0f, 1.0f) : 0.0f;
}

bool SameItems(const TArray<FVaultHUDItem>& A, const TArray<FVaultHUDItem>& B)
{
    if (A.Num() != B.Num())
    {
        return false;
    }

    for (int32 Index = 0; Index < A.Num(); ++Index)
    {
        const FVaultHUDItem& Left = A[Index];
        const FVaultHUDItem& Right = B[Index];
        if (!Left.Label.EqualTo(Right.Label) || !Left.Detail.EqualTo(Right.Detail) ||
            Left.Quantity != Right.Quantity || Left.bEquipped != Right.bEquipped ||
            Left.bCanUse != Right.bCanUse || Left.bCanEquip != Right.bCanEquip ||
            Left.CategoryColor != Right.CategoryColor)
        {
            return false;
        }
    }
    return true;
}

FString ResolutionOption(FIntPoint Resolution)
{
    return FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y);
}
}

void UVaultWidgetAction::Bind(UVaultWidget* InWidget, UButton* Button, EVaultWidgetButton InAction, int32 InIndex)
{
    Widget = InWidget;
    Action = InAction;
    Index = InIndex;
    Button->OnClicked.AddUniqueDynamic(this, &UVaultWidgetAction::HandleClick);
}

void UVaultWidgetAction::HandleClick()
{
    if (UVaultWidget* Owner = Widget.Get())
    {
        Owner->HandleButton(Action, Index);
    }
}

void UVaultWidget::BindHUD(AVaultHUD* InHUD)
{
    HUD = InHUD;
}

void UVaultWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetIsFocusable(true);
    BindHUDTree();
    BuildMenu();
    BuildDefeatPrompt();
}

void UVaultWidget::BuildHUDTree(UWidgetTree& Tree)
{
    UCanvasPanel* HudRoot = Tree.ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HudRoot"));
    HudRoot->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Tree.RootWidget = HudRoot;

    UVerticalBox* Progress = Tree.ConstructWidget<UVerticalBox>();
    AddVertical(*Progress, MakeText(Tree, LOCTEXT("GameName", "符文地牢"), 20, Gold), 5.0f);
    UTextBlock* FloorLabel = MakeText(Tree, LOCTEXT("FloorPreview", "第 1 / 2 层"), 13, Accent, TEXT("FloorLabel"));
    AddVertical(*Progress, FloorLabel, 8.0f);
    UTextBlock* ObjectiveLabel = MakeText(Tree, LOCTEXT("ObjectivePreview", "拾取符文钥匙，开启内部闸门。"),
        14, Ink, TEXT("ObjectiveLabel"));
    ObjectiveLabel->SetWrapTextAt(280.0f);
    AddVertical(*Progress, ObjectiveLabel);
    Place(*HudRoot, MakePanel(Tree, PanelColor, FMargin(15.0f, 11.0f), Progress), {0.0, 0.0}, {0.0, 0.0}, {24.0, 24.0});

    UTextBlock* StatusLabel = MakeText(Tree, FText::GetEmpty(), 19, Accent, TEXT("StatusLabel"));
    StatusLabel->SetJustification(ETextJustify::Center);
    StatusLabel->SetShadowColorAndOpacity(FLinearColor::Black);
    StatusLabel->SetShadowOffset(FVector2D(1.0, 2.0));
    Place(*HudRoot, StatusLabel, {0.5, 0.0}, {0.5, 0.0}, {0.0, 32.0});

    UVerticalBox* Vitals = Tree.ConstructWidget<UVerticalBox>();
    const FText Names[] = { LOCTEXT("Health", "生命"), LOCTEXT("Mana", "法力"), LOCTEXT("Stamina", "耐力") };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
    {
        UHorizontalBox* Caption = Tree.ConstructWidget<UHorizontalBox>();
        AddHorizontal(*Caption, MakeText(Tree, Names[Index], 13, Ink), 20.0f, true);
        UTextBlock* Value = MakeText(Tree, FText::FromString(TEXT("100 / 100")), 12, Muted, StatValueNames[Index]);
        AddHorizontal(*Caption, Value);
        AddVertical(*Vitals, Caption, 3.0f);

        UProgressBar* Bar = Tree.ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), StatBarNames[Index]);
        Bar->SetFillColorAndOpacity(VitalsColors[Index]);
        Bar->SetPercent(1.0f);
        USizeBox* Meter = Tree.ConstructWidget<USizeBox>();
        Meter->SetWidthOverride(236.0f);
        Meter->SetHeightOverride(7.0f);
        Meter->AddChild(Bar);
        AddVertical(*Vitals, Meter, Index < 2 ? 9.0f : 0.0f);
    }
    Place(*HudRoot, MakePanel(Tree, PanelColor, FMargin(14.0f, 11.0f), Vitals), {0.0, 1.0}, {0.0, 1.0}, {24.0, -24.0});

    UVerticalBox* SkillParent = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SkillParent"));
    Place(*HudRoot, MakePanel(Tree, PanelColor, FMargin(14.0f, 11.0f), SkillParent), {1.0, 1.0}, {1.0, 1.0}, {-24.0, -24.0});

    UTextBlock* ControlsLabel = MakeText(Tree, LOCTEXT("Controls",
        "WASD 移动   鼠标 转视角   空格 跳跃   Shift 奔跑   V 蹲伏   G 拾取\n左键 / 右键 攻击   Tab 物品栏   M 地图   C 角色   Esc 设置"),
        15, Ink, TEXT("ControlsLabel"));
    ControlsLabel->SetJustification(ETextJustify::Center);
    ControlsLabel->SetShadowColorAndOpacity(FLinearColor::Black);
    ControlsLabel->SetShadowOffset(FVector2D(1.0, 1.0));
    Place(*HudRoot, MakePanel(Tree, PanelColor, FMargin(12.0f, 5.0f), ControlsLabel), {0.5, 1.0}, {0.5, 1.0}, {0.0, -25.0});
}

void UVaultWidget::BindHUDTree()
{
    bDesignerBindings = HudRoot && FloorLabel && ObjectiveLabel && StatusLabel && ControlsLabel && SkillParent;
    if (!WidgetTree->RootWidget)
    {
        BuildHUDTree(*WidgetTree);
    }

    // 设计器蓝图由 BindWidget 赋值。原生类通过相同名称找到回退控件。
    HudRoot = HudRoot ? HudRoot.Get() : Cast<UCanvasPanel>(WidgetTree->RootWidget);
    if (!HudRoot)
    {
        return;
    }
    WidgetTree->ForEachWidget([](UWidget* Widget)
    {
        if (UTextBlock* Label = Cast<UTextBlock>(Widget))
        {
            FSlateFontInfo Font = Label->GetFont();
            if (!Font.FontObject && !Font.CompositeFont.IsValid())
            {
                // Slate 的原生复合字体指针不会随蓝图控件序列化。
                Font.CompositeFont = FCoreStyle::GetDefaultFont();
                Label->SetFont(Font);
            }
        }
    });
    FloorLabel = FloorLabel ? FloorLabel.Get() : WidgetTree->FindWidget<UTextBlock>(TEXT("FloorLabel"));
    ObjectiveLabel = ObjectiveLabel ? ObjectiveLabel.Get() : WidgetTree->FindWidget<UTextBlock>(TEXT("ObjectiveLabel"));
    StatusLabel = StatusLabel ? StatusLabel.Get() : WidgetTree->FindWidget<UTextBlock>(TEXT("StatusLabel"));
    ControlsLabel = ControlsLabel ? ControlsLabel.Get() : WidgetTree->FindWidget<UTextBlock>(TEXT("ControlsLabel"));
    SkillParent = SkillParent ? SkillParent.Get() : WidgetTree->FindWidget<UVerticalBox>(TEXT("SkillParent"));
    if (!SkillParent)
    {
        SkillParent = WidgetTree->ConstructWidget<UVerticalBox>();
        Place(*HudRoot, SkillParent, {1.0, 1.0}, {1.0, 1.0}, {-24.0, -24.0});
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(StatBarNames); ++Index)
    {
        StatBars.Add(WidgetTree->FindWidget<UProgressBar>(StatBarNames[Index]));
        StatValues.Add(WidgetTree->FindWidget<UTextBlock>(StatValueNames[Index]));
    }
    HealthFeedback = MakeText(*WidgetTree, FText::GetEmpty(), 28, VitalsColors[0]);
    HealthFeedback->SetVisibility(ESlateVisibility::Collapsed);
    HealthFeedback->SetShadowColorAndOpacity(FLinearColor::Black);
    HealthFeedback->SetShadowOffset(FVector2D(2.0, 2.0));
    Place(*HudRoot, HealthFeedback, {0.43, 0.5}, {0.5, 0.5}, {0.0, 0.0})->SetZOrder(2);
}

void UVaultWidget::BuildMenu()
{
    if (!HudRoot)
    {
        return;
    }
    UVerticalBox* Shell = WidgetTree->ConstructWidget<UVerticalBox>();
    UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    MenuTitle = MakeText(*WidgetTree, LOCTEXT("Journal", "探索日志"), 23, Gold);
    AddHorizontal(*Header, MenuTitle, 16.0f, true);
    CloseButton = MakeButton(LOCTEXT("Resume", "返回游戏"), EVaultWidgetButton::Close);
    AddHorizontal(*Header, CloseButton);
    AddVertical(*Shell, Header, 14.0f);

    UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
    AddHorizontal(*Tabs, MakeButton(LOCTEXT("TabPack", "物品栏"), EVaultWidgetButton::Inventory), 8.0f);
    AddHorizontal(*Tabs, MakeButton(LOCTEXT("TabMap", "地图"), EVaultWidgetButton::Map), 8.0f);
    AddHorizontal(*Tabs, MakeButton(LOCTEXT("TabCharacter", "角色"), EVaultWidgetButton::Character), 8.0f);
    AddHorizontal(*Tabs, MakeButton(LOCTEXT("TabSettings", "设置"), EVaultWidgetButton::Settings));
    AddVertical(*Shell, Tabs, 14.0f);

    MenuBody = WidgetTree->ConstructWidget<UScrollBox>();
    USizeBox* BodySize = WidgetTree->ConstructWidget<USizeBox>();
    BodySize->SetWidthOverride(720.0f);
    BodySize->SetHeightOverride(376.0f);
    BodySize->AddChild(MenuBody);
    AddVertical(*Shell, BodySize, 12.0f);
    MenuStatus = MakeText(*WidgetTree, FText::GetEmpty(), 13, Accent);
    MenuStatus->SetWrapTextAt(710.0f);
    AddVertical(*Shell, MenuStatus);

    MenuRoot = MakePanel(*WidgetTree, PanelColor.CopyWithNewOpacity(0.98f), FMargin(22.0f), Shell);
    Place(*HudRoot, MenuRoot, {0.5, 0.5}, {0.5, 0.5}, {0.0, 0.0})->SetZOrder(5);
    MenuRoot->SetVisibility(ESlateVisibility::Collapsed);
}

void UVaultWidget::BuildDefeatPrompt()
{
    if (!HudRoot)
    {
        return;
    }
    UCanvasPanel* Overlay = WidgetTree->ConstructWidget<UCanvasPanel>();
    UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    UTextBlock* Title = MakeText(*WidgetTree, LOCTEXT("DefeatTitle", "队伍阵亡"), 34, Gold);
    Title->SetJustification(ETextJustify::Center);
    AddVertical(*Content, Title, 14.0f);

    DefeatInstructions = MakeText(*WidgetTree, FText::GetEmpty(), 17, Ink);
    DefeatInstructions->SetWrapTextAt(460.0f);
    DefeatInstructions->SetJustification(ETextJustify::Center);
    AddVertical(*Content, DefeatInstructions, 16.0f);

    UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
    DefeatRetry = MakeButton(LOCTEXT("DefeatRetry", "重新开始"), EVaultWidgetButton::Restart);
    DefeatLoad = MakeButton(LOCTEXT("DefeatLoad", "读取检查点"), EVaultWidgetButton::Load);
    DefeatExit = MakeButton(LOCTEXT("DefeatExit", "退出游戏"), EVaultWidgetButton::Exit);
    DefeatRetry->SetBackgroundColor(FLinearColor(0.05f, 0.32f, 0.26f));
    for (UButton* Button : { DefeatRetry.Get(), DefeatLoad.Get(), DefeatExit.Get() })
    {
        CastChecked<UButtonSlot>(Button->GetContent()->Slot)->SetPadding(FMargin(12.0f, 14.0f));
        AddHorizontal(*Buttons, Button, Button == DefeatExit ? 0.0f : 9.0f, true);
    }
    AddVertical(*Content, Buttons, 12.0f);

    DefeatFeedback = MakeText(*WidgetTree, FText::GetEmpty(), 15, Accent);
    DefeatFeedback->SetMinDesiredWidth(440.0f);
    DefeatFeedback->SetWrapTextAt(460.0f);
    DefeatFeedback->SetJustification(ETextJustify::Center);
    AddVertical(*Content, DefeatFeedback);

    UBorder* Card = MakePanel(*WidgetTree, PanelColor.CopyWithNewOpacity(1.0f), FMargin(30.0f, 24.0f), Content);
    Place(*Overlay, Card, {0.5, 0.5}, {0.5, 0.5}, {0.0, 0.0});
    DefeatRoot = MakePanel(*WidgetTree, FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), FMargin(0.0f), Overlay);
    UCanvasPanelSlot* OverlaySlot = HudRoot->AddChildToCanvas(DefeatRoot);
    OverlaySlot->SetAnchors(FAnchors(0.0, 0.0, 1.0, 1.0));
    OverlaySlot->SetOffsets(FMargin(0.0f));
    OverlaySlot->SetZOrder(10);
    DefeatRoot->SetVisibility(ESlateVisibility::Collapsed);
}

UButton* UVaultWidget::MakeButton(const FText& Label, EVaultWidgetButton Action, int32 Index, bool bMenuBody)
{
    UButton* Button = WidgetTree->ConstructWidget<UButton>();
    Button->SetBackgroundColor(FLinearColor(0.065f, 0.19f, 0.26f));
    Button->SetContent(MakeText(*WidgetTree, Label, 14, Ink));
    if (auto* Cell = Cast<UButtonSlot>(Button->GetContent()->Slot))
        Cell->SetPadding(FMargin(12.f, 8.f));
    UVaultWidgetAction* Binding = NewObject<UVaultWidgetAction>(this);
    Binding->Bind(this, Button, Action, Index);
    (bMenuBody ? MenuBodyActions : Actions).Add(Binding);
    return Button;
}

void UVaultWidget::Present(const FVaultHUDSnapshot& NewSnapshot)
{
    if (HealthFeedback && Snapshot.PawnInstanceId != 0 && Snapshot.PawnInstanceId == NewSnapshot.PawnInstanceId &&
        FMath::IsNearlyEqual(Snapshot.MaxHealth, NewSnapshot.MaxHealth) && Snapshot.Health > 0.0f)
    {
        const float Change = NewSnapshot.Health - Snapshot.Health;
        if (FMath::Abs(Change) >= 0.5f && !NewSnapshot.bRunFailed)
        {
            ShowHealthChange(Change);
        }
    }
    Snapshot = NewSnapshot;
    if (!HudRoot)
    {
        return;
    }

    UpdateStats();
    UpdateSkills();
    UpdateDefeatPrompt();
    if (IsMenuOpen())
    {
        PresentMenu(false);
    }
}

void UVaultWidget::ShowHealthChange(float Amount)
{
    SetText(HealthFeedback, FText::Format(Amount < 0.0f ? LOCTEXT("DamageNumber", "−{0}") : LOCTEXT("HealNumber", "+{0}"),
        Number(FMath::RoundToInt(FMath::Abs(Amount)))));
    HealthFeedback->SetColorAndOpacity(FSlateColor(Amount < 0.0f ? VitalsColors[0] : VitalsColors[2]));
    HealthFeedback->SetRenderOpacity(1.0f);
    HealthFeedback->SetRenderTranslation(FVector2D::ZeroVector);
    HealthFeedback->SetVisibility(ESlateVisibility::HitTestInvisible);
    HealthFeedbackRemaining = HealthFeedbackDuration;
}

void UVaultWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (HealthFeedbackRemaining > 0.0f)
    {
        HealthFeedbackRemaining = FMath::Max(0.0f, HealthFeedbackRemaining - InDeltaTime);
        const float Progress = 1.0f - HealthFeedbackRemaining / HealthFeedbackDuration;
        HealthFeedback->SetRenderTranslation(FVector2D(0.0f, -56.0f * Progress));
        HealthFeedback->SetRenderOpacity(1.0f - Progress * Progress);
        if (HealthFeedbackRemaining <= 0.0f)
        {
            HealthFeedback->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UVaultWidget::UpdateStats()
{
    const FText FloorText = Snapshot.MaxFloor > 0
        ? FText::Format(LOCTEXT("FloorRange", "第 {0} / {1} 层"), Number(Snapshot.Floor), Number(Snapshot.MaxFloor))
        : FText::Format(LOCTEXT("FloorOnly", "第 {0} 层"), Number(Snapshot.Floor));
    SetText(FloorLabel, FText::Format(LOCTEXT("FloorAndScore", "{0}  ·  队伍得分 {1}"), FloorText, Number(Snapshot.TeamScore)));

    FText Objective = Snapshot.Objective;
    if (Objective.IsEmpty())
    {
        if (Snapshot.bRunWon)
        {
            Objective = LOCTEXT("WonObjective", "地牢已经清理完毕。");
        }
        else if (Snapshot.bExitOpen)
        {
            Objective = LOCTEXT("ExitObjective", "前往已经开启的出口。");
        }
        else
        {
            Objective = FText::Format(
                LOCTEXT("EnemiesObjective", "剩余敌人 {0}\n队伍得分 {1}"),
                Number(Snapshot.EnemiesRemaining), Number(Snapshot.TeamScore));
        }
    }
    SetText(ObjectiveLabel, Objective);
    SetText(StatusLabel, Snapshot.bRunFailed ? FText::GetEmpty() :
        (Snapshot.bRunWon ? LOCTEXT("RunWon", "探索完成") : Snapshot.Status));

    const float Values[] = { Snapshot.Health, Snapshot.Mana, Snapshot.Stamina };
    const float Limits[] = { Snapshot.MaxHealth, Snapshot.MaxMana, Snapshot.MaxStamina };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Values); ++Index)
    {
        if (UProgressBar* Bar = StatBars[Index])
        {
            Bar->SetPercent(SafeRatio(Values[Index], Limits[Index]));
        }
        SetText(StatValues[Index], FText::Format(LOCTEXT("MeterValue", "{0} / {1}"),
            Number(FMath::RoundToInt(Values[Index])), Number(FMath::RoundToInt(Limits[Index]))));
    }
}

void UVaultWidget::UpdateSkills()
{
    if (SkillLabels.Num() != Snapshot.Skills.Num())
    {
        SkillParent->ClearChildren();
        SkillLabels.Reset();
        SkillTimes.Reset();
        SkillBars.Reset();
        if (!Snapshot.Skills.IsEmpty())
        {
            AddVertical(*SkillParent, MakeText(*WidgetTree, LOCTEXT("Abilities", "技能"), 12, Muted), 8.0f);
        }
        for (int32 Index = 0; Index < Snapshot.Skills.Num(); ++Index)
        {
            UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
            UTextBlock* Label = MakeText(*WidgetTree, FText::GetEmpty(), 13, Ink);
            UTextBlock* Time = MakeText(*WidgetTree, FText::GetEmpty(), 12, Accent);
            AddHorizontal(*Row, Label, 15.0f, true);
            AddHorizontal(*Row, Time);
            AddVertical(*SkillParent, Row, 2.0f);

            UProgressBar* Meter = WidgetTree->ConstructWidget<UProgressBar>();
            Meter->SetFillColorAndOpacity(FLinearColor(0.24f, 0.61f, 0.57f));
            USizeBox* MeterBox = WidgetTree->ConstructWidget<USizeBox>();
            MeterBox->SetWidthOverride(190.0f);
            MeterBox->SetHeightOverride(4.0f);
            MeterBox->AddChild(Meter);
            AddVertical(*SkillParent, MeterBox, 5.0f);
            SkillLabels.Add(Label);
            SkillTimes.Add(Time);
            SkillBars.Add(Meter);
        }
    }

    FNumberFormattingOptions ClockFormat;
    ClockFormat.SetMinimumFractionalDigits(1);
    ClockFormat.SetMaximumFractionalDigits(1);
    for (int32 Index = 0; Index < Snapshot.Skills.Num(); ++Index)
    {
        const FVaultHUDSkill& Skill = Snapshot.Skills[Index];
        SetText(SkillLabels[Index], FText::Format(LOCTEXT("SkillLabel", "{0}  {1}"), Skill.Key, Skill.Label));
        SetText(SkillTimes[Index], Skill.CooldownRemaining > 0.05f
            ? FText::Format(LOCTEXT("Seconds", "{0} 秒"), FText::AsNumber(Skill.CooldownRemaining, &ClockFormat))
            : LOCTEXT("Ready", "冷却完毕"));
        SkillBars[Index]->SetPercent(1.0f - SafeRatio(Skill.CooldownRemaining, Skill.CooldownDuration));
    }
}

bool UVaultWidget::IsMenuOpen() const
{
    return MenuRoot && MenuRoot->GetVisibility() != ESlateVisibility::Collapsed;
}

bool UVaultWidget::IsDefeatPromptOpen() const
{
    return DefeatRoot && DefeatRoot->GetVisibility() != ESlateVisibility::Collapsed;
}

void UVaultWidget::UpdateDefeatPrompt()
{
    const bool bWasOpen = IsDefeatPromptOpen();
    if (ControlsLabel)
    {
        UWidget* ControlsPanel = ControlsLabel->GetParent();
        (ControlsPanel ? ControlsPanel : ControlsLabel.Get())->SetVisibility(
            Snapshot.bRunFailed ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    }
    if (!Snapshot.bRunFailed)
    {
        if (bWasOpen)
        {
            DefeatRoot->SetVisibility(ESlateVisibility::Collapsed);
            UpdateModalInput();
        }
        return;
    }

    if (!bWasOpen)
    {
        MenuRoot->SetVisibility(ESlateVisibility::Collapsed);
        UpdateStandalonePause();
        DefeatRoot->SetVisibility(ESlateVisibility::Visible);
    }
    APlayerController* PC = GetOwningPlayer();
    const bool bFocusNeedsUpdate = !bWasOpen || (PC &&
        ((!Snapshot.bCanManageRun && DefeatRetry->HasUserFocus(PC)) ||
         (!Snapshot.bCanLoadCheckpoint && DefeatLoad->HasUserFocus(PC))));
    DefeatRetry->SetVisibility(Snapshot.bCanManageRun ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    DefeatLoad->SetVisibility(Snapshot.bCanLoadCheckpoint ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    SetText(DefeatInstructions, Snapshot.bCanLoadCheckpoint
        ? FText::Format(FText::FromString(TEXT("重新开始将返回第一层。\n当前选择 {0}，按 F6 切换存档。")),
            Snapshot.SaveSlot == UVaultSaveSubsystem::AutoSlot ? FText::FromString(TEXT("自动存档")) :
            FText::FromString(FString::Printf(TEXT("手动槽 %d"), Snapshot.SaveSlot)))
        : Snapshot.bCanManageRun
            ? LOCTEXT("DefeatHostInstructions", "重新开始将重置全队的探索进度。")
            : LOCTEXT("DefeatGuestInstructions", "等待房主为全队重新开始。"));
    SetText(DefeatFeedback, Snapshot.DefeatFeedback);
    if (bFocusNeedsUpdate)
    {
        UpdateModalInput(Snapshot.bCanManageRun ? DefeatRetry.Get() : DefeatExit.Get());
    }
}

#if !UE_BUILD_SHIPPING
bool UVaultWidget::ActivateDefeatRetryForTest()
{
    if (!IsDefeatPromptOpen() || !DefeatRetry->IsVisible())
    {
        return false;
    }
    DefeatRetry->OnClicked.Broadcast();
    return true;
}
#endif

void UVaultWidget::UpdateModalInput(UWidget* WidgetToFocus)
{
    APlayerController* PC = GetOwningPlayer();
    if (!PC || !PC->GetWorld())
    {
        return;
    }
    if (IsMenuOpen() || IsDefeatPromptOpen())
    {
        if (!bOwnsModalInput)
        {
            PC->SetIgnoreMoveInput(true);
            PC->SetIgnoreLookInput(true);
            bOwnsModalInput = true;
        }
        if (WidgetToFocus)
        {
            PC->SetShowMouseCursor(true);
            FInputModeGameAndUI Input;
            Input.SetWidgetToFocus(WidgetToFocus->TakeWidget());
            Input.SetHideCursorDuringCapture(false);
            Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Input);
        }
        return;
    }
    if (bOwnsModalInput)
    {
        PC->SetIgnoreMoveInput(false);
        PC->SetIgnoreLookInput(false);
        bOwnsModalInput = false;
        PC->SetShowMouseCursor(false);
        FInputModeGameOnly Input;
        Input.SetConsumeCaptureMouseDown(false);
        PC->SetInputMode(Input);
    }
}

void UVaultWidget::OpenMenu(EVaultMenuPanel Panel)
{
    if (IsDefeatPromptOpen())
    {
        return;
    }
    const bool bWasOpen = IsMenuOpen();
    MenuPanel = Panel;
    MenuRoot->SetVisibility(ESlateVisibility::Visible);
    if (!bWasOpen)
    {
        UpdateModalInput(CloseButton);
    }
    UpdateStandalonePause();
    PresentMenu(true);
}

void UVaultWidget::UpdateStandalonePause()
{
    APlayerController* PC = GetOwningPlayer();
    if (!PC || !PC->GetWorld() || PC->GetNetMode() != NM_Standalone)
    {
        bPausedByJournal = false;
        return;
    }

    const bool bWantsPause = IsMenuOpen() && (MenuPanel == EVaultMenuPanel::Settings || MenuPanel == EVaultMenuPanel::FrontPage);
    if (bWantsPause && !PC->IsPaused())
    {
        bPausedByJournal = PC->SetPause(true);
    }
    else if (!bWantsPause && bPausedByJournal)
    {
        PC->SetPause(false);
        bPausedByJournal = false;
    }
}

void UVaultWidget::CloseMenu()
{
    if (IsMenuOpen())
    {
        MenuRoot->SetVisibility(ESlateVisibility::Collapsed);
        UpdateStandalonePause();
        UpdateModalInput();
    }
}

void UVaultWidget::ResetPanels()
{
    if (DefeatRoot)
    {
        DefeatRoot->SetVisibility(ESlateVisibility::Collapsed);
    }
    CloseMenu();
    UpdateModalInput();
}

FReply UVaultWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (IsDefeatPromptOpen() && Snapshot.bCanLoadCheckpoint && Event.GetKey() == EKeys::F6)
    {
        if (!Event.IsRepeat()) HandleButton(EVaultWidgetButton::CycleSaveSlot, INDEX_NONE);
        return FReply::Handled();
    }
    if (IsDefeatPromptOpen() && Event.GetKey() == EKeys::Escape)
    {
        return FReply::Handled();
    }
    if (IsMenuOpen() && (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Tab))
    {
        CloseMenu();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UVaultWidget::PresentMenu(bool bForceRebuild)
{
    if (bForceRebuild)
    {
        ClearMenuBody();
        MenuBody->ScrollToStart();
        MapCanvas = nullptr;
        MapGate.Reset();
        MapLabels.Reset();
        CharacterText = nullptr;
        SettingsText = nullptr;
        UpdateMenuStatus(FText::GetEmpty());
    }

    switch (MenuPanel)
    {
        case EVaultMenuPanel::Inventory:
            SetText(MenuTitle, LOCTEXT("TitlePack", "物品栏"));
            if (bForceRebuild || !SameItems(Snapshot.Items, RenderedItems))
            {
                RebuildInventory();
            }
            break;
        case EVaultMenuPanel::Map:
            SetText(MenuTitle, LOCTEXT("TitleMap", "地牢地图"));
            RenderMap();
            break;
        case EVaultMenuPanel::Character:
            SetText(MenuTitle, LOCTEXT("TitleCharacter", "角色"));
            RenderCharacter();
            break;
        case EVaultMenuPanel::Settings:
            SetText(MenuTitle, LOCTEXT("TitleSettings", "设置"));
            if (bForceRebuild)
            {
                RenderSettings();
            }
            SetText(SettingsText, FText::Format(LOCTEXT("SettingsSummary", "视角灵敏度 {0}%    总音量 {1}%    {2}"),
                Number(Snapshot.SensitivityPercent), Number(Snapshot.VolumePercent),
                Snapshot.SaveSlot == UVaultSaveSubsystem::AutoSlot ? LOCTEXT("AutoSlot", "自动存档（只读）") :
                    FText::Format(LOCTEXT("ManualSlot", "手动槽 {0}"), Number(Snapshot.SaveSlot))));
            if (!Snapshot.DefeatFeedback.IsEmpty())
            {
                UpdateMenuStatus(Snapshot.DefeatFeedback);
            }
            break;
        case EVaultMenuPanel::FrontPage:
            SetText(MenuTitle, LOCTEXT("TitleFrontPage", "主菜单"));
            if (bForceRebuild)
            {
                RenderFrontPage();
            }
            break;
    }
}

void UVaultWidget::ClearMenuBody()
{
    APlayerController* PC = GetOwningPlayer();
    if (PC && MenuBody->HasUserFocusedDescendants(PC))
    {
        CloseButton->SetUserFocus(PC);
    }
    MenuBody->ClearChildren();
    MenuBodyActions.Reset();
}

void UVaultWidget::RebuildInventory()
{
    ClearMenuBody();
    RenderedItems = Snapshot.Items;
    if (RenderedItems.IsEmpty())
    {
        MenuBody->AddChild(MakeText(*WidgetTree, LOCTEXT("EmptyPack", "物品栏是空的。"), 15, Muted));
        return;
    }

    UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>();
    Grid->SetMinDesiredSlotWidth(265.0f);
    Grid->SetSlotPadding(FMargin(3.0f));
    MenuBody->AddChild(Grid);
    constexpr int32 Columns = 2;
    for (int32 Index = 0; Index < RenderedItems.Num(); ++Index)
    {
        const FVaultHUDItem& Item = RenderedItems[Index];
        UVerticalBox* Copy = WidgetTree->ConstructWidget<UVerticalBox>();
        const FText Name = FText::Format(LOCTEXT("ItemLabel", "{0}  ×{1}"), Item.Label, Number(Item.Quantity));
        AddVertical(*Copy, MakeText(*WidgetTree, Name, 15, Item.CategoryColor), 3.0f);
        UTextBlock* Detail = MakeText(*WidgetTree, Item.Detail, 12, Muted);
        Detail->SetWrapTextAt(223.0f);
        AddVertical(*Copy, Detail, 6.0f);
        UHorizontalBox* ActionsRow = WidgetTree->ConstructWidget<UHorizontalBox>();

        if (Item.bCanUse)
        {
            AddHorizontal(*ActionsRow, MakeButton(LOCTEXT("UseItem", "使用"), EVaultWidgetButton::Use, Index, true), 6.0f);
        }
        if (Item.bCanEquip)
        {
            AddHorizontal(*ActionsRow, MakeButton(Item.bEquipped ? LOCTEXT("UnequipItem", "卸下") :
                LOCTEXT("EquipItem", "装备"), EVaultWidgetButton::Equip, Index, true));
        }
        if (Item.bEquipped)
        {
            AddHorizontal(*ActionsRow, MakeText(*WidgetTree, LOCTEXT("Equipped", "  已装备"), 12, Accent));
        }
        AddVertical(*Copy, ActionsRow);
        UBorder* Card = MakePanel(*WidgetTree, Item.CategoryColor.CopyWithNewOpacity(0.6f), FMargin(1.0f),
            MakePanel(*WidgetTree, RowColor, FMargin(11.0f, 9.0f), Copy));
        Grid->AddChildToUniformGrid(Card, Index / Columns, Index % Columns);
    }
}

void UVaultWidget::RenderMap()
{
    if (!MapCanvas)
    {
        MapCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
        USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
        Box->SetWidthOverride(MapSize.X + MapInset.X * 2.0);
        Box->SetHeightOverride(MapSize.Y + MapInset.Y * 2.0);
        Box->AddChild(MapCanvas);
        UBorder* MapPanel = MakePanel(*WidgetTree, RowColor, FMargin(5.0f), Box);
        MapPanel->SetHorizontalAlignment(HAlign_Center);
        MenuBody->AddChild(MapPanel);

        // 平面参考使用与关卡边界相同的比例。分隔墙留出中央符文门。
        constexpr double GateTop = 0.377;
        constexpr double GateBottom = 0.623;
        const FLinearColor Wall(0.26f, 0.38f, 0.49f);
        PlaceMapWall(*WidgetTree, *MapCanvas, {0.0, 0.0}, {1.0, 0.0}, Wall);
        PlaceMapWall(*WidgetTree, *MapCanvas, {1.0, 0.0}, {1.0, 1.0}, Wall);
        PlaceMapWall(*WidgetTree, *MapCanvas, {0.0, 1.0}, {1.0, 1.0}, Wall);
        PlaceMapWall(*WidgetTree, *MapCanvas, {0.0, 0.0}, {0.0, 1.0}, Wall);
        PlaceMapWall(*WidgetTree, *MapCanvas, {0.5, 0.0}, {0.5, GateTop}, Wall);
        PlaceMapWall(*WidgetTree, *MapCanvas, {0.5, GateBottom}, {0.5, 1.0}, Wall);
        MapGate = PlaceMapWall(*WidgetTree, *MapCanvas, {0.5, GateTop}, {0.5, GateBottom}, Gold);
    }
    if (UBorder* Gate = MapGate.Get())
    {
        Gate->SetVisibility(Snapshot.bHasKey ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    }

    if (MapLabels.Num() != Snapshot.MapMarkers.Num())
    {
        for (UTextBlock* Label : MapLabels)
        {
            Label->RemoveFromParent();
        }
        MapLabels.Reset();
        for (int32 Index = 0; Index < Snapshot.MapMarkers.Num(); ++Index)
        {
            UTextBlock* Label = MakeText(*WidgetTree, FText::GetEmpty(), 12, Ink);
            Place(*MapCanvas, Label, {0.0, 0.0}, {0.5, 0.5}, {0.0, 0.0});
            MapLabels.Add(Label);
        }
    }

    for (int32 Index = 0; Index < Snapshot.MapMarkers.Num(); ++Index)
    {
        const FVaultHUDMapMarker& Marker = Snapshot.MapMarkers[Index];
        UTextBlock* Label = MapLabels[Index];
        const FVector2D Position(
            MapInset.X + FMath::Clamp(Marker.Position.X, 0.0, 1.0) * MapSize.X,
            MapInset.Y + FMath::Clamp(Marker.Position.Y, 0.0, 1.0) * MapSize.Y);
        CastChecked<UCanvasPanelSlot>(Label->Slot)->SetPosition(Position);
        Label->SetColorAndOpacity(FSlateColor(Marker.Color));
        SetText(Label, FText::Format(LOCTEXT("MapMarker", "◆ {0}"), Marker.Label));
    }

    UpdateMenuStatus(Snapshot.MapMarkers.IsEmpty()
        ? LOCTEXT("MapUndiscovered", "探索本层以发现地图标记。")
        : FText::Format(LOCTEXT("MapStats", "剩余敌人 {0}     {1}"),
            Number(Snapshot.EnemiesRemaining),
            Snapshot.bExitOpen ? LOCTEXT("GateOpen", "出口已开启") : LOCTEXT("GateClosed", "出口已锁定")));
}

void UVaultWidget::RenderCharacter()
{
    if (!CharacterText)
    {
        CharacterText = MakeText(*WidgetTree, FText::GetEmpty(), 16, Ink);
        UVerticalBox* Character = WidgetTree->ConstructWidget<UVerticalBox>();
        AddVertical(*Character, CharacterText, 13.0f);
        UHorizontalBox* Upgrades = WidgetTree->ConstructWidget<UHorizontalBox>();
        AddHorizontal(*Upgrades, MakeButton(LOCTEXT("SpendStrength", "+ 力量"), EVaultWidgetButton::AllocateStrength, INDEX_NONE, true), 7.0f);
        AddHorizontal(*Upgrades, MakeButton(LOCTEXT("SpendVitality", "+ 体质"), EVaultWidgetButton::AllocateVitality, INDEX_NONE, true), 7.0f);
        AddHorizontal(*Upgrades, MakeButton(LOCTEXT("SpendDefense", "+ 防御"), EVaultWidgetButton::AllocateDefense, INDEX_NONE, true));
        AddVertical(*Character, Upgrades, 12.f);
        AddVertical(*Character, MakeText(*WidgetTree, FText::FromString(TEXT("获得经验前可在起始区域更换职业")), 14, Muted), 7.f);
        UHorizontalBox* Choices = WidgetTree->ConstructWidget<UHorizontalBox>();
        AddHorizontal(*Choices, MakeButton(FText::FromString(TEXT("探索者 · 均衡")), EVaultWidgetButton::ChooseProfession, 0, true), 7.f);
        AddHorizontal(*Choices, MakeButton(FText::FromString(TEXT("守卫 · 减伤")), EVaultWidgetButton::ChooseProfession, 1, true), 7.f);
        AddHorizontal(*Choices, MakeButton(FText::FromString(TEXT("术士 · 增伤")), EVaultWidgetButton::ChooseProfession, 2, true));
        AddVertical(*Character, Choices);
        MenuBody->AddChild(MakePanel(*WidgetTree, RowColor, FMargin(15.0f), Character));
    }

    SetText(CharacterText, FText::Format(
        LOCTEXT("CharacterSheet", "{9}     等级  {0}\n经验  {1}\n金币  {2}\n\n生命  {3} / {4}\n法力  {5} / {6}\n耐力  {7} / {8}"),
        Number(Snapshot.Level), Number(Snapshot.Experience), Number(Snapshot.Gold),
        Number(FMath::RoundToInt(Snapshot.Health)), Number(FMath::RoundToInt(Snapshot.MaxHealth)),
        Number(FMath::RoundToInt(Snapshot.Mana)), Number(FMath::RoundToInt(Snapshot.MaxMana)),
        Number(FMath::RoundToInt(Snapshot.Stamina)), Number(FMath::RoundToInt(Snapshot.MaxStamina)), Snapshot.Profession));
    UpdateMenuStatus(FText::Format(LOCTEXT("Attributes", "可分配点数 {0}     力量 {1}   体质 {2}   防御 {3}"),
        Number(Snapshot.AvailablePoints), Number(Snapshot.Strength), Number(Snapshot.Vitality), Number(Snapshot.Defense)));
}

void UVaultWidget::RenderSettings()
{
    UVerticalBox* Settings = WidgetTree->ConstructWidget<UVerticalBox>();
    SettingsText = MakeText(*WidgetTree, LOCTEXT("DisplayControls", "显示设置"), 15, Ink);
    AddVertical(*Settings, SettingsText, 7.0f);
    UHorizontalBox* DisplayRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    AddHorizontal(*DisplayRow, MakeButton(LOCTEXT("Fullscreen", "切换窗口模式"), EVaultWidgetButton::Fullscreen, INDEX_NONE, true), 8.0f);
    AddHorizontal(*DisplayRow, MakeButton(LOCTEXT("VSync", "切换垂直同步"), EVaultWidgetButton::ToggleVSync, INDEX_NONE, true), 10.0f);
    AddHorizontal(*DisplayRow, MakeText(*WidgetTree, LOCTEXT("Resolution", "分辨率"), 13, Ink), 7.0f);
    UComboBoxString* Resolutions = WidgetTree->ConstructWidget<UComboBoxString>();
    if (UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings())
    {
        TArray<FIntPoint> Sizes;
        UKismetSystemLibrary::GetConvenientWindowedResolutions(Sizes);
        Sizes.AddUnique(UserSettings->GetScreenResolution());
        Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
        for (const FIntPoint Size : Sizes)
        {
            Resolutions->AddOption(ResolutionOption(Size));
        }
        Resolutions->SetSelectedOption(ResolutionOption(UserSettings->GetScreenResolution()));
    }
    Resolutions->OnSelectionChanged.AddUniqueDynamic(this, &UVaultWidget::OnResolutionChanged);
    AddHorizontal(*DisplayRow, Resolutions, 0.0f, true);
    AddVertical(*Settings, DisplayRow, 11.0f);
    UHorizontalBox* SensitivityRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    AddHorizontal(*SensitivityRow, MakeButton(LOCTEXT("LowerSense", "降低灵敏度"), EVaultWidgetButton::LowerSensitivity, INDEX_NONE, true), 8.0f);
    AddHorizontal(*SensitivityRow, MakeButton(LOCTEXT("RaiseSense", "提高灵敏度"), EVaultWidgetButton::RaiseSensitivity, INDEX_NONE, true));
    AddHorizontal(*SensitivityRow, MakeButton(FText::FromString(TEXT("互换 Q / R 技能")), EVaultWidgetButton::SwapSpells, INDEX_NONE, true));
    AddVertical(*Settings, SensitivityRow, 16.0f);

    UHorizontalBox* AudioRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    AddHorizontal(*AudioRow, MakeText(*WidgetTree, LOCTEXT("MasterVolume", "总音量"), 13, Ink), 12.0f);
    VolumeSlider = WidgetTree->ConstructWidget<USlider>();
    VolumeSlider->SetStepSize(0.05f);
    VolumeSlider->SetValue(Snapshot.VolumePercent / 100.f);
    VolumeSlider->OnValueChanged.AddUniqueDynamic(this, &UVaultWidget::OnVolumeChanged);
    AddHorizontal(*AudioRow, VolumeSlider, 0.0f, true);
    AddVertical(*Settings, AudioRow, 15.0f);

    AddVertical(*Settings, MakeText(*WidgetTree, LOCTEXT("Session", "探索进度    F5 保存 / F6 换槽 / F9 读取"), 15, Ink), 7.0f);
    UHorizontalBox* ProgressRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    AddHorizontal(*ProgressRow, MakeButton(LOCTEXT("CycleSaveSlot", "切换槽位"), EVaultWidgetButton::CycleSaveSlot, INDEX_NONE, true), 8.0f);
    AddHorizontal(*ProgressRow, MakeButton(LOCTEXT("Save", "保存检查点"), EVaultWidgetButton::Save, INDEX_NONE, true), 8.0f);
    AddHorizontal(*ProgressRow, MakeButton(LOCTEXT("Load", "读取检查点"), EVaultWidgetButton::Load, INDEX_NONE, true), 8.0f);
    AddHorizontal(*ProgressRow, MakeButton(LOCTEXT("Restart", "重新开始"), EVaultWidgetButton::Restart, INDEX_NONE, true), 8.0f);
    AddHorizontal(*ProgressRow, MakeButton(LOCTEXT("FrontPage", "主菜单"), EVaultWidgetButton::FrontPage, INDEX_NONE, true));
    AddVertical(*Settings, ProgressRow);
    MenuBody->AddChild(MakePanel(*WidgetTree, RowColor, FMargin(15.0f), Settings));
    UpdateMenuStatus(bPausedByJournal
        ? LOCTEXT("SettingsPaused", "探索已暂停。返回游戏后继续。")
        : LOCTEXT("SettingsHint", "打开此菜单时，探索仍在进行。"));
}

void UVaultWidget::RenderFrontPage()
{
    UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>();
    AddVertical(*Page, MakeText(*WidgetTree, LOCTEXT("FrontPageTitle", "符文地牢"), 36, Gold), 6.0f);
    AddVertical(*Page, MakeText(*WidgetTree, LOCTEXT("FrontPageIntro", "探索遗迹，找回符文，打开通往下一层的大门。"), 16, Muted), 24.0f);
    UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
    UButton* Enter = MakeButton(LOCTEXT("EnterDungeon", "进入地牢"), EVaultWidgetButton::Close, INDEX_NONE, true);
    Enter->SetBackgroundColor(FLinearColor(0.55f, 0.77f, 0.70f));
    AddHorizontal(*Buttons, Enter, 12.0f);
    AddHorizontal(*Buttons, MakeButton(LOCTEXT("FrontSettings", "设置"), EVaultWidgetButton::Settings, INDEX_NONE, true), 12.0f);
    AddHorizontal(*Buttons, MakeButton(LOCTEXT("FrontQuit", "退出游戏"), EVaultWidgetButton::Exit, INDEX_NONE, true));
    AddVertical(*Page, Buttons);
    MenuBody->AddChild(MakePanel(*WidgetTree, RowColor, FMargin(22.0f), Page));
    if (APlayerController* PC = GetOwningPlayer())
    {
        Enter->SetUserFocus(PC);
    }
}

void UVaultWidget::UpdateMenuStatus(const FText& Value)
{
    SetText(MenuStatus, Value);
}

void UVaultWidget::OnVolumeChanged(float Value)
{
    if (AVaultHUD* Owner = HUD.Get())
    {
        Owner->OnCommand.Broadcast(EVaultMenuCommand::SetVolume, FMath::RoundToInt(Value * 20.0f) * 5);
    }
}

void UVaultWidget::OnResolutionChanged(FString Value, ESelectInfo::Type SelectionType)
{
    FString Width;
    FString Height;
    if (SelectionType != ESelectInfo::Direct && Value.Split(TEXT(" x "), &Width, &Height))
    {
        if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
        {
            Settings->SetScreenResolution(FIntPoint(FCString::Atoi(*Width), FCString::Atoi(*Height)));
            Settings->ApplySettings(false);
            UpdateMenuStatus(LOCTEXT("ResolutionSaved", "分辨率已保存。"));
        }
    }
}

void UVaultWidget::HandleButton(EVaultWidgetButton Action, int32 Index)
{
    AVaultHUD* Owner = HUD.Get();
    if (!Owner)
    {
        return;
    }

    switch (Action)
    {
        case EVaultWidgetButton::Use:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::UseItem, Index);
            break;
        case EVaultWidgetButton::Equip:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::EquipItem, Index);
            break;
        case EVaultWidgetButton::Save:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::Save, INDEX_NONE);
            break;
        case EVaultWidgetButton::Load:
            CloseMenu();
            Owner->OnCommand.Broadcast(EVaultMenuCommand::Load, INDEX_NONE);
            break;
        case EVaultWidgetButton::Restart:
            CloseMenu();
            Owner->OnCommand.Broadcast(EVaultMenuCommand::Restart, INDEX_NONE);
            break;
        case EVaultWidgetButton::Exit:
            CloseMenu();
            Owner->OnCommand.Broadcast(EVaultMenuCommand::Exit, INDEX_NONE);
            break;
        case EVaultWidgetButton::Close:
            CloseMenu();
            break;
        case EVaultWidgetButton::Inventory:
            OpenMenu(EVaultMenuPanel::Inventory);
            break;
        case EVaultWidgetButton::Map:
            OpenMenu(EVaultMenuPanel::Map);
            break;
        case EVaultWidgetButton::Character:
            OpenMenu(EVaultMenuPanel::Character);
            break;
        case EVaultWidgetButton::Settings:
            OpenMenu(EVaultMenuPanel::Settings);
            break;
        case EVaultWidgetButton::ChooseProfession:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::ChooseProfession, Index);
            break;
        case EVaultWidgetButton::SwapSpells:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::SwapSpells, INDEX_NONE);
            break;
        case EVaultWidgetButton::CycleSaveSlot:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::CycleSaveSlot, INDEX_NONE);
            break;
        case EVaultWidgetButton::FrontPage:
            OpenMenu(EVaultMenuPanel::FrontPage);
            break;
        case EVaultWidgetButton::AllocateVitality:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::AllocateVitality, INDEX_NONE);
            break;
        case EVaultWidgetButton::AllocateStrength:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::AllocateStrength, INDEX_NONE);
            break;
        case EVaultWidgetButton::AllocateDefense:
            Owner->OnCommand.Broadcast(EVaultMenuCommand::AllocateDefense, INDEX_NONE);
            break;
        case EVaultWidgetButton::LowerSensitivity:
        case EVaultWidgetButton::RaiseSensitivity:
        {
            const int32 Delta = Action == EVaultWidgetButton::RaiseSensitivity ? 10 : -10;
            Owner->OnCommand.Broadcast(EVaultMenuCommand::SetSensitivity, FMath::Clamp(Snapshot.SensitivityPercent + Delta, 35, 200));
            break;
        }
        case EVaultWidgetButton::Fullscreen:
        case EVaultWidgetButton::ToggleVSync:
            if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
            {
                if (Action == EVaultWidgetButton::Fullscreen)
                {
                    const EWindowMode::Type Mode = Settings->GetFullscreenMode() == EWindowMode::Windowed
                        ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
                    Settings->SetFullscreenMode(Mode);
                }
                else
                {
                    Settings->SetVSyncEnabled(!Settings->IsVSyncEnabled());
                }
                Settings->ApplySettings(false);
                UpdateMenuStatus(LOCTEXT("SettingsSaved", "显示设置已保存。"));
            }
            break;
    }
}

#undef LOCTEXT_NAMESPACE
