#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaultPickup.generated.h"

class APawn;
class UInstancedStaticMeshComponent;
class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class USceneComponent;

UENUM(BlueprintType)
enum class EVaultPickupKind : uint8
{
    Gold,
    Potion,
    RuneKey,
    Relic
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FVaultPickupCollected, APawn*, EVaultPickupKind, int32);

UCLASS()
class RUNEVAULT_API AVaultPickup : public AActor
{
    GENERATED_BODY()

public:
    AVaultPickup();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void Collect(APawn* Pawn);

    UFUNCTION(CallInEditor, Category="Vault|Pickup")
    void PreviewPickup() { UpdateAppearance(); }

    UPROPERTY(EditAnywhere, Category="Vault|Pickup", meta=(ClampMin="0", ClampMax="4"))
    float SpinScale = 1.f;

    void Configure(EVaultPickupKind InKind, int32 InAmount);

    UFUNCTION(BlueprintPure, Category="Vault|Pickup")
    EVaultPickupKind GetKind() const { return Kind; }

    FVaultPickupCollected OnCollected;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UFUNCTION()
    void OnOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& Hit);

    UFUNCTION()
    void UpdateAppearance();

    UPROPERTY(VisibleAnywhere, Category="Vault|Pickup")
    TObjectPtr<USphereComponent> Trigger;

    UPROPERTY(VisibleAnywhere, Category="Vault|Pickup")
    TObjectPtr<USceneComponent> Ornament;

    UPROPERTY(VisibleAnywhere, Category="Vault|Pickup")
    TObjectPtr<UStaticMeshComponent> Model;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> KeyShape;

    UPROPERTY(VisibleAnywhere, Category="Vault|Pickup")
    TObjectPtr<UPointLightComponent> Glow;

    UPROPERTY(EditAnywhere, ReplicatedUsing=UpdateAppearance, Category="Vault|Pickup")
    EVaultPickupKind Kind = EVaultPickupKind::Gold;

    int32 Amount = 1;
    bool bConsumed = false;
};
