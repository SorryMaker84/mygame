#include "VaultDungeon.h"
#include "VaultEncounter.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "VaultCombatComponent.h"
#include "VaultDungeonHazard.h"
#include "VaultDungeonPalette.h"
#include "VaultDungeonSign.h"
#include "VaultEnemy.h"

namespace
{
constexpr double RoomHalfLength = 1150.0;
constexpr double RoomHalfWidth = 740.0;
const FVector KeyGateBase(0, 0, 126);
const FVector ExitGateBase(1120, 0, 128);
const FVector ExitCenter(1030, 0, 95);

void UpdateGateSign(UWidgetComponent& Widget, const FText& Text, const FLinearColor& Color)
{
    Widget.SetHiddenInGame(false);
    Widget.InitWidget();
    if (UVaultDungeonSign* Sign = Cast<UVaultDungeonSign>(Widget.GetUserWidgetObject()))
    {
        Sign->SetLabel(Text, Color);
        Widget.RequestRedraw();
    }
}

void AddBox(UInstancedStaticMeshComponent& Mesh, const FVector& Position, const FVector& Size)
{
    Mesh.AddInstance(FTransform(FQuat::Identity, Position, Size / 100.0));
}
}

AVaultDungeon::AVaultDungeon()
{
    bReplicates = true;
    bAlwaysRelevant = true;

    Origin = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
    SetRootComponent(Origin);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    const auto CreateInstances = [this](FName Name, UStaticMesh* Model, bool bSolid)
    {
        auto* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
        Mesh->SetupAttachment(Origin);
        Mesh->SetStaticMesh(Model);
        Mesh->SetGenerateOverlapEvents(false);
        if (bSolid)
        {
            Mesh->SetCollisionProfileName(TEXT("BlockAll"));
        }
        else
        {
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCanEverAffectNavigation(false);
        }
        return Mesh;
    };
    SolidLayout = CreateInstances(TEXT("FloorAndWalls"), Cube.Object, true);
    LightTiles = CreateInstances(TEXT("LightInlays"), Cube.Object, false);
    DarkTiles = CreateInstances(TEXT("DarkInlays"), Cube.Object, false);
    Trim = CreateInstances(TEXT("ArchitecturalTrim"), Cube.Object, false);

    const auto CreateGate = [this](FName Name, UStaticMesh* Model, FVector Position, FVector Scale)
    {
        auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Mesh->SetupAttachment(Origin);
        Mesh->SetStaticMesh(Model);
        Mesh->SetRelativeLocation(Position);
        Mesh->SetRelativeScale3D(Scale);
        Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        return Mesh;
    };
    KeyGate = CreateGate(TEXT("RuneGate"), Cube.Object, KeyGateBase, FVector(0.4, 3.55, 2.52));
    ExitGate = CreateGate(TEXT("ExitGate"), Cube.Object, ExitGateBase, FVector(0.4, 3.0, 2.56));

    const auto CreateSign = [this](FName Name, FVector Position)
    {
        auto* Widget = CreateDefaultSubobject<UWidgetComponent>(Name);
        Widget->SetupAttachment(Origin);
        Widget->SetRelativeLocation(Position);
        Widget->SetRelativeRotation(FRotator(0, 180, 0));
        Widget->SetRelativeScale3D(FVector(0.66));
        Widget->SetWidgetClass(UVaultDungeonSign::StaticClass());
        Widget->SetDrawSize(FVector2D(420, 90));
        Widget->SetWidgetSpace(EWidgetSpace::World);
        Widget->SetBlendMode(EWidgetBlendMode::Transparent);
        Widget->SetBackgroundColor(FLinearColor::Transparent);
        Widget->SetManuallyRedraw(true);
        Widget->SetWindowFocusable(false);
        Widget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Widget->SetCanEverAffectNavigation(false);
        Widget->SetHiddenInGame(true);
        return Widget;
    };
    KeyGateSign = CreateSign(TEXT("RuneGateSign"), FVector(-45, 0, 298));
    ExitSign = CreateSign(TEXT("ExitGateSign"), FVector(1090, 0, 298));

    ExitTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("ExitTrigger"));
    ExitTrigger->SetupAttachment(Origin);
    ExitTrigger->SetRelativeLocation(ExitCenter);
    ExitTrigger->InitBoxExtent(FVector(64, 128, 96));
    ExitTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ExitTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    ExitTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    ExitTrigger->SetGenerateOverlapEvents(true);
    ExitTrigger->SetCanEverAffectNavigation(false);

    KeyLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("DungeonKeyLight"));
    KeyLight->SetupAttachment(Origin);
    KeyLight->SetRelativeRotation(FRotator(-60, -32, 0));
    KeyLight->SetIntensity(5.2f);
    KeyLight->SetLightColor(FLinearColor(0.83f, 0.89f, 1.0f));

    const auto CreateRoomLight = [this](FName Name, FVector Location, FLinearColor Color)
    {
        auto* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
        Light->SetupAttachment(Origin);
        Light->SetRelativeLocation(Location);
        Light->SetIntensity(12500.0f);
        Light->SetAttenuationRadius(1300.0f);
        Light->SetLightColor(Color);
        Light->SetCastShadows(false);
        return Light;
    };
    WestLight = CreateRoomLight(TEXT("WestRoomLight"), FVector(-560, -80, 280), FLinearColor(0.52f, 0.78f, 1.0f));
    EastLight = CreateRoomLight(TEXT("EastRoomLight"), FVector(650, 110, 320), FLinearColor(1.0f, 0.73f, 0.43f));
}

