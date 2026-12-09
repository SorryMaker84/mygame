#include "VaultEnemy.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BrainComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "Navigation/PathFollowingComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "UObject/ConstructorHelpers.h"
#include "VaultCombatComponent.h"
#include "VaultDungeonPalette.h"

namespace
{
const FName TargetKey(TEXT("Target"));
const FName EngagedKey(TEXT("Engaged"));
const TAutoConsoleVariable<int32> DebugSight(
    TEXT("vault.DebugSight"), 0, TEXT("Draw Rune Vault enemy visibility traces when set to 1."), ECVF_Default);

struct FVaultEnemyTaskMemory
{
    float Elapsed = 0.0f;
};
}

AVaultEnemy::AVaultEnemy()
{
    bReplicates = true;
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = AVaultEnemyController::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bAllowTickOnDedicatedServer = false;
    bUseControllerRotationYaw = true;

    GetCapsuleComponent()->InitCapsuleSize(41.0f, 90.0f);
    GetCharacterMovement()->MaxWalkSpeed = 235.0f;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    GetCharacterMovement()->bUseControllerDesiredRotation = false;

    Combat = CreateDefaultSubobject<UVaultCombatComponent>(TEXT("Combat"));
    Combat->TeamId = 1;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

    const auto CreateVisual = [this](FName Name, UStaticMesh* ModelAsset, FVector Location, FVector Scale)
    {
        UStaticMeshComponent* Visual = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Visual->SetupAttachment(GetCapsuleComponent());
        Visual->SetStaticMesh(ModelAsset);
        Visual->SetRelativeLocation(Location);
        Visual->SetRelativeScale3D(Scale);
        Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Visual->SetGenerateOverlapEvents(false);
        Visual->SetCanEverAffectNavigation(false);
        return Visual;
    };

    Shell = CreateVisual(TEXT("Shell"), Cube.Object, FVector(0, 0, -24), FVector(0.66, 0.66, 0.88));
    Head = CreateVisual(TEXT("Head"), Sphere.Object, FVector(13, 0, 44), FVector(0.49));
    Arm = CreateVisual(TEXT("Arm"), Cube.Object, FVector(12, 48, -22), FVector(0.33, 0.22, 0.75));
}

void AVaultEnemy::Configure(bool bInBoss, FVector InHome, float InSightRange, int32 InBossPhases, float Health)
{
    bBoss = bInBoss;
    HomeLocation = InHome;
    SightRange = InSightRange;
    BossPhases = FMath::Clamp(InBossPhases, 2, 3);
    InitialHealth = FMath::Clamp(Health, 1.f, 100000.f);
    bConfigured = true;
}

void AVaultEnemy::BeginPlay()
{
    Super::BeginPlay();
    if (!bConfigured)
    {
        HomeLocation = GetActorLocation();
    }

    Combat->Initialize();
    if (HasAuthority())
    {
        Combat->OnDefeated.AddDynamic(this, &AVaultEnemy::OnCombatDefeated);
        Combat->OnVitalsChanged.AddDynamic(this, &AVaultEnemy::OnVitalsChanged);
        Combat->SetMaximumHealth(InitialHealth);
    }

    RefreshAppearance();
}

void AVaultEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
    {
        if (AAIController* AI = Cast<AAIController>(GetController()))
        {
            AI->Destroy();
        }
    }
    Super::EndPlay(EndPlayReason);
}

void AVaultEnemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AVaultEnemy, State);
    DOREPLIFETIME(AVaultEnemy, bBoss);
    DOREPLIFETIME(AVaultEnemy, Phase);
}

UAbilitySystemComponent* AVaultEnemy::GetAbilitySystemComponent() const
{
    return Combat;
}

void AVaultEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer || State == EVaultEnemyState::Defeated)
    {
        return;
    }

    const float Time = GetWorld()->GetTimeSeconds();
    const float Speed = GetVelocity().Size2D();
    const bool bStriking = State == EVaultEnemyState::Attack;
    const float Pitch = bStriking ? 58.0f * FMath::Sin(Time * 12.0f)
        : (Speed > 10.0f ? 24.0f * FMath::Sin(Time * 9.0f) : 3.0f * FMath::Sin(Time * 2.2f));
    Arm->SetRelativeRotation(FRotator(Pitch, 0, 0));
    Head->SetRelativeLocation(FVector(13, 0, (bBoss ? 55.0f : 44.0f) + FMath::Sin(Time * 4.0f) * 3.0f));
}

