#pragma once

#include "GameFramework/Actor.h"
#include "VaultAbilityBolt.generated.h"

class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class AVaultBoltProjectile : public AActor
{
    GENERATED_BODY()

public:
    AVaultBoltProjectile();
    static const FName CollisionProfile;
    static constexpr float CollisionRadius = 15.0f;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void HandleOverlap(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent,
        int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);

    UFUNCTION()
    void HandleBlock(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent,
        FVector Impulse, const FHitResult& Hit);

    UPROPERTY()
    TObjectPtr<USphereComponent> Collision;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Shape;

    UPROPERTY()
    TObjectPtr<UProjectileMovementComponent> Movement;
};
