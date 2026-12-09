#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ComboBoxString.h"
#include "VaultHUD.h"
#include "VaultWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UHorizontalBox;
class UProgressBar;
class UScrollBox;
class USlider;
class UTextBlock;
class UVerticalBox;
class UWidgetTree;
class UVaultWidget;

UENUM()
enum class EVaultWidgetButton : uint8
{
    Use,
    Equip,
    Save,
    Load,
    Restart,
    Exit,
    Close,
    Inventory,
    Map,
    Character,
    Settings,
    Fullscreen,
    ToggleVSync,
    AllocateVitality,
    AllocateStrength,
    AllocateDefense,
    LowerSensitivity,
    RaiseSensitivity,
    CycleSaveSlot, ChooseProfession, SwapSpells,
    FrontPage
};

UCLASS()
class UVaultWidgetAction : public UObject
{
    GENERATED_BODY()

public:
    void Bind(UVaultWidget* InWidget, UButton* Button, EVaultWidgetButton InAction, int32 InIndex);

private:
    UFUNCTION()
    void HandleClick();

    TWeakObjectPtr<UVaultWidget> Widget;
    EVaultWidgetButton Action = EVaultWidgetButton::Close;
    int32 Index = INDEX_NONE;
};

UCLASS(Blueprintable)
class RUNEVAULT_API UVaultWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    static void BuildHUDTree(UWidgetTree& Tree);
    void BindHUD(AVaultHUD* InHUD);
    void Present(const FVaultHUDSnapshot& NewSnapshot);
    void OpenMenu(EVaultMenuPanel Panel);
    void CloseMenu();
    bool IsMenuOpen() const;
    bool IsDefeatPromptOpen() const;
    bool HasDesignerBindings() const { return bDesignerBindings; }
    void ResetPanels();

#if !UE_BUILD_SHIPPING
    bool ActivateDefeatRetryForTest();
#endif
    EVaultMenuPanel GetMenuPanel() const { return MenuPanel; }
    void HandleButton(EVaultWidgetButton Action, int32 Index);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    void BindHUDTree();
    void BuildMenu();
    void BuildDefeatPrompt();
    void UpdateDefeatPrompt();
    void UpdateModalInput(UWidget* WidgetToFocus = nullptr);
    void ClearMenuBody();
    void PresentMenu(bool bForceRebuild);
    void UpdateStats();
    void UpdateSkills();
    void RebuildInventory();
    void RenderMap();
    void RenderCharacter();
    void RenderSettings();
    void RenderFrontPage();
    UButton* MakeButton(const FText& Label, EVaultWidgetButton Action, int32 Index = INDEX_NONE, bool bMenuBody = false);
    void UpdateMenuStatus(const FText& Value);
    void UpdateStandalonePause();
    void ShowHealthChange(float Amount);

    UFUNCTION()
    void OnVolumeChanged(float Value);
    UFUNCTION()
    void OnResolutionChanged(FString Value, ESelectInfo::Type SelectionType);

    TWeakObjectPtr<AVaultHUD> HUD;
    FVaultHUDSnapshot Snapshot;
    TWeakObjectPtr<UBorder> MapGate;
    TArray<FVaultHUDItem> RenderedItems;
    EVaultMenuPanel MenuPanel = EVaultMenuPanel::Inventory;
    bool bPausedByJournal = false;
    bool bOwnsModalInput = false;
    bool bDesignerBindings = false;
    float HealthFeedbackRemaining = 0.0f;

    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UCanvasPanel> HudRoot;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> FloorLabel;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> ObjectiveLabel;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> StatusLabel;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> ControlsLabel;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UVerticalBox> SkillParent;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HealthFeedback;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UProgressBar>> StatBars;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> StatValues;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> SkillLabels;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> SkillTimes;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UProgressBar>> SkillBars;
    UPROPERTY(Transient)
    TObjectPtr<UBorder> MenuRoot;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MenuTitle;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MenuStatus;
    UPROPERTY(Transient)
    TObjectPtr<UScrollBox> MenuBody;
    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> MapCanvas;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> MapLabels;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CharacterText;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> SettingsText;
    UPROPERTY(Transient)
    TObjectPtr<USlider> VolumeSlider;
    UPROPERTY(Transient)
    TObjectPtr<UButton> CloseButton;
    UPROPERTY(Transient)
    TObjectPtr<UBorder> DefeatRoot;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> DefeatInstructions;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> DefeatFeedback;
    UPROPERTY(Transient)
    TObjectPtr<UButton> DefeatRetry;
    UPROPERTY(Transient)
    TObjectPtr<UButton> DefeatLoad;
    UPROPERTY(Transient)
    TObjectPtr<UButton> DefeatExit;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UVaultWidgetAction>> Actions;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UVaultWidgetAction>> MenuBodyActions;
};
