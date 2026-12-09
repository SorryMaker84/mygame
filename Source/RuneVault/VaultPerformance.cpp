#include "VaultPerformance.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AVaultBenchmarkMarker::AVaultBenchmarkMarker()
{
    bReplicates = false;
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Payload"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Asset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (Asset.Succeeded())
    {
        Mesh->SetStaticMesh(Asset.Object);
    }
    SetActorHiddenInGame(true);
}

void UVaultPerformance::RunComparison(int32 Count, int32 SampleCount, bool bQuitWhenDone)
{
    if (GetWorld()->GetTimerManager().IsTimerActive(SampleTimer))
    {
        return;
    }

    MarkerCount = FMath::Clamp(Count, 8, 256);
    SamplesPerMode = FMath::Clamp(SampleCount, 20, 150);
    bQuit = bQuitWhenDone;
    SpawnSamples.Reset(SamplesPerMode);
    PoolSamples.Reset(SamplesPerMode);
    Pool.Reserve(MarkerCount);
    for (int32 Index = 0; Index < MarkerCount; ++Index)
    {
        if (AVaultBenchmarkMarker* Marker = SpawnMarker())
        {
            Pool.Add(Marker);
        }
    }

    if (Pool.Num() != MarkerCount)
    {
        UE_LOG(LogTemp, Error, TEXT("RuneVault benchmark could not initialize its pool."));
        ResetMarkers(Pool);
        if (bQuit)
        {
            FPlatformMisc::RequestExitWithStatus(false, 1);
        }
        return;
    }
    GetWorld()->GetTimerManager().SetTimer(SampleTimer, this, &UVaultPerformance::MeasureSample, 0.035f, true);
}

AVaultBenchmarkMarker* UVaultPerformance::SpawnMarker()
{
    FActorSpawnParameters Parameters;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return GetWorld()->SpawnActor<AVaultBenchmarkMarker>(FVector(0, 0, -2000), FRotator::ZeroRotator, Parameters);
}

void UVaultPerformance::MeasureSample()
{
    const bool bPool = PoolSamples.Num() < SpawnSamples.Num();
    TArray<TObjectPtr<AVaultBenchmarkMarker>> TransientMarkers;
    if (!bPool)
    {
        TransientMarkers.Reserve(MarkerCount);
    }

    const int32 SampleIndex = bPool ? PoolSamples.Num() : SpawnSamples.Num();
    uint64 Begin = FPlatformTime::Cycles64();
    if (bPool)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(RuneVault_MarkerReuse);
        for (int32 Index = 0; Index < Pool.Num(); ++Index)
        {
            Pool[Index]->SetActorLocation(FVector(Index * 25, SampleIndex * 11, -2010));
        }
    }
    else
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(RuneVault_MarkerAllocate);
        for (int32 Index = 0; Index < MarkerCount; ++Index)
        {
            if (AVaultBenchmarkMarker* Marker = SpawnMarker())
            {
                TransientMarkers.Add(Marker);
                Marker->SetActorLocation(FVector(Index * 25, SampleIndex * 11, -2010));
            }
        }
        ResetMarkers(TransientMarkers);
    }
    const double Milliseconds = FPlatformTime::ToMilliseconds64(FPlatformTime::Cycles64() - Begin);
    (bPool ? PoolSamples : SpawnSamples).Add(Milliseconds);

    if (PoolSamples.Num() == SamplesPerMode)
    {
        Finish();
    }
}

void UVaultPerformance::ResetMarkers(TArray<TObjectPtr<AVaultBenchmarkMarker>>& Markers)
{
    for (AVaultBenchmarkMarker* Marker : Markers)
    {
        if (IsValid(Marker))
        {
            Marker->Destroy();
        }
    }
    Markers.Reset();
}

void UVaultPerformance::Finish()
{
    GetWorld()->GetTimerManager().ClearTimer(SampleTimer);
    ResetMarkers(Pool);

    FString Csv = TEXT("mode,sample,markers,milliseconds\n");
    const auto Report = [&Csv, this](const TCHAR* Mode, const TArray<double>& Samples)
    {
        double Total = 0.0;
        for (int32 Index = 0; Index < Samples.Num(); ++Index)
        {
            Csv += FString::Printf(TEXT("%s,%d,%d,%.6f\n"), Mode, Index + 1, MarkerCount, Samples[Index]);
            Total += Samples[Index];
        }
        TArray<double> Ordered = Samples;
        Ordered.Sort();
        const int32 P95 = FMath::Clamp(FMath::CeilToInt(Ordered.Num() * 0.95) - 1, 0, Ordered.Num() - 1);
        UE_LOG(LogTemp, Display, TEXT("RuneVaultProfile %s: %d samples x %d markers, mean %.3f ms, p95 %.3f ms"),
            Mode, Samples.Num(), MarkerCount, Total / Samples.Num(), Ordered[P95]);
    };
    Report(TEXT("allocate"), SpawnSamples);
    Report(TEXT("reuse"), PoolSamples);

    const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Profiling"));
    IFileManager::Get().MakeDirectory(*Directory, true);
    const bool bSaved = FFileHelper::SaveStringToFile(Csv, *FPaths::Combine(Directory, TEXT("VaultMarkerComparison.csv")));
    UE_LOG(LogTemp, Display, TEXT("RuneVaultProfile %s"), bSaved ? TEXT("PASS") : TEXT("FAIL"));
    if (bQuit)
    {
        FPlatformMisc::RequestExitWithStatus(false, bSaved ? 0 : 1);
    }
}

void UVaultPerformance::Deinitialize()
{
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(SampleTimer);
    }
    ResetMarkers(Pool);
    Super::Deinitialize();
}