void AVaultDungeon::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority())
    {
        ExitTrigger->OnComponentBeginOverlap.AddDynamic(this, &AVaultDungeon::HandleExitOverlap);
    }
}

void AVaultDungeon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AVaultDungeon, FloorIndex);
    DOREPLIFETIME(AVaultDungeon, bKeyGateUnlocked);
    DOREPLIFETIME(AVaultDungeon, bExitUnlocked);
    DOREPLIFETIME(AVaultDungeon, Enemies);
    DOREPLIFETIME(AVaultDungeon, Pickups);
}

FTransform AVaultDungeon::GetPlayerStartTransform(int32 PlayerIndex) const
{
    const int32 Slot = FMath::Max(0, PlayerIndex);
    const double Column = Slot % 2 == 0 ? -110.0 : 110.0;
    const double Row = FMath::Min(Slot / 2, 3) * 120.0;
    return FTransform(GetActorRotation(), GetActorTransform().TransformPosition(FVector(-930, Column + Row, 108)));
}

FBox2D AVaultDungeon::GetMapBounds() const
{
    FBox2D Bounds(ForceInit);
    for (const double X : { -RoomHalfLength, RoomHalfLength })
    {
        for (const double Y : { -RoomHalfWidth, RoomHalfWidth })
        {
            Bounds += FVector2D(GetActorTransform().TransformPosition(FVector(X, Y, 0)));
        }
    }
    return Bounds;
}

FVector AVaultDungeon::GetExitLocation() const
{
    return ExitTrigger->GetComponentLocation();
}

const FVaultFloorRow& AVaultDungeon::FindFloorRow(int32 Index)
{
    const auto Key = FName(*FString::Printf(TEXT("Floor%d"), Index));
    if (FloorData && FloorData->GetRowStruct() == FVaultFloorRow::StaticStruct())
    {
        if (const FVaultFloorRow* Row = FloorData->FindRow<FVaultFloorRow>(Key, TEXT("Vault floor"), false))
        {
            return *Row;
        }
    }

    if (!RuntimeFloorData)
    {
        RuntimeFloorData = NewObject<UDataTable>(this);
        RuntimeFloorData->RowStruct = FVaultFloorRow::StaticStruct();

        FVaultFloorRow FirstFloor;
        FirstFloor.bBoss = true;
        RuntimeFloorData->AddRow(TEXT("Floor1"), FirstFloor);

        FVaultFloorRow SecondFloor;
        SecondFloor.EnemyCount = 3;
        SecondFloor.bBoss = true;
        SecondFloor.GoldPerPickup = 18;
        SecondFloor.TrapDamage = 17.0f;
        SecondFloor.TrapInterval = 1.65f;
        RuntimeFloorData->AddRow(TEXT("Floor2"), SecondFloor);
    }
    return *RuntimeFloorData->FindRow<FVaultFloorRow>(Key, TEXT("Built-in vault floor"));
}

