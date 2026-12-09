#include "VaultDungeonTests.h"

#if !UE_BUILD_SHIPPING

#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "VaultAbilityBolt.h"
#include "VaultCombatComponent.h"
#include "VaultDungeon.h"
#include "VaultDungeonHazard.h"
#include "VaultEnemy.h"

namespace
{
enum class EStage : uint8
{
    Setup,
    Patrol,
    Chase,
    Attack,
    Return,
    ResumePatrol,
    LockedGateShot,
    OpenGateShot,
    Trap,
    BoltImpact,
    BurnActive,
    BurnExpired
};

const FVector GateShotStart(-160, 0, 100);
const FVector GateShotEnd(160, 0, 100);

bool GateBlocksTrace(AVaultDungeon& Level, const AActor& Player)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultGateTest), false, &Player);
    for (const AVaultEnemy* Enemy : Level.GetLiveEnemies())
    {
        Query.AddIgnoredActor(Enemy);
    }

    const FTransform& Frame = Level.GetActorTransform();
    return Level.GetWorld()->LineTraceTestByChannel(Frame.TransformPosition(GateShotStart),
        Frame.TransformPosition(GateShotEnd), ECC_Visibility, Query);
}

UVaultCombatComponent* SpawnBoltTestPawn(UWorld& World, const FVector& Position, int32 Team)
{
    FActorSpawnParameters Parameters;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ACharacter* Pawn = World.SpawnActor<ACharacter>(Position, FRotator::ZeroRotator, Parameters);
    if (!Pawn)
    {
        return nullptr;
    }

    Pawn->GetCharacterMovement()->DisableMovement();
    Pawn->GetCapsuleComponent()->SetGenerateOverlapEvents(true);
    UVaultCombatComponent* Combat = NewObject<UVaultCombatComponent>(Pawn);
    Combat->TeamId = Team;
    Pawn->AddInstanceComponent(Combat);
    Combat->RegisterComponent();
    Combat->Initialize();
    return Combat;
}

struct FVaultDungeonScenario
{
    TWeakObjectPtr<AVaultDungeon> Dungeon;
    TWeakObjectPtr<AVaultEnemy> Guard;
    TWeakObjectPtr<AVaultDungeonCrate> Crate;
    TWeakObjectPtr<AVaultBoltProjectile> GateShot;
    TWeakObjectPtr<UVaultCombatComponent> BoltSource;
    TWeakObjectPtr<UVaultCombatComponent> BoltTarget;
    FTimerHandle Timer;
    FVector InitialGuardLocation = FVector::ZeroVector;
    FVector InitialCrateLocation = FVector::ZeroVector;
    float InitialHealth = 0.0f;
    float BoltStartingHealth = 0.0f;
    float ExpiredBurnHealth = 0.0f;
    bool bSawPeriodicDamage = false;
    double Deadline = 0.0;
    EStage Stage = EStage::Setup;

    void Enter(EStage Next, double Now, double Seconds)
    {
        Stage = Next;
        Deadline = Now + Seconds;
    }

    void StartGateShot(AVaultDungeon& Level, EStage Next, double Now)
    {
        UWorld& World = *Level.GetWorld();
        const FTransform& Frame = Level.GetActorTransform();
        const FVector Origin = Frame.TransformPosition(GateShotStart);
        const FRotator Direction = (Frame.TransformPosition(GateShotEnd) - Origin).Rotation();
        FActorSpawnParameters Parameters;
        Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
        // Leave the shot unowned so pawn overlaps cannot consume it as a hit.
        GateShot = World.SpawnActor<AVaultBoltProjectile>(Origin, Direction, Parameters);
        if (!GateShot.IsValid())
        {
            Finish(World, false, TEXT("could not spawn the gate test projectile"));
            return;
        }
        Enter(Next, Now, 1.0);
    }

