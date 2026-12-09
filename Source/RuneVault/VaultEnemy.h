#pragma once

#include "AbilitySystemInterface.h"
#include "AIController.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BTTaskNode.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "VaultEnemy.generated.h"

class AActor;
class AVaultEnemy;
class UAbilitySystemComponent;
class UBehaviorTree;
class UVaultCombatComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EVaultEnemyState : uint8
{
    Patrol,
    Chase,
    Attack,
    Return,
    Defeated
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FVaultEnemyDefeated, AVaultEnemy*, bool);

UCLASS()
class RUNEVAULT_API AVaultEnemy : public ACharacter, public IAbilitySystemInterface
{
    GENERATED_BODY()

public:
    AVaultEnemy();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual void Tick(float DeltaSeconds) override;

    void Configure(bool bInBoss, FVector InHome, float InSightRange = 650.0f, int32 InBossPhases = 3, float Health = 100.f);
    bool MoveToward(FVector Goal, float ArrivalRadius);
    void FaceTarget(const AActor& Target);
    void TryAttack(const AActor& Target);
    AActor* FindVisibleOpponent() const;
    FVector GetPatrolPoint() const;
    void AdvancePatrol() { PatrolIndex = 1 - PatrolIndex; }
    void SetState(EVaultEnemyState NewState);

    FVector GetHomeLocation() const { return HomeLocation; }
    AActor* GetLastDefeater() const { return LastDefeater.Get(); }
    UVaultCombatComponent* GetCombat() const { return Combat; }

    UFUNCTION(BlueprintPure, Category="Vault|Enemy")
    bool IsBoss() const { return bBoss; }

    UFUNCTION(BlueprintPure, Category="Vault|Enemy")
    int32 GetBossPhase() const { return Phase; }

    UFUNCTION(BlueprintPure, Category="Vault|Enemy")
    EVaultEnemyState GetState() const { return State; }

    UFUNCTION(BlueprintPure, Category="Vault|Enemy")
    float GetAttackRange() const;

    FVaultEnemyDefeated OnEnemyDefeated;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UFUNCTION()
    void OnVitalsChanged();

    UFUNCTION()
    void OnCombatDefeated(AActor* Defeater);

    UFUNCTION()
    void RefreshAppearance();

    UPROPERTY(VisibleAnywhere, Category="Vault|Enemy")
    TObjectPtr<UVaultCombatComponent> Combat;

    UPROPERTY(VisibleAnywhere, Category="Vault|Enemy")
    TObjectPtr<UStaticMeshComponent> Shell;

    UPROPERTY(VisibleAnywhere, Category="Vault|Enemy")
    TObjectPtr<UStaticMeshComponent> Head;

    UPROPERTY(VisibleAnywhere, Category="Vault|Enemy")
    TObjectPtr<UStaticMeshComponent> Arm;

    UPROPERTY(ReplicatedUsing=RefreshAppearance)
    EVaultEnemyState State = EVaultEnemyState::Patrol;

    UPROPERTY(ReplicatedUsing=RefreshAppearance)
    bool bBoss = false;

    UPROPERTY(ReplicatedUsing=RefreshAppearance)
    int32 Phase = 1;

    TWeakObjectPtr<AActor> LastDefeater;
    FVector HomeLocation = FVector::ZeroVector;
    FVector LastNavDestination = FVector::ZeroVector;
    double NextNavRequestTime = 0.0;
    float SightRange = 650.0f;
    int32 PatrolIndex = 0;
    int32 BossPhases = 3;
    float InitialHealth = 100.f;
    bool bConfigured = false;
    bool bFollowingNav = false;
};

UCLASS()
class RUNEVAULT_API AVaultEnemyController : public AAIController
{
    GENERATED_BODY()

public:
    AVaultEnemyController();
    static void PopulateTree(UBehaviorTree& Tree, class UBlackboardData& Data);
    bool HasSensed(const AActor& Actor) const;

protected:
    virtual void OnPossess(APawn* InPawn) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UBehaviorTree> RuntimeTree;
};

UCLASS()
class RUNEVAULT_API UVaultTargetPresent : public UBTDecorator
{
    GENERATED_BODY()
protected:
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
};

UCLASS()
class RUNEVAULT_API UVaultEnemySenseService : public UBTService
{
    GENERATED_BODY()

public:
    UVaultEnemySenseService();

protected:
    virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};

UCLASS()
class RUNEVAULT_API UVaultEnemyTacticsTask : public UBTTaskNode
{
    GENERATED_BODY()

public:
    UVaultEnemyTacticsTask();
    void Configure(EVaultEnemyState InMode);
    virtual uint16 GetInstanceMemorySize() const override;
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

private:
    EBTNodeResult::Type Step(UBehaviorTreeComponent& OwnerComp, float Elapsed) const;

    // The behavior tree manager duplicates node templates before running them.
    UPROPERTY(EditAnywhere, Category="Tactics")
    EVaultEnemyState Mode = EVaultEnemyState::Patrol;
};
