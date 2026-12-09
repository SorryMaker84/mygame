#include "VaultDungeonHazard.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"
#include "VaultCombatComponent.h"
#include "VaultDungeonPalette.h"

AVaultDungeonHazard::AVaultDungeonHazard()
{
    bReplicates = true;
    Footprint = CreateDefaultSubobject<UBoxComponent>(TEXT("Footprint"));
    SetRootComponent(Footprint);
    Footprint->InitBoxExtent(FVector(141, 117, 109));
    Footprint->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Footprint->SetCollisionResponseToAllChannels(ECR_Ignore);
    Footprint->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Footprint->SetGenerateOverlapEvents(true);
    Footprint->SetCanEverAffectNavigation(false);

    Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
    Plate->SetupAttachment(Footprint);
    Plate->SetRelativeScale3D(FVector(2.8, 2.32, 0.09));
    Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Plate->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded())
    {
        Plate->SetStaticMesh(Cube.Object);
    }

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("PulseLight"));
    Light->SetupAttachment(Footprint);
    Light->SetRelativeLocation(FVector(0, 0, 55));
    Light->SetLightColor(FLinearColor(1.0f, 0.14f, 0.055f));
    Light->SetAttenuationRadius(300.0f);
    Light->SetIntensity(225.0f);
    Light->SetCastShadows(false);
}

void AVaultDungeonHazard::Configure(float InDamage, float InInterval)
{
    Damage = FMath::Max(0.0f, InDamage);
    Interval = FMath::Max(0.75f, InInterval);
}

void AVaultDungeonHazard::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        VaultDungeonPalette::Tint(*Plate, FLinearColor(0.70f, 0.075f, 0.055f), 0.22f);
    }
    if (HasAuthority())
    {
        Footprint->OnComponentBeginOverlap.AddDynamic(this, &AVaultDungeonHazard::EnterFootprint);
        Footprint->OnComponentEndOverlap.AddDynamic(this, &AVaultDungeonHazard::LeaveFootprint);
        TArray<AActor*> AlreadyInside;
        Footprint->GetOverlappingActors(AlreadyInside, APawn::StaticClass());
        for (AActor* Actor : AlreadyInside)
        {
            Occupants.Add(TWeakObjectPtr<AActor>(Actor));
        }
        GetWorldTimerManager().SetTimer(PulseTimer, this, &AVaultDungeonHazard::Pulse, Interval, true);
    }
}

void AVaultDungeonHazard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(PulseTimer);
    GetWorldTimerManager().ClearTimer(LightTimer);
    Super::EndPlay(EndPlayReason);
}

void AVaultDungeonHazard::EnterFootprint(UPrimitiveComponent* Trigger, AActor* Other, UPrimitiveComponent* Body,
    int32 BodyIndex, bool bSwept, const FHitResult& Hit)
{
    if (Other && Other->IsA<APawn>() && Body == Other->GetRootComponent())
    {
        Occupants.Add(TWeakObjectPtr<AActor>(Other));
    }
}

void AVaultDungeonHazard::LeaveFootprint(UPrimitiveComponent* Trigger, AActor* Other, UPrimitiveComponent* Body, int32 BodyIndex)
{
    if (Other && Body == Other->GetRootComponent())
    {
        Occupants.Remove(TWeakObjectPtr<AActor>(Other));
    }
}

void AVaultDungeonHazard::Pulse()
{
    // Damage can synchronously end an overlap if it defeats a character.
    for (const TWeakObjectPtr<AActor>& Participant : Occupants.Array())
    {
        AActor* Actor = Participant.Get();
        if (!Actor)
        {
            Occupants.Remove(Participant);
            continue;
        }
        UVaultCombatComponent* Combat = Actor->FindComponentByClass<UVaultCombatComponent>();
        if (Combat && Combat->TeamId == 0 && Combat->IsAlive())
        {
            Combat->ApplyDamage(Damage, this);
        }
    }

    // This separate object query finds physics bodies, independent of Pawn trigger responses.
    TArray<FOverlapResult> PhysicsBodies;
    GetWorld()->OverlapMultiByObjectType(PhysicsBodies, GetActorLocation(), FQuat::Identity,
        FCollisionObjectQueryParams(ECC_PhysicsBody), FCollisionShape::MakeSphere(240.0f));
    for (const FOverlapResult& Result : PhysicsBodies)
    {
        UPrimitiveComponent* Body = Result.GetComponent();
        if (Body && Body->IsSimulatingPhysics())
        {
            Body->AddImpulse(FVector(60, 0, 135), NAME_None, true);
        }
    }
    MulticastPulse();
}

