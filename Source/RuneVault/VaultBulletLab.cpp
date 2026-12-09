#include "VaultBulletLab.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr int32 BulletCapacity = 512;
    constexpr int32 BulletsPerWave = 440;
    constexpr int32 FramesPerWave = 90;
    constexpr int32 WavesPerMode = 2;
    constexpr int32 FramesPerMode = FramesPerWave * WavesPerMode;
    constexpr double SimulationStep = 1.0 / 60.0;
    constexpr double CellSize = 260.0;
    constexpr double CombinedRadius = 47.0;

    FIntPoint ToGridCell(const FVector& Position)
    {
        return FIntPoint(FMath::FloorToInt(Position.X / CellSize), FMath::FloorToInt(Position.Y / CellSize));
    }

    const TCHAR* ModeName(int32 Mode)
    {
        return Mode == 0 ? TEXT("full_pairs") : TEXT("grid_and_tiers");
    }

    FAutoConsoleCommandWithWorld BulletLabCommand(
        TEXT("Vault.BulletLab"), TEXT("Run the chapter 15 bullet pool and collision comparison."),
        FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
        {
            if (World && World->IsGameWorld())
            {
                AVaultBulletLab::Start(*World, false);
            }
        }));
}

AVaultBulletLab::AVaultBulletLab()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = static_cast<float>(SimulationStep);
    BulletMeshes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bullets"));
    SetRootComponent(BulletMeshes);
    TargetMeshes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Targets"));
    TargetMeshes->SetupAttachment(BulletMeshes);

    for (UInstancedStaticMeshComponent* Meshes : {BulletMeshes.Get(), TargetMeshes.Get()})
    {
        Meshes->SetMobility(EComponentMobility::Movable);
        Meshes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Meshes->SetGenerateOverlapEvents(false);
        Meshes->SetCastShadow(false);
    }
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    BulletMeshes->SetStaticMesh(Sphere.Object);
    TargetMeshes->SetStaticMesh(Cube.Object);
}

void AVaultBulletLab::Start(UWorld& World, bool bQuitWhenDone)
{
    if (TActorIterator<AVaultBulletLab> It(&World); It)
    {
        return;
    }
    auto* Lab = World.SpawnActor<AVaultBulletLab>(FVector(10000.0, 0.0, 1000.0), FRotator::ZeroRotator);
    if (!Lab)
    {
        UE_LOG(LogTemp, Error, TEXT("VaultBulletLab FAIL: could not spawn the lab"));
        if (bQuitWhenDone)
        {
            FPlatformMisc::RequestExitWithStatus(false, 1);
        }
        return;
    }
    Lab->bQuit = bQuitWhenDone;
    Lab->Prepare();
}

void AVaultBulletLab::Prepare()
{
    if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Course/M_VaultSurface.M_VaultSurface")))
    {
        auto* BulletMaterial = UMaterialInstanceDynamic::Create(Material, this);
        BulletMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.75f, 1.0f));
        BulletMeshes->SetMaterial(0, BulletMaterial);
        auto* TargetMaterial = UMaterialInstanceDynamic::Create(Material, this);
        TargetMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.9f, 0.16f, 0.035f));
        TargetMeshes->SetMaterial(0, TargetMaterial);
    }
    if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
    {
        LabCamera = GetWorld()->SpawnActor<ACameraActor>(
            GetActorLocation() + FVector(0.0, 0.0, 3300.0), FRotator(-90.0, 0.0, 0.0));
        if (ACameraActor* Camera = LabCamera.Get())
        {
            Camera->GetCameraComponent()->SetProjectionMode(ECameraProjectionMode::Orthographic);
            Camera->GetCameraComponent()->SetOrthoWidth(4300.0f);
            ObservingController = Player;
            PreviousViewTarget = Player->GetViewTarget();
            Player->SetViewTarget(Camera);
        }
    }

    for (int32 Row = 0; Row < 12; ++Row)
    {
        for (int32 Column = 0; Column < 12; ++Column)
        {
            const FVector Position((Column - 5.5) * 218.0, (Row - 5.5) * 218.0, 0.0);
            const int32 TargetIndex = Targets.Add(Position);
            TargetGrid.FindOrAdd(ToGridCell(Position)).Add(TargetIndex);
            TargetMeshes->AddInstance(FTransform(FQuat::Identity, Position, FVector(0.53, 0.53, 0.16)));
        }
    }

    BulletSlots.SetNum(BulletCapacity);
    BulletTransforms.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), BulletCapacity);
    BulletMeshes->AddInstances(BulletTransforms, false);
    ActiveSlots.Reserve(BulletsPerWave);
    AvailableSlots.Reserve(BulletCapacity);
    for (int32 Slot = 0; Slot < BulletCapacity; ++Slot)
    {
        AvailableSlots.Add(Slot);
    }
    ReuseBulletSlots(0);
    Csv = TEXT("mode,frame,cpu_ms,candidate_checks,new_hits\n");
}

void AVaultBulletLab::ReuseBulletSlots(int32 Wave)
{
    // Return the slots in reverse acquisition order so both modes reuse the same indices.
    for (int32 Index = ActiveSlots.Num() - 1; Index >= 0; --Index)
    {
        AvailableSlots.Add(ActiveSlots[Index]);
    }
    ActiveSlots.Reset();

    FRandomStream Random(4211 + Wave);
    for (int32 Index = 0; Index < BulletsPerWave; ++Index)
    {
        const int32 Slot = AvailableSlots.Pop(EAllowShrinking::No);
        ActiveSlots.Add(Slot);
        const double Angle = Random.FRandRange(0.0, 2.0 * UE_PI);
        const double Radius = Random.FRandRange(1320.0, 1800.0);
        const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
        FBullet& Bullet = BulletSlots[Slot];
        Bullet.Position = Direction * Radius;
        Bullet.LastCollisionCheck = Bullet.Position;
        Bullet.Velocity = -Direction.RotateAngleAxis(Random.FRandRange(-26.0, 26.0), FVector::UpVector) * 2000.0;
        Bullet.bHit = false;
    }
}

