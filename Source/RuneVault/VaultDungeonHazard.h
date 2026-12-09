#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "VaultDungeonHazard.generated.h"

class UBoxComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UPhysicsConstraintComponent;

UCLASS()
class RUNEVAULT_API AVaultDungeonHazard : public AActor
{
    GENERATED_BODY()

public:
    AVaultDungeonHazard();
    void Configure(float InDamage, float InInterval);
    bool IsTrackingPawn(AActor* Actor) const { return Occupants.Contains(TWeakObjectPtr<AActor>(Actor)); }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void Pulse();
    void CoolLight();

    UFUNCTION()
    void EnterFootprint(UPrimitiveComponent* Trigger, AActor* Other, UPrimitiveComponent* Body,
        int32 BodyIndex, bool bSwept, const FHitResult& Hit);

    UFUNCTION()
    void LeaveFootprint(UPrimitiveComponent* Trigger, AActor* Other, UPrimitiveComponent* Body, int32 BodyIndex);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPulse();

    UPROPERTY(VisibleAnywhere, Category="Vault|Hazard")
    TObjectPtr<UBoxComponent> Footprint;

    UPROPERTY(VisibleAnywhere, Category="Vault|Hazard")
    TObjectPtr<UStaticMeshComponent> Plate;

    UPROPERTY(VisibleAnywhere, Category="Vault|Hazard")
    TObjectPtr<UPointLightComponent> Light;

    FTimerHandle PulseTimer;
    FTimerHandle LightTimer;
    TSet<TWeakObjectPtr<AActor>> Occupants;
    float Damage = 12.0f;
    float Interval = 2.1f;
};

UCLASS()
class RUNEVAULT_API AVaultDungeonPhysicsStudy : public AActor
{
    GENERATED_BODY()

public:
    AVaultDungeonPhysicsStudy();
    bool VerifyCollisionAndConstraint() const;

protected:
    virtual void BeginPlay() override;

private:
    void Kick();

    UPROPERTY(VisibleAnywhere, Category="Vault|Physics")
    TObjectPtr<UStaticMeshComponent> Anchor;

    UPROPERTY(VisibleAnywhere, Category="Vault|Physics")
    TObjectPtr<UStaticMeshComponent> Ball;

    UPROPERTY(VisibleAnywhere, Category="Vault|Physics")
    TObjectPtr<UPhysicsConstraintComponent> Joint;

    UPROPERTY(Transient)
    TObjectPtr<class UPhysicalMaterial> Surface;

    FTimerHandle KickTimer;
};

UCLASS()
class RUNEVAULT_API AVaultDungeonCrate : public AActor
{
    GENERATED_BODY()

public:
    AVaultDungeonCrate();

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category="Vault|Crate")
    TObjectPtr<UStaticMeshComponent> Model;
};