void AVaultEnemy::FaceTarget(const AActor& Target)
{
    FVector ToTarget = Target.GetActorLocation() - GetActorLocation();
    ToTarget.Z = 0.0;
    if (!ToTarget.IsNearlyZero())
    {
        const FRotator Direction(0.0, ToTarget.Rotation().Yaw, 0.0);
        if (AController* OwnerController = GetController())
        {
            OwnerController->SetControlRotation(Direction);
        }
        SetActorRotation(Direction);
    }
}

bool AVaultEnemy::MoveToward(FVector Goal, float ArrivalRadius)
{
    FVector Direction = Goal - GetActorLocation();
    Direction.Z = 0.0;
    AAIController* AI = Cast<AAIController>(GetController());
    if (Direction.SizeSquared() <= FMath::Square(ArrivalRadius))
    {
        if (AI && bFollowingNav)
        {
            AI->StopMovement();
        }
        bFollowingNav = false;
        return true;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    if (AI && Now >= NextNavRequestTime)
    {
        const bool bChangedDestination = FVector::DistSquared2D(LastNavDestination, Goal) > FMath::Square(60.0);
        if (!bFollowingNav || AI->GetMoveStatus() == EPathFollowingStatus::Idle || bChangedDestination)
        {
            bFollowingNav = AI->MoveToLocation(Goal, ArrivalRadius, false, true, true, false, {}, false)
                == EPathFollowingRequestResult::RequestSuccessful;
            LastNavDestination = Goal;
            NextNavRequestTime = Now + 0.26;
        }
    }
    if (AI && bFollowingNav && AI->GetMoveStatus() == EPathFollowingStatus::Moving)
    {
        return false;
    }

    // A newly opened gate can invalidate tiles until the dynamic generation job completes.
    const FRotator Heading(0.0, Direction.Rotation().Yaw, 0.0);
    if (AController* OwnerController = GetController())
    {
        OwnerController->SetControlRotation(Heading);
    }
    SetActorRotation(Heading);
    AddMovementInput(Direction.GetSafeNormal());
    return false;
}

float AVaultEnemy::GetAttackRange() const
{
    return bBoss && Phase >= 2 ? 500.0f : 170.0f;
}

void AVaultEnemy::TryAttack(const AActor& Target)
{
    if (AAIController* AI = Cast<AAIController>(GetController()))
    {
        AI->StopMovement();
        bFollowingNav = false;
    }
    FaceTarget(Target);
    const bool bAtReach = FVector::DistSquared2D(GetActorLocation(), Target.GetActorLocation()) < FMath::Square(180.0f);
    const EVaultAction Action = !bAtReach && bBoss && Phase >= 2 ? EVaultAction::Bolt : EVaultAction::Melee;
    Combat->UseAction(Action);
}

AActor* AVaultEnemy::FindVisibleOpponent() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(VaultEnemy_FindVisibleOpponent);
    const FVector Eye = GetActorLocation() + FVector(0, 0, 42);
    AActor* Best = nullptr;
    double Nearest = FMath::Square(static_cast<double>(SightRange));
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC = It->Get();
        APawn* Pawn = PC ? PC->GetPawn<APawn>() : nullptr;
        const UVaultCombatComponent* Candidate = Pawn ? Pawn->FindComponentByClass<UVaultCombatComponent>() : nullptr;
        if (!Candidate || Candidate->TeamId == Combat->TeamId || !Candidate->IsAlive())
        {
            continue;
        }

        const FVector End = Pawn->GetActorLocation() + FVector(0, 0, 35);
        const double Distance = FVector::DistSquared2D(Eye, End);
        if (Distance >= Nearest || FVector::DistSquared2D(HomeLocation, End) > FMath::Square(900.0))
        {
            continue;
        }

        // Crouching evades a distant guard outside its perception cone, unless an action made noise.
        const auto* GuardAI = Cast<AVaultEnemyController>(GetController());
        if (const auto* Character = Cast<ACharacter>(Pawn); Character && Character->bIsCrouched &&
            Distance > FMath::Square(220.0) && GuardAI && !GuardAI->HasSensed(*Pawn)) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultEnemySight), false, this);
        Query.AddIgnoredActor(Pawn);
        const bool bBlocked = GetWorld()->LineTraceTestByChannel(Eye, End, ECC_Visibility, Query);
        if (DebugSight.GetValueOnGameThread() != 0)
        {
            DrawDebugLine(GetWorld(), Eye, End, bBlocked ? FColor::Red : FColor::Green, false, 0.18f);
        }
        if (!bBlocked)
        {
            Best = Pawn;
            Nearest = Distance;
        }
    }
    return Best;
}