bool AVaultBulletLab::SweepBullet(const FBullet& Bullet, FMeasurements& Frame) const
{
    const auto TestTarget = [&](const FVector& Target)
    {
        ++Frame.CandidateChecks;
        return FMath::PointDistToSegmentSquared(Target, Bullet.LastCollisionCheck, Bullet.Position) <= FMath::Square(CombinedRadius);
    };

    if (Mode == 0)
    {
        return Targets.ContainsByPredicate(TestTarget);
    }

    // The rectangle must include the entire swept segment plus the collision radius.
    const FVector Margin(CombinedRadius, CombinedRadius, 0.0);
    const FIntPoint Min = ToGridCell(Bullet.LastCollisionCheck.ComponentMin(Bullet.Position) - Margin);
    const FIntPoint Max = ToGridCell(Bullet.LastCollisionCheck.ComponentMax(Bullet.Position) + Margin);
    for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
    {
        for (int32 X = Min.X; X <= Max.X; ++X)
        {
            if (const TArray<int32>* Cell = TargetGrid.Find(FIntPoint(X, Y)))
            {
                for (const int32 TargetIndex : *Cell)
                {
                    if (TestTarget(Targets[TargetIndex]))
                    {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

void AVaultBulletLab::SimulateFrame(FMeasurements& Frame)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(VaultBulletLab_Collision);
    const bool bLastStepOfWave = (FrameInMode + 1) % FramesPerWave == 0;
    for (const int32 Slot : ActiveSlots)
    {
        FBullet& Bullet = BulletSlots[Slot];
        if (Bullet.bHit)
        {
            continue;
        }
        Bullet.Position += Bullet.Velocity * SimulationStep;
        if (Mode == 1 && !bLastStepOfWave)
        {
            const double DistanceSquared = Bullet.Position.SizeSquared2D();
            const int32 Cadence = DistanceSquared < FMath::Square(600.0) ? 1 :
                (DistanceSquared < FMath::Square(1150.0) ? 2 : 4);
            if ((FrameInMode + Slot) % Cadence != 0)
            {
                continue;
            }
        }
        Bullet.bHit = SweepBullet(Bullet, Frame);
        Frame.Hits += Bullet.bHit ? 1 : 0;
        Bullet.LastCollisionCheck = Bullet.Position;
    }
}

void AVaultBulletLab::RenderBullets()
{
    for (const int32 Slot : ActiveSlots)
    {
        const FBullet& Bullet = BulletSlots[Slot];
        BulletTransforms[Slot].SetLocation(Bullet.Position + FVector(0.0, 0.0, 35.0));
        BulletTransforms[Slot].SetScale3D(Bullet.bHit ? FVector::ZeroVector : FVector(0.14));
    }
    BulletMeshes->BatchUpdateInstancesTransforms(0, BulletTransforms, false, true, true);
}

void AVaultBulletLab::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    FMeasurements Frame;
    const uint64 StartCycles = FPlatformTime::Cycles64();
    SimulateFrame(Frame);
    Frame.Milliseconds = FPlatformTime::ToMilliseconds64(FPlatformTime::Cycles64() - StartCycles);
    FMeasurements& Total = Totals[Mode];
    Total.Milliseconds += Frame.Milliseconds;
    Total.CandidateChecks += Frame.CandidateChecks;
    Total.Hits += Frame.Hits;
    Csv += FString::Printf(TEXT("%s,%d,%.6f,%lld,%d\n"),
        ModeName(Mode), FrameInMode, Frame.Milliseconds, Frame.CandidateChecks, Frame.Hits);
    RenderBullets();

    ++FrameInMode;
    if (FrameInMode == FramesPerMode)
    {
        UE_LOG(LogTemp, Display, TEXT("VaultBulletLab %s: %d frames, %.3f ms/frame, %lld candidate tests, %d projectile hits"),
            ModeName(Mode), FrameInMode, Total.Milliseconds / FrameInMode, Total.CandidateChecks, Total.Hits);
        if (Mode == 1)
        {
            Complete();
            return;
        }
        ++Mode;
        FrameInMode = 0;
    }
    if (FrameInMode % FramesPerWave == 0)
    {
        ReuseBulletSlots(FrameInMode / FramesPerWave);
    }
}

void AVaultBulletLab::Complete()
{
    const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Profiling"));
    IFileManager::Get().MakeDirectory(*Directory, true);
    const bool bSaved = FFileHelper::SaveStringToFile(Csv, *FPaths::Combine(Directory, TEXT("VaultBulletLab.csv")));
    const bool bPassed = bSaved && Totals[0].Hits > 0 && Totals[0].Hits == Totals[1].Hits &&
        Totals[1].CandidateChecks < Totals[0].CandidateChecks;
    UE_LOG(LogTemp, Display, TEXT("VaultBulletLab %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"));
    if (bQuit)
    {
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    }
    Destroy();
}

void AVaultBulletLab::EndPlay(EEndPlayReason::Type EndPlayReason)
{
    if (APlayerController* Player = ObservingController.Get(); Player && Player->GetViewTarget() == LabCamera.Get())
    {
        Player->SetViewTarget(PreviousViewTarget.IsValid() ? PreviousViewTarget.Get() : Player);
    }
    if (ACameraActor* Camera = LabCamera.Get())
    {
        Camera->Destroy();
    }
    Super::EndPlay(EndPlayReason);
}
