#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaultBulletLab.generated.h"

class ACameraActor;
class APlayerController;
class UInstancedStaticMeshComponent;

/** A self-contained, deterministic comparison for the chapter 15 bullet exercise. */
UCLASS()
class AVaultBulletLab : public AActor
{
    GENERATED_BODY()

public:
    AVaultBulletLab();
    static void Start(UWorld& World, bool bQuitWhenDone);
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
    struct FBullet
    {
        FVector Position = FVector::ZeroVector;
        FVector LastCollisionCheck = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        bool bHit = false;
    };

    struct FMeasurements
    {
        double Milliseconds = 0.0;
        int64 CandidateChecks = 0;
        int32 Hits = 0;
    };

    void Prepare();
    void ReuseBulletSlots(int32 Wave);
    void SimulateFrame(FMeasurements& Frame);
    bool SweepBullet(const FBullet& Bullet, FMeasurements& Frame) const;
    void RenderBullets();
    void Complete();

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> BulletMeshes;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> TargetMeshes;

    TWeakObjectPtr<APlayerController> ObservingController;
    TWeakObjectPtr<AActor> PreviousViewTarget;
    TWeakObjectPtr<ACameraActor> LabCamera;
    TArray<FBullet> BulletSlots;
    TArray<int32> ActiveSlots;
    TArray<int32> AvailableSlots;
    TArray<FTransform> BulletTransforms;
    TArray<FVector> Targets;
    TMap<FIntPoint, TArray<int32>> TargetGrid;
    FString Csv;
    FMeasurements Totals[2];
    int32 FrameInMode = 0;
    int32 Mode = 0;
    bool bQuit = false;
};
