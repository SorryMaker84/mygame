#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "VaultPickup.h"
#include "VaultDungeon.generated.h"

class APawn;
class AVaultEnemy;
class UBoxComponent;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class USceneComponent;
class UWidgetComponent;

USTRUCT(BlueprintType)
struct FVaultFloorRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault|Floor")
    int32 EnemyCount = 2;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault|Floor")
    bool bBoss = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault|Floor")
    int32 GoldPerPickup = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault|Floor")
    float TrapDamage = 12.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault|Floor")
    float TrapInterval = 2.1f;
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FVaultDungeonPickup, APawn*, EVaultPickupKind, int32);
DECLARE_MULTICAST_DELEGATE_TwoParams(FVaultDungeonEnemyDefeated, AVaultEnemy*, bool);
DECLARE_MULTICAST_DELEGATE_OneParam(FVaultDungeonExit, APawn*);

UCLASS()
class RUNEVAULT_API AVaultDungeon : public AActor
{
    GENERATED_BODY()

public:
    AVaultDungeon();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void BuildFloor(int32 InFloorIndex, int32 RunSeed);
    void SetKeyGateUnlocked(bool bUnlocked);
    void SetExitUnlocked(bool bUnlocked);
    FTransform GetPlayerStartTransform(int32 PlayerIndex = 0) const;
    FBox2D GetMapBounds() const;
    TArray<AVaultEnemy*> GetLiveEnemies() const;
    TArray<AVaultPickup*> GetPickups() const;

    UFUNCTION(BlueprintPure, Category="Vault|Floor")
    int32 GetFloorIndex() const { return FloorIndex; }

    UFUNCTION(BlueprintPure, Category="Vault|Gate")
    bool IsKeyGateUnlocked() const { return bKeyGateUnlocked; }

    UFUNCTION(BlueprintPure, Category="Vault|Gate")
    bool IsExitUnlocked() const { return bExitUnlocked; }

    UFUNCTION(BlueprintPure, Category="Vault|Gate")
    FVector GetExitLocation() const;

    FVaultDungeonPickup OnPickup;
    FVaultDungeonEnemyDefeated OnEnemyDefeated;
    FVaultDungeonExit OnExitReached;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void RebuildLayout();

    UFUNCTION()
    void RefreshGateStates();

    UFUNCTION()
    void HandleExitOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& Hit);

    void SpawnPickup(EVaultPickupKind Kind, int32 Amount, FVector LocalPosition);
    UPROPERTY(Transient)
    TObjectPtr<class UVaultEncounter> Encounter;

    void SpawnEnemy(bool bBoss, FVector LocalPosition);
    void SpawnEnvironmentalActors(const FVaultFloorRow& Row);
    void ClearSpawnedActors();
    const FVaultFloorRow& FindFloorRow(int32 Index);
    void TryDispatchExit(APawn* Pawn);

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<USceneComponent> Origin;

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<UInstancedStaticMeshComponent> SolidLayout;

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<UInstancedStaticMeshComponent> LightTiles;

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<UInstancedStaticMeshComponent> DarkTiles;

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<UInstancedStaticMeshComponent> Trim;

    UPROPERTY(VisibleAnywhere, Category="Vault|Gate")
    TObjectPtr<UStaticMeshComponent> KeyGate;

    UPROPERTY(VisibleAnywhere, Category="Vault|Gate")
    TObjectPtr<UStaticMeshComponent> ExitGate;

    UPROPERTY(VisibleAnywhere, Category="Vault|Gate")
    TObjectPtr<UBoxComponent> ExitTrigger;

    UPROPERTY(VisibleAnywhere, Category="Vault|Gate")
    TObjectPtr<UWidgetComponent> KeyGateSign;

    UPROPERTY(VisibleAnywhere, Category="Vault|Gate")
    TObjectPtr<UWidgetComponent> ExitSign;

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<UDirectionalLightComponent> KeyLight;

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<UPointLightComponent> WestLight;

    UPROPERTY(VisibleAnywhere, Category="Vault|Layout")
    TObjectPtr<UPointLightComponent> EastLight;

    UPROPERTY(EditDefaultsOnly, Category="Vault|Floor")
    TObjectPtr<UDataTable> FloorData;

    UPROPERTY(Transient)
    TObjectPtr<UDataTable> RuntimeFloorData;

    UPROPERTY()
    TArray<TObjectPtr<AActor>> SpawnedActors;

    UPROPERTY(Replicated)
    TArray<TObjectPtr<AVaultEnemy>> Enemies;

    UPROPERTY(Replicated)
    TArray<TObjectPtr<AVaultPickup>> Pickups;

    UPROPERTY(ReplicatedUsing=RebuildLayout)
    int32 FloorIndex = 0;

    UPROPERTY(ReplicatedUsing=RefreshGateStates)
    bool bKeyGateUnlocked = false;

    UPROPERTY(ReplicatedUsing=RefreshGateStates)
    bool bExitUnlocked = false;

    bool bChangingFloor = false;
    bool bExitConsumed = false;
};