    void Finish(UWorld& World, bool bPassed, const TCHAR* Detail)
    {
        World.GetTimerManager().ClearTimer(Timer);
        for (UVaultCombatComponent* Combat : {BoltSource.Get(), BoltTarget.Get()})
        {
            if (Combat && Combat->GetOwner())
            {
                Combat->GetOwner()->Destroy();
            }
        }
        if (bPassed)
        {
            UE_LOG(LogTemp, Display, TEXT("VaultDungeonTest PASS: %s"), Detail);
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT("VaultDungeonTest FAIL: %s (stage %d)"), Detail, static_cast<int32>(Stage));
        }
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    }

    void StartBolt(UWorld& World, double Now)
    {
        // Keep the overlap and resulting effects away from the player, enemies and level geometry.
        const FVector Origin(10000.0, 0.0, 1000.0);
        BoltSource = SpawnBoltTestPawn(World, Origin, 0);
        BoltTarget = SpawnBoltTestPawn(World, Origin + FVector(400.0, 0.0, 0.0), 1);
        if (!BoltSource.IsValid() || !BoltTarget.IsValid())
        {
            Finish(World, false, TEXT("could not spawn opposing bolt test pawns"));
            return;
        }

        BoltStartingHealth = BoltTarget->GetHealth();
        if (!BoltSource->UseAction(EVaultAction::Bolt) || BoltTarget->IsBurning() ||
            !FMath::IsNearlyEqual(BoltTarget->GetHealth(), BoltStartingHealth))
        {
            Finish(World, false, TEXT("bolt must activate and travel before affecting its target"));
            return;
        }
        Enter(EStage::BoltImpact, Now, 2.0);
    }

    void TickBolt(UWorld& World, double Now)
    {
        const UVaultCombatComponent* Target = BoltTarget.Get();
        if (!Target || !Target->IsAlive())
        {
            Finish(World, false, TEXT("the opposing bolt test pawn must survive the effects"));
            return;
        }

        const float Health = Target->GetHealth();
        const float ImpactHealth = BoltStartingHealth - 24.0f;
        switch (Stage)
        {
        case EStage::BoltImpact:
            if (Target->IsBurning())
            {
                if (!FMath::IsNearlyEqual(Health, ImpactHealth))
                {
                    Finish(World, false, TEXT("projectile overlap did not deal its initial damage"));
                    return;
                }
                Enter(EStage::BurnActive, Now, 4.0);
            }
            break;

        case EStage::BurnActive:
            if (Target->IsBurning())
            {
                bSawPeriodicDamage |= Health < ImpactHealth;
                break;
            }
            if (!bSawPeriodicDamage || !FMath::IsNearlyEqual(Health, ImpactHealth - 12.0f))
            {
                Finish(World, false, TEXT("burn did not apply its three periodic damage ticks"));
                return;
            }
            ExpiredBurnHealth = Health;
            Enter(EStage::BurnExpired, Now, 0.9);
            break;

        case EStage::BurnExpired:
            if (Target->IsBurning() || !FMath::IsNearlyEqual(Health, ExpiredBurnHealth))
            {
                Finish(World, false, TEXT("burn changed the target after expiration"));
                return;
            }
            if (Now >= Deadline)
            {
                UE_LOG(LogTemp, Display, TEXT("VaultBoltBurnTest PASS: projectile overlap, periodic damage and expiration (%g -> %g -> %g HP)"),
                    BoltStartingHealth, ImpactHealth, Health);
                Finish(World, true, TEXT("native AI, navigation, gate trace and projectile collision, trap damage, physics impulse and GAS bolt"));
            }
            break;

        default:
            break;
        }
    }

    void Tick()
    {
        AVaultDungeon* Level = Dungeon.Get();
        if (!Level)
        {
            FPlatformMisc::RequestExitWithStatus(false, 1);
            return;
        }

        UWorld* World = Level->GetWorld();
        const double Now = World->GetTimeSeconds();
        if (Stage == EStage::BurnExpired)
        {
            TickBolt(*World, Now);
            return;
        }
        if (Now > Deadline)
        {
            Finish(*World, false, TEXT("timed out waiting for expected game state"));
            return;
        }
        if (Stage == EStage::BoltImpact || Stage == EStage::BurnActive)
        {
            TickBolt(*World, Now);
            return;
        }

        APlayerController* PC = World->GetFirstPlayerController();
        ACharacter* Pawn = PC ? PC->GetPawn<ACharacter>() : nullptr;
        UVaultCombatComponent* Combat = Pawn ? Pawn->FindComponentByClass<UVaultCombatComponent>() : nullptr;
        if (!Pawn || !Combat || !Combat->IsAlive())
        {
            return;
        }

        auto Warp = [Level, Pawn](const FVector& LocalPosition)
        {
            Pawn->GetCharacterMovement()->StopMovementImmediately();
            Pawn->SetActorLocation(Level->GetActorTransform().TransformPosition(LocalPosition), false, nullptr,
                ETeleportType::TeleportPhysics);
        };

        switch (Stage)
        {
        case EStage::Setup:
        {
            const FVector Start = Level->GetPlayerStartTransform().GetLocation();
            const auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
            FNavLocation Projected;
            if (!Nav || !Nav->ProjectPointToNavigation(Start, Projected, FVector(70, 70, 180)))
            {
                return;
            }

            for (AVaultEnemy* Enemy : Level->GetLiveEnemies())
            {
                if (Level->GetActorTransform().InverseTransformPosition(Enemy->GetActorLocation()).X < 0)
                {
                    Guard = Enemy;
                    InitialGuardLocation = Enemy->GetActorLocation();
                    break;
                }
            }
            for (TActorIterator<AVaultDungeonCrate> It(World); It; ++It)
            {
                Crate = *It;
                InitialCrateLocation = It->GetActorLocation();
                break;
            }
            if (!Guard.IsValid() || !Crate.IsValid())
            {
                Finish(*World, false, TEXT("missing sentinel or physics crate"));
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("VaultDungeonTest checkpoint: navigation projection available"));
            Enter(EStage::Patrol, Now, 5.0);
            break;
        }

        case EStage::Patrol:
            if (Guard.IsValid() && Guard->GetState() == EVaultEnemyState::Patrol &&
                FVector::DistSquared2D(Guard->GetActorLocation(), InitialGuardLocation) > FMath::Square(32.0))
            {
                Warp(FVector(-685, -250, 100));
                InitialHealth = Combat->GetHealth();
                UE_LOG(LogTemp, Display, TEXT("VaultDungeonTest checkpoint: sentinel patrolled"));
                Enter(EStage::Chase, Now, 4.0);
            }
            break;

        case EStage::Chase:
            if (Guard.IsValid() && Guard->GetState() == EVaultEnemyState::Chase)
            {
                UE_LOG(LogTemp, Display, TEXT("VaultDungeonTest checkpoint: sentinel detected and chased"));
                Enter(EStage::Attack, Now, 8.0);
            }
            break;

        case EStage::Attack:
            if (Guard.IsValid() && Guard->GetState() == EVaultEnemyState::Attack && Combat->GetHealth() < InitialHealth)
            {
                Warp(FVector(-1070, 592, 100));
                UE_LOG(LogTemp, Display, TEXT("VaultDungeonTest checkpoint: sentinel attack reduced player health"));
                Enter(EStage::Return, Now, 6.0);
            }
            break;

        case EStage::Return:
            if (Guard.IsValid() && Guard->GetState() == EVaultEnemyState::Return)
            {
                Enter(EStage::ResumePatrol, Now, 10.0);
            }
            break;

        case EStage::ResumePatrol:
            if (Guard.IsValid() && Guard->GetState() == EVaultEnemyState::Patrol)
            {
                if (Level->IsKeyGateUnlocked() || !GateBlocksTrace(*Level, *Pawn))
                {
                    Finish(*World, false, TEXT("locked rune gate did not block the trace"));
                    return;
                }
                StartGateShot(*Level, EStage::LockedGateShot, Now);
            }
            break;

        case EStage::LockedGateShot:
        {
            const FTransform& Frame = Level->GetActorTransform();
            if (const AVaultBoltProjectile* Projectile = GateShot.Get())
            {
                if (Frame.InverseTransformPosition(Projectile->GetActorLocation()).X >= 0)
                {
                    Finish(*World, false, TEXT("projectile passed through the locked rune gate"));
                }
                break;
            }

            UE_LOG(LogTemp, Display, TEXT("VaultDungeonTest checkpoint: locked rune gate stopped the projectile"));
            for (AVaultPickup* Pickup : Level->GetPickups())
            {
                if (Pickup->GetKind() == EVaultPickupKind::RuneKey)
                {
                    Warp(Frame.InverseTransformPosition(Pickup->GetActorLocation()) + FVector(0, 0, 25));
                    break;
                }
            }
            if (!Level->IsKeyGateUnlocked() || GateBlocksTrace(*Level, *Pawn))
            {
                Finish(*World, false, TEXT("key pickup did not remove the gate blocker"));
                return;
            }
            StartGateShot(*Level, EStage::OpenGateShot, Now);
            break;
        }

        case EStage::OpenGateShot:
        {
            AVaultBoltProjectile* Projectile = GateShot.Get();
            if (!Projectile)
            {
                Finish(*World, false, TEXT("projectile was blocked after the rune gate opened"));
                return;
            }
            if (Level->GetActorTransform().InverseTransformPosition(Projectile->GetActorLocation()).X >= GateShotEnd.X)
            {
                Projectile->Destroy();
                for (AVaultEnemy* Enemy : Level->GetLiveEnemies())
                {
                    Enemy->GetCombat()->ApplyDamage(10000.0f, Pawn);
                }
                Combat->RestoreVitals(Combat->GetMaxHealth(), Combat->GetMana(), Combat->GetStamina());
                InitialHealth = Combat->GetHealth();
                Warp(FVector(316, -115, 103));
                UE_LOG(LogTemp, Display, TEXT("VaultDungeonTest checkpoint: patrol resumed; opened gate let the projectile pass"));
                Enter(EStage::Trap, Now, 7.0);
            }
            break;
        }

        case EStage::Trap:
            if (Crate.IsValid() && Combat->GetHealth() < InitialHealth)
            {
                const auto* Body = Cast<UPrimitiveComponent>(Crate->GetRootComponent());
                const bool bMoved = FVector::DistSquared2D(Crate->GetActorLocation(), InitialCrateLocation) > FMath::Square(5.0);
                if (Body && Body->IsSimulatingPhysics() && bMoved)
                {
                    TActorIterator<AVaultDungeonHazard> Hazard(World);
                    TActorIterator<AVaultDungeonPhysicsStudy> Study(World);
                    if (!Hazard || !Hazard->IsTrackingPawn(Pawn) || !Study || !Study->VerifyCollisionAndConstraint())
                    {
                        Finish(*World, false, TEXT("physics study needs a tracked overlap, a simulated CCD ball, a joint and a physical material sweep hit"));
                        return;
                    }
                    Warp(FVector(316, -330, 103));
                    if (Hazard->IsTrackingPawn(Pawn))
                    {
                        Finish(*World, false, TEXT("EndOverlap did not remove the player from the hazard"));
                        return;
                    }
                    UE_LOG(LogTemp, Display, TEXT("VaultPhysicsStudy PASS: BeginOverlap, EndOverlap, box sweep material, CCD and physics constraint"));
                    StartBolt(*World, Now);
                }
            }
            break;

        default:
            break;
        }
    }
};
}

void VaultDungeonTests::Start(AVaultDungeon& Dungeon)
{
    const auto Run = MakeShared<FVaultDungeonScenario>();
    Run->Dungeon = &Dungeon;
    Run->Enter(EStage::Setup, Dungeon.GetWorld()->GetTimeSeconds(), 12.0);
    Dungeon.GetWorldTimerManager().SetTimer(Run->Timer, FTimerDelegate::CreateLambda([Run]()
    {
        // Finish clears this timer from inside its own callback.
        const auto Current = Run;
        Current->Tick();
    }), 0.08f, true);
}

#endif
