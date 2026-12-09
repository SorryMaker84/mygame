#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "VaultPerformance.generated.h"

class UStaticMeshComponent;

UCLASS()
class AVaultBenchmarkMarker : public AActor
{
    GENERATED_BODY()

public:
    AVaultBenchmarkMarker();

private:
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Mesh;
};

UCLASS()
class UVaultPerformance : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    void RunComparison(int32 MarkerCount, int32 SampleCount, bool bQuitWhenDone = false);
    virtual void Deinitialize() override;

private:
    void MeasureSample();
    void Finish();
    void ResetMarkers(TArray<TObjectPtr<AVaultBenchmarkMarker>>& Markers);
    AVaultBenchmarkMarker* SpawnMarker();

    UPROPERTY(Transient)
    TArray<TObjectPtr<AVaultBenchmarkMarker>> Pool;

    TArray<double> SpawnSamples;
    TArray<double> PoolSamples;
    FTimerHandle SampleTimer;
    int32 MarkerCount = 0;
    int32 SamplesPerMode = 0;
    bool bQuit = false;
};