FVector AVaultEnemy::GetPatrolPoint() const
{
    return HomeLocation + FVector(0, PatrolIndex == 0 ? 140.0 : -140.0, 0);
}

void AVaultEnemy::SetState(EVaultEnemyState NewState)
{
    if (HasAuthority() && State != EVaultEnemyState::Defeated && State != NewState)
    {
        State = NewState;
        RefreshAppearance();
    }
}

void AVaultEnemy::OnVitalsChanged()
{
    if (!bBoss || !Combat->IsAlive() || !HasAuthority())
    {
        return;
    }
    const float Fraction = Combat->GetHealth() / FMath::Max(Combat->GetMaxHealth(), 1.0f);
    const int32 NextPhase = FMath::Min(BossPhases, Fraction <= 0.30f ? 3 : Fraction <= 0.65f ? 2 : 1);
    if (NextPhase > Phase)
    {
        Phase = NextPhase;
        GetCharacterMovement()->MaxWalkSpeed = Phase == 3 ? 380.0f : 295.0f;
        RefreshAppearance();
    }
}

void AVaultEnemy::OnCombatDefeated(AActor* Defeater)
{
    if (!HasAuthority() || State == EVaultEnemyState::Defeated)
    {
        return;
    }

    LastDefeater = Defeater;
    SetState(EVaultEnemyState::Defeated);
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (const AAIController* AI = Cast<AAIController>(GetController()))
    {
        if (UBrainComponent* Brain = AI->GetBrainComponent())
        {
            Brain->StopLogic(TEXT("Defeated"));
        }
    }

    SetLifeSpan(1.7f);
    OnEnemyDefeated.Broadcast(this, bBoss);
}

void AVaultEnemy::RefreshAppearance()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    FLinearColor Color(0.82f, 0.21f, 0.17f);
    if (State == EVaultEnemyState::Defeated)
    {
        Color = FLinearColor(0.16f, 0.16f, 0.18f);
        Shell->SetRelativeRotation(FRotator(0, 0, 84));
        Head->SetVisibility(false);
        Arm->SetVisibility(false);
    }
    else if (bBoss)
    {
        Color = Phase == 1 ? FLinearColor(0.47f, 0.25f, 1.0f)
            : Phase == 2 ? FLinearColor(1.0f, 0.36f, 0.06f) : FLinearColor(1.0f, 0.05f, 0.17f);
        Shell->SetRelativeScale3D(FVector(0.91, 0.91, 1.06));
        Head->SetRelativeScale3D(FVector(0.62));
    }

    for (UStaticMeshComponent* Piece : { Shell.Get(), Head.Get(), Arm.Get() })
    {
        VaultDungeonPalette::Tint(*Piece, Color, bBoss && State != EVaultEnemyState::Defeated ? 0.22f : 0.08f);
    }
}

void AVaultEnemyController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if (!Cast<AVaultEnemy>(InPawn))
    {
        return;
    }

    RuntimeTree = LoadObject<UBehaviorTree>(nullptr, TEXT("/Game/Course/BT_VaultGuard.BT_VaultGuard"));
    if (!RuntimeTree)
    {
        RuntimeTree = NewObject<UBehaviorTree>(this);
        PopulateTree(*RuntimeTree, *NewObject<UBlackboardData>(RuntimeTree));
    }
    RunBehaviorTree(RuntimeTree);
}

