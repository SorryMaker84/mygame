#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "VaultGameState.generated.h"

USTRUCT(BlueprintType)
struct FVaultRunStatus
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int32 Floor = 1;

    UPROPERTY(BlueprintReadOnly)
    int32 EnemiesRemaining = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 TeamScore = 0;

    UPROPERTY(BlueprintReadOnly)
    bool bHasKey = false;

    UPROPERTY(BlueprintReadOnly)
    bool bExitOpen = false;

    UPROPERTY(BlueprintReadOnly)
    bool bWon = false;

    UPROPERTY(BlueprintReadOnly)
    bool bFailed = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVaultRunChanged);

UCLASS()
class AVaultGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(BlueprintAssignable, Category = "Vault")
    FVaultRunChanged OnRunChanged;

    UFUNCTION(BlueprintPure, Category = "Vault")
    FVaultRunStatus GetRunStatus() const { return Status; }

    int32 GetFloor() const { return Status.Floor; }
    int32 GetEnemiesRemaining() const { return Status.EnemiesRemaining; }
    bool HasKey() const { return Status.bHasKey; }
    bool IsExitOpen() const { return Status.bExitOpen; }
    bool IsRunWon() const { return Status.bWon; }
    int32 GetTeamScore() const { return Status.TeamScore; }
    void SetRunStatus(const FVaultRunStatus& NewStatus);

private:
    UFUNCTION()
    void OnRep_Status();

    UPROPERTY(ReplicatedUsing = OnRep_Status)
    FVaultRunStatus Status;
};
