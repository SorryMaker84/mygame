#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "VaultProgress.h"
#include "VaultPlayerState.generated.h"

class UVaultCombatComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVaultProgressChanged);

UCLASS()
class AVaultPlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    AVaultPlayerState();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(BlueprintAssignable, Category = "Vault")
    FVaultProgressChanged OnProgressChanged;

    UFUNCTION(BlueprintPure, Category = "Vault")
    FVaultProgress GetProgress() const { return Progress; }

    const TArray<FVaultItemStack>& GetInventory() const { return Progress.Inventory; }
    int32 GetGold() const { return Progress.Gold; }
    int32 GetLevel() const { return Progress.Level; }
    int32 GetExperience() const { return Progress.Experience; }
    uint8 GetDiscoveredRooms() const { return DiscoveredRooms; }

    bool ChooseProfession(uint8 Choice);
    void InitializeRun();
    void RecordRoom(int32 Room);
    void ResetMap();
    bool AddItem(FName ItemId, int32 Quantity);
    void AddGold(int32 Amount);
    void AwardExperience(int32 Amount);
    bool Equip(FName ItemId);
    bool UseItem(FName ItemId, UVaultCombatComponent& Combat);
    bool AllocatePoint(EVaultAttribute Attribute);
    void ApplyBuild(UVaultCombatComponent& Combat) const;
    void RestoreProgress(const FVaultProgress& Saved);

private:
    const FVaultItemRow* FindItem(FName ItemId) const;
    int32 FindStack(FName ItemId) const;
    void Changed();

    UFUNCTION()
    void OnRep_Progress();

    UPROPERTY(ReplicatedUsing = OnRep_Progress)
    FVaultProgress Progress;

    UPROPERTY(ReplicatedUsing = OnRep_Progress)
    uint8 DiscoveredRooms = 0;
};