AVaultEnemyController::AVaultEnemyController()
{
    auto* Senses = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("GuardPerception"));
    SetPerceptionComponent(*Senses);
    auto* Sight = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("GuardSight"));
    Sight->SightRadius = 780;
    Sight->LoseSightRadius = 840;
    Sight->PeripheralVisionAngleDegrees = 68;
    Sight->DetectionByAffiliation = FAISenseAffiliationFilter(true, true, true);
    auto* Hearing = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("GuardHearing"));
    Hearing->HearingRange = 650;
    Hearing->SetMaxAge(1.6f);
    Hearing->DetectionByAffiliation = FAISenseAffiliationFilter(true, true, true);
    Senses->ConfigureSense(*Sight);
    Senses->ConfigureSense(*Hearing);
    Senses->SetDominantSense(Sight->GetSenseImplementation());
}

bool AVaultEnemyController::HasSensed(const AActor& Actor) const
{
    const auto* Info = GetAIPerceptionComponent()->GetActorInfo(Actor);
    return Info && Info->HasAnyCurrentStimulus();
}

bool UVaultTargetPresent::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8*) const
{
    const auto* BB = OwnerComp.GetBlackboardComponent();
    return BB && IsValid(BB->GetValueAsObject(TargetKey));
}

void AVaultEnemyController::PopulateTree(UBehaviorTree& Tree, UBlackboardData& Data)
{
    Tree.BlackboardAsset = &Data;
    Data.UpdatePersistentKey<UBlackboardKeyType_Object>(TargetKey)->BaseClass = APawn::StaticClass();
    Data.UpdatePersistentKey<UBlackboardKeyType_Bool>(EngagedKey);
    Data.UpdatePersistentKey<UBlackboardKeyType_Vector>(TEXT("PatrolPoint"));
    auto* Root = NewObject<UBTComposite_Selector>(&Tree);
    Tree.RootNode = Root;
    Root->Services.Add(NewObject<UVaultEnemySenseService>(&Tree));
    auto* Sequence = NewObject<UBTComposite_Sequence>(&Tree);
    auto& Branch = Root->Children.AddDefaulted_GetRef();
    Branch.ChildComposite = Sequence;
    Branch.Decorators.Add(NewObject<UVaultTargetPresent>(&Tree));
    auto* Engage = NewObject<UBTComposite_Selector>(&Tree);
    Sequence->Children.AddDefaulted_GetRef().ChildComposite = Engage;
    for (EVaultEnemyState Mode : {EVaultEnemyState::Attack, EVaultEnemyState::Chase,
        EVaultEnemyState::Return, EVaultEnemyState::Patrol})
    {
        auto* Task = NewObject<UVaultEnemyTacticsTask>(&Tree);
        Task->Configure(Mode);
        auto* Parent = Mode == EVaultEnemyState::Attack || Mode == EVaultEnemyState::Chase ? Engage : Root;
        Parent->Children.AddDefaulted_GetRef().ChildTask = Task;
    }
}

void UVaultEnemySenseService::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* Memory)
{
    Super::OnBecomeRelevant(OwnerComp, Memory);
    if (auto* BB = OwnerComp.GetBlackboardComponent()) BB->ClearValue(TargetKey);
}

void UVaultEnemySenseService::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* Memory)
{
    if (auto* BB = OwnerComp.GetBlackboardComponent()) BB->ClearValue(TargetKey);
    Super::OnCeaseRelevant(OwnerComp, Memory);
}

UVaultEnemySenseService::UVaultEnemySenseService()
{
    NodeName = TEXT("Observe nearby opponents");
    Interval = 0.14f;
    RandomDeviation = 0.035f;
    bCallTickOnSearchStart = true;
    INIT_SERVICE_NODE_NOTIFY_FLAGS();
}

void UVaultEnemySenseService::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
    const AAIController* Owner = OwnerComp.GetAIOwner();
    const AVaultEnemy* Enemy = Owner ? Owner->GetPawn<AVaultEnemy>() : nullptr;
    if (Enemy)
    {
        UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
        Blackboard->SetValueAsVector(TEXT("PatrolPoint"), Enemy->GetPatrolPoint());
        Blackboard->SetValueAsObject(TargetKey, Enemy->FindVisibleOpponent());
    }
}

