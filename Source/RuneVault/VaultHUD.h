#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "VaultHUD.generated.h"

class UVaultWidget;

UENUM(BlueprintType)
enum class EVaultMenuPanel : uint8
{
    Inventory,
    Map,
    Character,
    Settings,
    FrontPage
};

UENUM(BlueprintType)
enum class EVaultMenuCommand : uint8
{
    UseItem,
    EquipItem,
    Save,
    Load,
    Restart,
    Exit,
    AllocateVitality,
    AllocateStrength,
    AllocateDefense,
    SetSensitivity,
    SetVolume,
    CycleSaveSlot, ChooseProfession, SwapSpells
};

USTRUCT(BlueprintType)
struct FVaultHUDSkill
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Key;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float CooldownRemaining = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float CooldownDuration = 0.0f;
};

USTRUCT(BlueprintType)
struct FVaultHUDItem
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Quantity = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Detail;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bEquipped = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bCanUse = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bCanEquip = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FLinearColor CategoryColor = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FVaultHUDMapMarker
{
    GENERATED_BODY()

    // 原点是地图左上角。两个轴使用 [0, 1] 归一化。
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FVector2D Position = FVector2D(0.5, 0.5);

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FLinearColor Color = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FVaultHUDSnapshot
{
    GENERATED_BODY()

    uint32 PawnInstanceId = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float Health = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float MaxHealth = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float Mana = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float MaxMana = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float Stamina = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float MaxStamina = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Floor = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 MaxFloor = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Relics = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 RelicsRequired = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Gold = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Level = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Experience = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 TeamScore = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 AvailablePoints = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Strength = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Vitality = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Defense = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 SensitivityPercent = 100;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 VolumePercent = 100;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 SaveSlot = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Profession;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 EnemiesRemaining = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bHasKey = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bExitOpen = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bRunWon = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bRunFailed = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bCanManageRun = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bCanLoadCheckpoint = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Objective;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText Status;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText DefeatFeedback;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FVaultHUDSkill> Skills;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FVaultHUDItem> Items;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FVaultHUDMapMarker> MapMarkers;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnVaultMenuCommandNative, EVaultMenuCommand, int32);

UCLASS()
class RUNEVAULT_API AVaultHUD : public AHUD
{
    GENERATED_BODY()

public:
    AVaultHUD();

    UFUNCTION(BlueprintCallable, Category="Rune Vault|HUD")
    void SetSnapshot(const FVaultHUDSnapshot& InSnapshot);

    UFUNCTION(BlueprintCallable, Category="Rune Vault|HUD")
    void ToggleMenu();

    UFUNCTION(BlueprintCallable, Category="Rune Vault|HUD")
    void TogglePanel(EVaultMenuPanel Panel);

    void ShowPanel(EVaultMenuPanel Panel);
    void CloseMenu();

    UFUNCTION(BlueprintPure, Category="Rune Vault|HUD")
    bool IsMenuOpen() const;

    UFUNCTION(BlueprintPure, Category="Rune Vault|HUD")
    bool IsDefeatPromptOpen() const;
    bool HasDesignerBindings() const;

#if !UE_BUILD_SHIPPING
    bool ActivateDefeatRetryForTest();
#endif

    FOnVaultMenuCommandNative OnCommand;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void EnsureWidget();

    UPROPERTY(EditDefaultsOnly, Category="Vault|HUD")
    TSoftClassPtr<UVaultWidget> HUDWidgetClass;

    UPROPERTY(Transient)
    TObjectPtr<UVaultWidget> View;

    FVaultHUDSnapshot Snapshot;
};
