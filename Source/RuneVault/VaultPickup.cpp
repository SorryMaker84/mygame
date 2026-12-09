#include "VaultPickup.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "VaultCombatComponent.h"
#include "VaultDungeonPalette.h"

AVaultPickup::AVaultPickup()
{
    bReplicates = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bAllowTickOnDedicatedServer = false;
    PrimaryActorTick.TickInterval = 1.0f / 30.0f;

    Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
    SetRootComponent(Trigger);
    Trigger->InitSphereRadius(60.0f);
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Trigger->SetGenerateOverlapEvents(true);
    Trigger->CanCharacterStepUpOn = ECB_No;

    Ornament = CreateDefaultSubobject<USceneComponent>(TEXT("Ornament"));
    Ornament->SetupAttachment(Trigger);
    Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Model"));
    Model->SetupAttachment(Ornament);
    Model->SetRelativeScale3D(FVector(0.42));
    Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Model->SetGenerateOverlapEvents(false);
    Model->SetCanEverAffectNavigation(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded())
    {
        Model->SetStaticMesh(Cube.Object);
    }
    Model->SetRelativeRotation(FRotator(35, 0, 45));

    KeyShape = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("KeyShape"));
    KeyShape->SetupAttachment(Ornament);
    KeyShape->SetStaticMesh(Cube.Object);
    KeyShape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    KeyShape->SetGenerateOverlapEvents(false);
    KeyShape->SetCanEverAffectNavigation(false);
    KeyShape->SetVisibility(false);

    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Ornament);
    Glow->SetIntensity(140.0f);
    Glow->SetAttenuationRadius(170.0f);
    Glow->SetCastShadows(false);
}

void AVaultPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AVaultPickup, Kind);
}

void AVaultPickup::Configure(EVaultPickupKind InKind, int32 InAmount)
{
    Kind = InKind;
    Amount = FMath::Max(1, InAmount);
    UpdateAppearance();
}

void AVaultPickup::BeginPlay()
{
    Super::BeginPlay();
    UpdateAppearance();
    if (HasAuthority())
    {
        Trigger->OnComponentBeginOverlap.AddDynamic(this, &AVaultPickup::OnOverlap);
    }
}

void AVaultPickup::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float SpinSpeed = Kind == EVaultPickupKind::RuneKey ? 48.0f : 95.0f;
    Ornament->AddRelativeRotation(FRotator(0.0f, SpinSpeed * SpinScale * DeltaSeconds, 0.0f));
    Ornament->SetRelativeLocation(FVector(0, 0, 9.0 * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.0)));
}

void AVaultPickup::OnOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor,
    UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& Hit)
{
    Collect(Cast<APawn>(OtherActor));
}

void AVaultPickup::Collect(APawn* Pawn)
{
    const UVaultCombatComponent* Combat = Pawn ? Pawn->FindComponentByClass<UVaultCombatComponent>() : nullptr;
    if (!HasAuthority() || bConsumed || !Combat || Combat->TeamId != 0 || !Combat->IsAlive())
    {
        return;
    }

    bConsumed = true;
    SetActorEnableCollision(false);
    OnCollected.Broadcast(Pawn, Kind, Amount);
    Destroy();
}

void AVaultPickup::UpdateAppearance()
{
    const bool bIsRuneKey = Kind == EVaultPickupKind::RuneKey;
    Model->SetVisibility(!bIsRuneKey);
    KeyShape->SetVisibility(bIsRuneKey);
    FLinearColor Color(0.84f, 0.74f, 0.20f);
    switch (Kind)
    {
    case EVaultPickupKind::Potion:
        Color = FLinearColor(0.25f, 1.0f, 0.36f);
        Model->SetRelativeScale3D(FVector(0.30, 0.30, 0.62));
        break;
    case EVaultPickupKind::RuneKey:
        Color = FLinearColor(1.0f, 0.53f, 0.065f);
        break;
    case EVaultPickupKind::Relic:
        Color = FLinearColor(0.75f, 0.24f, 1.0f);
        Model->SetRelativeScale3D(FVector(0.54, 0.54, 0.54));
        break;
    default:
        Model->SetRelativeScale3D(FVector(0.42, 0.42, 0.42));
        break;
    }
    Glow->SetLightColor(Color);
    Glow->SetIntensity(bIsRuneKey ? 460.0f : 190.0f);
    Glow->SetAttenuationRadius(bIsRuneKey ? 230.0f : 170.0f);
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    if (bIsRuneKey)
    {
        if (KeyShape->GetInstanceCount() == 0)
        {
            // Four bars form an open handle. The stem has two teeth to read as a key in silhouette.
            struct FKeyBar
            {
                FVector Center;
                FVector Size;
            };
            const FKeyBar KeyBars[] = {
                { FVector(0, 0, 47), FVector(53, 12, 10) },
                { FVector(0, 0, 11), FVector(53, 12, 10) },
                { FVector(-22, 0, 29), FVector(10, 12, 36) },
                { FVector(22, 0, 29), FVector(10, 12, 36) },
                { FVector(0, 0, -13), FVector(14, 12, 43) },
                { FVector(10, 0, -19), FVector(30, 12, 9) },
                { FVector(7, 0, -34), FVector(24, 12, 9) }
            };
            for (const FKeyBar& Bar : KeyBars)
            {
                KeyShape->AddInstance(FTransform(FQuat::Identity, Bar.Center, Bar.Size / 100.0));
            }
        }
        VaultDungeonPalette::Tint(*KeyShape, Color, 0.52f);
    }
    else
    {
        VaultDungeonPalette::Tint(*Model, Color, 0.35f);
    }
}