UVaultEnemyTacticsTask::UVaultEnemyTacticsTask()
{
    INIT_TASK_NODE_NOTIFY_FLAGS();
}

void UVaultEnemyTacticsTask::Configure(EVaultEnemyState InMode)
{
    Mode = InMode;
    NodeName = StaticEnum<EVaultEnemyState>()->GetNameStringByValue(static_cast<int64>(Mode));
}

uint16 UVaultEnemyTacticsTask::GetInstanceMemorySize() const
{
    return sizeof(FVaultEnemyTaskMemory);
}

EBTNodeResult::Type UVaultEnemyTacticsTask::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    auto* Memory = reinterpret_cast<FVaultEnemyTaskMemory*>(NodeMemory);
    Memory->Elapsed = 0.0f;
    return Step(OwnerComp, Memory->Elapsed);
}

void UVaultEnemyTacticsTask::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    auto* Memory = reinterpret_cast<FVaultEnemyTaskMemory*>(NodeMemory);
    Memory->Elapsed += DeltaSeconds;
    const EBTNodeResult::Type Result = Step(OwnerComp, Memory->Elapsed);
    if (Result != EBTNodeResult::InProgress)
    {
        FinishLatentTask(OwnerComp, Result);
    }
}

EBTNodeResult::Type UVaultEnemyTacticsTask::Step(UBehaviorTreeComponent& OwnerComp, float Elapsed) const
{
    const AAIController* Owner = OwnerComp.GetAIOwner();
    AVaultEnemy* Enemy = Owner ? Owner->GetPawn<AVaultEnemy>() : nullptr;
    UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    if (!Enemy || !Enemy->GetCombat()->IsAlive() || !Blackboard)
    {
        return EBTNodeResult::Failed;
    }

    const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey));
    const bool bInAttackRange = Target
        && FVector::DistSquared2D(Target->GetActorLocation(), Enemy->GetActorLocation()) <= FMath::Square(Enemy->GetAttackRange());
    switch (Mode)
    {
    case EVaultEnemyState::Attack:
        if (!bInAttackRange)
        {
            return EBTNodeResult::Failed;
        }
        Blackboard->SetValueAsBool(EngagedKey, true);
        Enemy->SetState(Mode);
        if (Elapsed == 0.0f)
        {
            Enemy->TryAttack(*Target);
        }
        return Elapsed < 0.55f ? EBTNodeResult::InProgress : EBTNodeResult::Succeeded;

    case EVaultEnemyState::Chase:
        if (!Target || bInAttackRange || Elapsed >= 3.0f)
        {
            return EBTNodeResult::Failed;
        }
        Blackboard->SetValueAsBool(EngagedKey, true);
        Enemy->SetState(Mode);
        Enemy->MoveToward(Target->GetActorLocation(), Enemy->GetAttackRange() - 20.0f);
        return EBTNodeResult::InProgress;

    case EVaultEnemyState::Return:
        if (Target || !Blackboard->GetValueAsBool(EngagedKey))
        {
            return EBTNodeResult::Failed;
        }
        Enemy->SetState(Mode);
        if (Enemy->MoveToward(Enemy->GetHomeLocation(), 28.0f))
        {
            Blackboard->SetValueAsBool(EngagedKey, false);
            return EBTNodeResult::Succeeded;
        }
        return EBTNodeResult::InProgress;

    case EVaultEnemyState::Patrol:
        if (Target)
        {
            // Restart root selection so a newly observed target preempts the patrol.
            return EBTNodeResult::Succeeded;
        }
        Enemy->SetState(Mode);
        if (Enemy->MoveToward(Blackboard->GetValueAsVector(TEXT("PatrolPoint")), 34.0f))
        {
            Enemy->AdvancePatrol();
            return EBTNodeResult::Succeeded;
        }
        return EBTNodeResult::InProgress;

    default:
        return EBTNodeResult::Failed;
    }
}
