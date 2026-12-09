#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VaultProgress.generated.h"

UENUM(BlueprintType)
enum class EVaultItemCategory : uint8
{
    Consumable,
    Weapon,
    Armor,
    Material
};

UENUM(BlueprintType)
enum class EVaultAttribute : uint8
{
    Vitality,
    Strength,
    Defense
};

USTRUCT(BlueprintType)
struct FVaultItemRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText Detail;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    EVaultItemCategory Category = EVaultItemCategory::Material;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float Power = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float Defense = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float Heal = 0.f;
};

USTRUCT(BlueprintType)
struct FVaultItemStack
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, SaveGame)
    FName ItemId;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 Quantity = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    TArray<FGuid> EquipmentIds;
};

USTRUCT(BlueprintType)
struct FVaultProgress
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 Gold = 0;

    // 0 explorer, 1 defender, 2 arcanist. Only available at the entrance.
    UPROPERTY(BlueprintReadOnly, SaveGame)
    uint8 Profession = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 Level = 1;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 Experience = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 AttributePoints = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 Vitality = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 Strength = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 Defense = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    TArray<FVaultItemStack> Inventory;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    FName Weapon;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    FName Armor;
};

UCLASS()
class UVaultSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    static constexpr int32 CurrentVersion = 2;

    UPROPERTY(SaveGame)
    int32 Version = CurrentVersion;

    UPROPERTY(SaveGame)
    int32 Floor = 1;

    UPROPERTY(SaveGame)
    int32 RunSeed = 1;

    UPROPERTY(SaveGame)
    int32 Score = 0;

    UPROPERTY(SaveGame)
    bool bCompleted = false;

    UPROPERTY()
    bool bHasKey = false;

    UPROPERTY(SaveGame)
    FVaultProgress Player;

    UPROPERTY(SaveGame)
    float Health = 100.f;

    UPROPERTY(SaveGame)
    float Mana = 100.f;

    UPROPERTY(SaveGame)
    float Stamina = 100.f;
};

UCLASS()
class UVaultCatalog : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    const FVaultItemRow* FindItem(FName ItemId) const;

private:
    UPROPERTY(Transient)
    TObjectPtr<UDataTable> ItemTable;
};