AVaultDungeonPhysicsStudy::AVaultDungeonPhysicsStudy()
{
    bReplicates = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pivot")));
    Anchor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MaterialTarget"));
    Anchor->SetupAttachment(GetRootComponent());
    Anchor->SetRelativeScale3D(FVector(0.24));
    Anchor->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Anchor->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    Anchor->SetCanEverAffectNavigation(false);

    Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ConstrainedBall"));
    Ball->SetupAttachment(GetRootComponent());
    Ball->SetRelativeLocation(FVector(-72, 0, -95));
    Ball->SetRelativeScale3D(FVector(0.40));
    Ball->SetCollisionProfileName(TEXT("PhysicsActor"));
    Ball->SetCollisionResponseToAllChannels(ECR_Ignore);
    Ball->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Ball->SetCanEverAffectNavigation(false);
    Ball->SetLinearDamping(0.35f);
    Ball->SetUseCCD(true);

    Joint = CreateDefaultSubobject<UPhysicsConstraintComponent>(TEXT("PendulumJoint"));
    Joint->SetupAttachment(GetRootComponent());
    Joint->SetDisableCollision(true);
    Joint->SetLinearXLimit(LCM_Locked, 0.0f);
    Joint->SetLinearYLimit(LCM_Locked, 0.0f);
    Joint->SetLinearZLimit(LCM_Locked, 0.0f);
    Joint->SetAngularSwing1Limit(ACM_Limited, 60.0f);
    Joint->SetAngularSwing2Limit(ACM_Limited, 60.0f);
    Joint->SetAngularTwistLimit(ACM_Locked, 0.0f);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Anchor->SetStaticMesh(Cube.Object);
    Ball->SetStaticMesh(Sphere.Object);
}

void AVaultDungeonPhysicsStudy::BeginPlay()
{
    Super::BeginPlay();
    Surface = NewObject<UPhysicalMaterial>(this);
    Surface->Friction = 0.18f;
    Surface->Restitution = 0.76f;
    Anchor->SetPhysMaterialOverride(Surface);
    Ball->SetPhysMaterialOverride(Surface);
    Ball->SetSimulatePhysics(true);
    Joint->SetConstrainedComponents(Anchor, NAME_None, Ball, NAME_None);
    if (GetNetMode() != NM_DedicatedServer)
    {
        VaultDungeonPalette::Tint(*Anchor, FLinearColor(0.16f, 0.40f, 0.43f), 0.08f);
        VaultDungeonPalette::Tint(*Ball, FLinearColor(0.08f, 0.85f, 0.64f), 0.32f);
    }
    GetWorldTimerManager().SetTimer(KickTimer, this, &AVaultDungeonPhysicsStudy::Kick, 2.4f, true, 0.2f);
}

void AVaultDungeonPhysicsStudy::Kick()
{
    Ball->AddImpulse(GetActorForwardVector() * -270.0f, NAME_None, true);
}

bool AVaultDungeonPhysicsStudy::VerifyCollisionAndConstraint() const
{
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultPhysicsStudy), false);
    Query.bReturnPhysicalMaterial = true;
    const FVector Center = Anchor->GetComponentLocation();
    const FVector Offset = GetActorForwardVector() * 60.0f;
    return Ball->IsSimulatingPhysics() && Ball->BodyInstance.bUseCCD &&
        Joint->ConstraintInstance.IsValidConstraintInstance() &&
        GetWorld()->SweepSingleByChannel(Hit, Center - Offset, Center + Offset, GetActorQuat(), ECC_Visibility,
            FCollisionShape::MakeBox(FVector(4.0)), Query) &&
        Hit.GetComponent() == Anchor && Hit.PhysMaterial.Get() == Surface;
}

void AVaultDungeonHazard::MulticastPulse_Implementation()
{
    if (GetNetMode() != NM_DedicatedServer)
    {
        Light->SetIntensity(4200.0f);
        GetWorldTimerManager().SetTimer(LightTimer, this, &AVaultDungeonHazard::CoolLight, 0.25f, false);
    }
}

void AVaultDungeonHazard::CoolLight()
{
    Light->SetIntensity(225.0f);
}

AVaultDungeonCrate::AVaultDungeonCrate()
{
    bReplicates = true;
    SetReplicateMovement(true);
    Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crate"));
    SetRootComponent(Model);
    Model->SetCollisionProfileName(TEXT("PhysicsActor"));
    Model->SetGenerateOverlapEvents(false);
    Model->SetCanEverAffectNavigation(false);
    Model->SetLinearDamping(0.7f);
    Model->SetAngularDamping(0.5f);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded())
    {
        Model->SetStaticMesh(Cube.Object);
    }
    Model->SetRelativeScale3D(FVector(0.55));
}

void AVaultDungeonCrate::BeginPlay()
{
    Super::BeginPlay();
    Model->SetSimulatePhysics(HasAuthority());
    if (GetNetMode() != NM_DedicatedServer)
    {
        VaultDungeonPalette::Tint(*Model, FLinearColor(0.45f, 0.24f, 0.11f), 0.04f);
    }
}