void AVaultDungeon::BuildFloor(int32 InFloorIndex, int32 RunSeed)
{
    if (!HasAuthority() || bChangingFloor)
    {
        return;
    }

    TGuardValue<bool> ChangingFloor(bChangingFloor, true);
    ExitTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    bExitUnlocked = false;
    bKeyGateUnlocked = false;
    bExitConsumed = false;
    ClearSpawnedActors();

    FloorIndex = FMath::Clamp(InFloorIndex, 1, 2);
    RebuildLayout();
    const FVaultFloorRow& Row = FindFloorRow(FloorIndex);
    Encounter = LoadObject<UVaultEncounter>(nullptr, TEXT("/Game/Course/DA_VaultEncounter.DA_VaultEncounter"));
    FRandomStream Random(RunSeed + FloorIndex);
    const float Spread = Encounter ? FMath::Clamp(Encounter->PositionVariation, 0.f, 90.f) : 0.f;
    const auto Offset = [&Random, Spread]() { return Random.FRandRange(-Spread, Spread); };
    SpawnPickup(EVaultPickupKind::Gold, Row.GoldPerPickup, FVector(-694, -262 + Offset(), 65));
    SpawnPickup(EVaultPickupKind::Gold, Row.GoldPerPickup, FVector(298, 328, 65));
    SpawnPickup(EVaultPickupKind::Potion, 1, FVector(-934, 352, 65));
    SpawnPickup(EVaultPickupKind::RuneKey, 1, FVector(-477 + Offset(), 255 + Offset(), 67));
    SpawnPickup(EVaultPickupKind::Relic, 1, FVector(807 + Offset(), -427 + Offset(), 70));

    const FVector EnemyPositions[] = { FVector(-272, -245, 92), FVector(542, 277, 92), FVector(570, -380, 92) };
    for (int32 Index = 0; Index < FMath::Clamp(Row.EnemyCount, 0, static_cast<int32>(UE_ARRAY_COUNT(EnemyPositions))); ++Index)
    {
        SpawnEnemy(false, EnemyPositions[Index] + FVector(0, Offset(), 0));
    }
    if (Row.bBoss)
    {
        SpawnEnemy(true, FVector(818, 22, 92));
    }

    SpawnEnvironmentalActors(Row);
    ForceNetUpdate();
}

void AVaultDungeon::RebuildLayout()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(VaultDungeon_RebuildLayout);
    SolidLayout->ClearInstances();
    LightTiles->ClearInstances();
    DarkTiles->ClearInstances();
    Trim->ClearInstances();
    if (FloorIndex < 1)
    {
        return;
    }

    AddBox(*SolidLayout, FVector(0, 0, -22), FVector(2330, 1500, 44));
    for (const double Y : { -760.0, 760.0 })
    {
        AddBox(*SolidLayout, FVector(0, Y, 120), FVector(2360, 36, 240));
        AddBox(*Trim, FVector(0, Y, 245), FVector(2360, 53, 14));
    }
    for (const double X : { -1170.0, 1170.0 })
    {
        AddBox(*SolidLayout, FVector(X, 0, 120), FVector(36, 1540, 240));
        AddBox(*Trim, FVector(X, 0, 245), FVector(53, 1540, 14));
    }
    for (const double Y : { -470.0, 470.0 })
    {
        AddBox(*SolidLayout, FVector(0, Y, 116), FVector(44, 575, 232));
        AddBox(*Trim, FVector(0, Y, 239), FVector(64, 585, 14));
    }

    for (int32 XIndex = 0; XIndex < 14; ++XIndex)
    {
        for (int32 YIndex = 0; YIndex < 9; ++YIndex)
        {
            UInstancedStaticMeshComponent& Layer = (XIndex + YIndex) % 2 == 0 ? *LightTiles : *DarkTiles;
            const FVector Center(-1066 + 164 * XIndex, -656 + 164 * YIndex, 1.0);
            AddBox(Layer, Center, FVector(160, 160, 2));
        }
    }

    for (const double X : { -1104.0, -770.0, -390.0, 387.0, 780.0, 1102.0 })
    {
        for (const double Y : { -707.0, 707.0 })
        {
            AddBox(*Trim, FVector(X, Y, 105), FVector(74, 66, 210));
            AddBox(*Trim, FVector(X, Y, 220), FVector(90, 83, 17));
        }
    }

    if (GetNetMode() != NM_DedicatedServer)
    {
        VaultDungeonPalette::Tint(*SolidLayout, FLinearColor(0.095f, 0.18f, 0.24f), 0.04f);
        VaultDungeonPalette::Tint(*LightTiles, FloorIndex == 1 ? FLinearColor(0.10f, 0.24f, 0.31f) : FLinearColor(0.22f, 0.11f, 0.23f), 0.04f);
        VaultDungeonPalette::Tint(*DarkTiles, FloorIndex == 1 ? FLinearColor(0.07f, 0.17f, 0.24f) : FLinearColor(0.15f, 0.075f, 0.17f), 0.04f);
        VaultDungeonPalette::Tint(*Trim, FLinearColor(0.13f, 0.33f, 0.43f), 0.09f);
        EastLight->SetLightColor(FloorIndex == 1 ? FLinearColor(1.0f, 0.73f, 0.43f) : FLinearColor(0.95f, 0.36f, 0.64f));
    }
    RefreshGateStates();
}

