#include "VaultAbilityBolt.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "VaultCombatComponent.h"

const FName AVaultBoltProjectile::CollisionProfile(TEXT("VaultBolt"));

AVaultBoltProjectile::AVaultBoltProjectile()
{
    bReplicates = true;
    SetReplicateMovement(true);
    InitialLifeSpan = 3.0f;

    Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    Collision->InitSphereRadius(CollisionRadius);
    Collision->SetCollisionProfileName(CollisionProfile);
    Collision->SetGenerateOverlapEvents(true);
    SetRootComponent(Collision);

    Shape = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shape"));
    Shape->SetupAttachment(Collision);
    Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shape->SetRelativeScale3D(FVector(0.28));
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Asset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (Asset.Succeeded())
    {
        Shape->SetStaticMesh(Asset.Object);
    }

    Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
    Movement->SetUpdatedComponent(Collision);
    Movement->InitialSpeed = 1100.0f;
    Movement->MaxSpeed = 1100.0f;
    Movement->ProjectileGravityScale = 0.0f;
    Movement->bRotationFollowsVelocity = true;
}

void AVaultBoltProjectile::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority())
    {
        if (AActor* Source = GetOwner())
        {
            Collision->IgnoreActorWhenMoving(Source, true);
        }
        Collision->OnComponentBeginOverlap.AddDynamic(this, &AVaultBoltProjectile::HandleOverlap);
        Collision->OnComponentHit.AddDynamic(this, &AVaultBoltProjectile::HandleBlock);
    }
}

void AVaultBoltProjectile::HandleOverlap(UPrimitiveComponent* Component, AActor* Other,
    UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit)
{
    if (!HasAuthority() || IsActorBeingDestroyed())
    {
        return;
    }

    AActor* Source = GetOwner();
    UVaultCombatComponent* FiringCombat = UVaultCombatComponent::FindOn(Source);
    UVaultCombatComponent* Target = UVaultCombatComponent::FindOn(Other);
    if (FiringCombat && Target && Target->IsAlive() && FiringCombat->IsHostileTo(*Target))
    {
        Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Target->ApplyDamageInternal(24.0f, Source, true);
        FiringCombat->ApplyBurn(*Target);
        Destroy();
    }
}

void AVaultBoltProjectile::HandleBlock(UPrimitiveComponent* Component, AActor* Other,
    UPrimitiveComponent* OtherComponent, FVector Impulse, const FHitResult& Hit)
{
    if (HasAuthority())
    {
        Destroy();
    }
}
