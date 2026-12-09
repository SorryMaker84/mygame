#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VaultEncounter.generated.h"

USTRUCT(BlueprintType)
struct RUNEVAULT_API FVaultMonsterRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1"))
    float Health = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="150"))
    float Sight = 620.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="2", ClampMax="3"))
    int32 Phases = 2;
};

UCLASS(BlueprintType)
class RUNEVAULT_API UVaultEncounter : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TObjectPtr<UDataTable> Monsters;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="90"))
    float PositionVariation = 75.f;
};

UCLASS()
class RUNEVAULT_API UVaultLessonLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Vault|Lessons")
    static bool EvaluateLowHealth(float Health, float Maximum, UPARAM(ref) float& Fraction)
    {
        Fraction = Maximum > 0.f ? FMath::Clamp(Health / Maximum, 0.f, 1.f) : 0.f;
        return Health > 0.f && Fraction <= 0.3f;
    }
};