void AVaultDungeon::RefreshGateStates()
{
    if (FloorIndex == 0)
    {
        return;
    }

    // Disable an opening gate before moving its blocker. Keep cosmetic client updates out of authority overlap logic.
    KeyGate->SetCollisionEnabled(bKeyGateUnlocked ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    ExitGate->SetCollisionEnabled(bExitUnlocked ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    KeyGate->SetRelativeLocation(KeyGateBase + FVector(0, 0, bKeyGateUnlocked ? 185.0 : 0.0));
    ExitGate->SetRelativeLocation(ExitGateBase + FVector(0, 0, bExitUnlocked ? 175.0 : 0.0));
    if (GetNetMode() != NM_DedicatedServer)
    {
        const FLinearColor Locked(0.60f, 0.13f, 0.11f);
        const FLinearColor Amber(1.0f, 0.48f, 0.055f);
        const FLinearColor Open(0.14f, 0.85f, 0.63f);
        VaultDungeonPalette::Tint(*KeyGate, bKeyGateUnlocked ? Open : FLinearColor(0.45f, 0.19f, 0.055f), 0.14f);
        VaultDungeonPalette::Tint(*ExitGate, bExitUnlocked ? Open : Locked, 0.14f);
        if (FApp::CanEverRender())
        {
            UpdateGateSign(*KeyGateSign, bKeyGateUnlocked
                ? NSLOCTEXT("VaultDungeon", "RuneGateOpen", "符文门已开启")
                : NSLOCTEXT("VaultDungeon", "RuneKeyRequired", "需要符文钥匙"),
                bKeyGateUnlocked ? Open : Amber);
            UpdateGateSign(*ExitSign, bExitUnlocked
                ? NSLOCTEXT("VaultDungeon", "ExitOpen", "出口已开启")
                : NSLOCTEXT("VaultDungeon", "ExitLocked", "出口未解锁"),
                bExitUnlocked ? Open : FLinearColor(1.0f, 0.32f, 0.26f));
        }
    }

    if (HasAuthority())
    {
        const bool bEnableTrigger = bExitUnlocked && !bChangingFloor && !bExitConsumed;
        ExitTrigger->SetCollisionEnabled(bEnableTrigger ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    }
}

void AVaultDungeon::SetKeyGateUnlocked(bool bUnlocked)
{
    if (HasAuthority() && !bChangingFloor && bKeyGateUnlocked != bUnlocked)
    {
        bKeyGateUnlocked = bUnlocked;
        RefreshGateStates();
        ForceNetUpdate();
    }
}

void AVaultDungeon::SetExitUnlocked(bool bUnlocked)
{
    if (HasAuthority() && !bChangingFloor && bExitUnlocked != bUnlocked)
    {
        bExitUnlocked = bUnlocked;
        RefreshGateStates();
        ForceNetUpdate();
    }
}

void AVaultDungeon::HandleExitOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor,
    UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& Hit)
{
    TryDispatchExit(Cast<APawn>(OtherActor));
}

void AVaultDungeon::TryDispatchExit(APawn* Pawn)
{
    if (!HasAuthority() || bChangingFloor || !bExitUnlocked || bExitConsumed || !Pawn || !Pawn->IsPlayerControlled())
    {
        return;
    }

    const UVaultCombatComponent* Combat = Pawn->FindComponentByClass<UVaultCombatComponent>();
    if (!Combat || Combat->TeamId != 0 || !Combat->IsAlive())
    {
        return;
    }

    bExitConsumed = true;
    ExitTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    OnExitReached.Broadcast(Pawn);
}

void AVaultDungeon::SpawnPickup(EVaultPickupKind Kind, int32 Amount, FVector LocalPosition)
{
    const FTransform Transform(GetActorRotation(), GetActorTransform().TransformPosition(LocalPosition));
    AVaultPickup* Pickup = GetWorld()->SpawnActorDeferred<AVaultPickup>(
        AVaultPickup::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Pickup)
    {
        Pickup->Configure(Kind, Amount);
        Pickup->OnCollected.AddWeakLambda(this, [this](APawn* Pawn, EVaultPickupKind CollectedKind, int32 Count)
        {
            OnPickup.Broadcast(Pawn, CollectedKind, Count);
        });
        Pickups.Add(Pickup);
        SpawnedActors.Add(Pickup);
        Pickup->FinishSpawning(Transform);
    }
}

void AVaultDungeon::SpawnEnemy(bool bBoss, FVector LocalPosition)
{
    const FVector Position = GetActorTransform().TransformPosition(LocalPosition);
    const FTransform Transform(GetActorRotation().Quaternion() * FRotator(0, 180, 0).Quaternion(), Position);
    AVaultEnemy* Enemy = GetWorld()->SpawnActorDeferred<AVaultEnemy>(
        AVaultEnemy::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Enemy)
    {
        const FName Row = !bBoss ? TEXT("Guard") : FloorIndex == 1 ? TEXT("Warden") : TEXT("Overseer");
        const auto* Stats = Encounter && Encounter->Monsters
            ? Encounter->Monsters->FindRow<FVaultMonsterRow>(Row, TEXT("Vault encounter")) : nullptr;
        Enemy->Configure(bBoss, Position, Stats ? Stats->Sight : 620.f, Stats ? Stats->Phases : FloorIndex + 1,
            Stats ? Stats->Health : 100.f);
        Enemy->OnEnemyDefeated.AddWeakLambda(this, [this](AVaultEnemy* Defeated, bool bDefeatedBoss)
        {
            OnEnemyDefeated.Broadcast(Defeated, bDefeatedBoss);
        });
        Enemies.Add(Enemy);
        SpawnedActors.Add(Enemy);
        Enemy->FinishSpawning(Transform);
    }
}

void AVaultDungeon::SpawnEnvironmentalActors(const FVaultFloorRow& Row)
{
    const FVector TrapPosition = GetActorTransform().TransformPosition(FVector(316, -115, 7));
    const FTransform TrapTransform(GetActorRotation(), TrapPosition);
    AVaultDungeonHazard* Hazard = GetWorld()->SpawnActorDeferred<AVaultDungeonHazard>(
        AVaultDungeonHazard::StaticClass(), TrapTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Hazard)
    {
        Hazard->Configure(Row.TrapDamage, Row.TrapInterval);
        SpawnedActors.Add(Hazard);
        Hazard->FinishSpawning(TrapTransform);
    }

    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    // The navigation volume can use component bounds, so a shipped level brush is unnecessary.
    if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
    {
        const FVector Center = GetActorTransform().TransformPosition(FVector(0, 0, 125));
        if (ANavMeshBoundsVolume* Volume = GetWorld()->SpawnActor<ANavMeshBoundsVolume>(Center, GetActorRotation(), Params))
        {
            UBoxComponent* Bounds = NewObject<UBoxComponent>(Volume, TEXT("RuntimeBounds"));
            Bounds->SetupAttachment(Volume->GetRootComponent());
            Bounds->InitBoxExtent(FVector(RoomHalfLength, RoomHalfWidth, 260));
            Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Bounds->SetGenerateOverlapEvents(false);
            Bounds->SetCanEverAffectNavigation(false);
            Volume->AddInstanceComponent(Bounds);
            Bounds->RegisterComponent();
            Nav->OnNavigationBoundsUpdated(Volume);
            SpawnedActors.Add(Volume);
        }
    }

    const FVector CratePosition = GetActorTransform().TransformPosition(FVector(303, -163, 64));
    if (AVaultDungeonCrate* Crate = GetWorld()->SpawnActor<AVaultDungeonCrate>(CratePosition, GetActorRotation(), Params))
    {
        SpawnedActors.Add(Crate);
    }
    const FVector StudyPosition = GetActorTransform().TransformPosition(FVector(380, -505, 133));
    if (auto* Study = GetWorld()->SpawnActor<AVaultDungeonPhysicsStudy>(StudyPosition, GetActorRotation(), Params))
    {
        SpawnedActors.Add(Study);
    }
}

void AVaultDungeon::ClearSpawnedActors()
{
    for (AActor* Actor : SpawnedActors)
    {
        if (IsValid(Actor))
        {
            Actor->Destroy();
        }
    }
    SpawnedActors.Reset();
    Enemies.Reset();
    Pickups.Reset();
}

TArray<AVaultEnemy*> AVaultDungeon::GetLiveEnemies() const
{
    TArray<AVaultEnemy*> Live;
    for (AVaultEnemy* Enemy : Enemies)
    {
        if (IsValid(Enemy) && Enemy->GetState() != EVaultEnemyState::Defeated)
        {
            Live.Add(Enemy);
        }
    }
    return Live;
}

TArray<AVaultPickup*> AVaultDungeon::GetPickups() const
{
    TArray<AVaultPickup*> Live;
    for (AVaultPickup* Pickup : Pickups)
    {
        if (IsValid(Pickup))
        {
            Live.Add(Pickup);
        }
    }
    return Live;
}
