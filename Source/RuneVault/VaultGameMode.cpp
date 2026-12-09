#include "VaultGameMode.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "VaultCharacter.h"
#include "VaultCombatTests.h"
#include "VaultBulletLab.h"
#include "VaultDungeon.h"
#include "VaultDungeonTests.h"
#include "VaultEnemy.h"
#include "VaultHUD.h"
#include "VaultPickup.h"
#include "VaultPerformance.h"
#include "VaultPlayerController.h"
#include "VaultPlayerState.h"
#include "VaultProgress.h"

#include "VaultSaveSubsystem.h"
#include "Engine/GameInstance.h"

AVaultGameMode::AVaultGameMode()
{
    GameStateClass = AVaultGameState::StaticClass();
    PlayerStateClass = AVaultPlayerState::StaticClass();
    PlayerControllerClass = AVaultPlayerController::StaticClass();
    DefaultPawnClass = AVaultCharacter::StaticClass();
    HUDClass = AVaultHUD::StaticClass();
}

void AVaultGameMode::StartPlay()
{
    const TSoftClassPtr<AVaultCharacter> CourseExplorer(FSoftObjectPath(TEXT("/Game/Course/BP_VaultExplorer.BP_VaultExplorer_C")));
    if (UClass* ExplorerClass = CourseExplorer.LoadSynchronous())
    {
        DefaultPawnClass = ExplorerClass;
    }

    Dungeon = GetWorld()->SpawnActor<AVaultDungeon>();
    if (Dungeon)
    {
        Dungeon->OnPickup.AddUObject(this, &AVaultGameMode::OnPickup);
        Dungeon->OnEnemyDefeated.AddUObject(this, &AVaultGameMode::OnEnemyDefeated);
        Dungeon->OnExitReached.AddUObject(this, &AVaultGameMode::OnExitReached);
        StartFloor(1, 0, true);
        GetWorldTimerManager().SetTimer(RoomTimer, this, &AVaultGameMode::SampleDiscoveredRooms, 0.2f, true);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("RuneVault failed to create the dungeon."));
    }

    Super::StartPlay();
    UE_LOG(LogTemp, Display, TEXT("RuneVault mode running (NetMode=%d)."), static_cast<int32>(GetNetMode()));
#if !UE_BUILD_SHIPPING
    FTimerHandle TestTimer;
    if (FParse::Param(FCommandLine::Get(), TEXT("VaultSmokeTest")))
    {
        GetWorldTimerManager().SetTimer(TestTimer, this, &AVaultGameMode::BeginSmokeTest, 0.5f, false);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("VaultScreenshot")))
    {
        GetWorldTimerManager().SetTimer(TestTimer, this, &AVaultGameMode::CaptureGameplayFrame, 4.f, false);
    }
    else if (Dungeon && FParse::Param(FCommandLine::Get(), TEXT("VaultDungeonTest")))
    {
        VaultDungeonTests::Start(*Dungeon);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("VaultBulletLab")))
    {
        AVaultBulletLab::Start(*GetWorld(), true);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("VaultProfile")))
    {
        GetWorld()->GetSubsystem<UVaultPerformance>()->RunComparison(64, 60, true);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("VaultNetworkHost")))
    {
        GetWorldTimerManager().SetTimer(TestTimer, this, &AVaultGameMode::SampleNetworkSmoke, 0.25f, true);
    }
#endif
}

void AVaultGameMode::PostLogin(APlayerController* NewPlayer)
{
    if (AVaultPlayerState* Progress = NewPlayer->GetPlayerState<AVaultPlayerState>())
    {
        Progress->InitializeRun();
    }
    Super::PostLogin(NewPlayer);
}

void AVaultGameMode::RestartPlayer(AController* NewPlayer)
{
    if (!NewPlayer || !Dungeon)
    {
        return;  // StartFloor starts players whose login ran before the level.
    }

    int32 PlayerIndex = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++PlayerIndex)
    {
        if (It->Get() == NewPlayer)
        {
            break;
        }
    }
    PositionPlayer(*NewPlayer, PlayerIndex, true);
}

void AVaultGameMode::StartFloor(int32 Floor, int32 TeamScore, bool bRestoreExistingPawns)
{
    if (!Dungeon || bStartingFloor)
    {
        return;
    }

    TGuardValue<bool> Transition(bStartingFloor, true);
    ++RunGeneration;
    Status = FVaultRunStatus{};
    Status.Floor = FMath::Clamp(Floor, 1, FloorCount);
    Status.TeamScore = TeamScore;
    if (!RunSeed) RunSeed = FMath::RandRange(1, MAX_int32 - 10);
    // Old pawns must not consume newly spawned items during a rebuild.
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (auto* PC = It->Get())
            if (APawn* Old = PC->GetPawn()) Old->SetActorEnableCollision(false);
    Dungeon->BuildFloor(Status.Floor, RunSeed);
    Status.EnemiesRemaining = Dungeon->GetLiveEnemies().Num();

    int32 Slot = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (APlayerController* PC = It->Get())
        {
            if (AVaultPlayerState* Progress = PC->GetPlayerState<AVaultPlayerState>())
            {
                Progress->ResetMap();
            }
            PositionPlayer(*PC, Slot++, bRestoreExistingPawns);
        }
    }
    PublishStatus();
}

void AVaultGameMode::PositionPlayer(AController& Controller, int32 Index, bool bReplace)
{
    AVaultCharacter* Pawn = Controller.GetPawn<AVaultCharacter>();
    if (Pawn && (bReplace || !Pawn->GetCombat()->IsAlive()))
    {
        Controller.UnPossess();
        Pawn->Destroy();
        Pawn = nullptr;
    }
    if (Pawn)
    {
        const FTransform Start = Dungeon->GetPlayerStartTransform(Index);
        Pawn->GetCharacterMovement()->StopMovementImmediately();
        Pawn->SetActorLocationAndRotation(Start.GetLocation(), Start.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);
        Pawn->SetActorEnableCollision(true);

    }
    else
    {
        RestartPlayerAtTransform(&Controller, Dungeon->GetPlayerStartTransform(Index));
    }
    const FRotator View(-17.f, Dungeon->GetPlayerStartTransform(Index).Rotator().Yaw, 0.f);
    Controller.SetControlRotation(View);
    if (auto* PC = Cast<APlayerController>(&Controller)) PC->ClientSetRotation(View, true);
}

void AVaultGameMode::OnPickup(APawn* Collector, EVaultPickupKind Kind, int32 Amount)
{
    AVaultCharacter* Player = Cast<AVaultCharacter>(Collector);
    AVaultPlayerState* Progress = Player ? Player->GetVaultPlayerState() : nullptr;
    if (!Progress || !Player->GetCombat()->IsAlive() || bStartingFloor || Status.bWon || Status.bFailed)
    {
        return;
    }

    switch (Kind)
    {
    case EVaultPickupKind::Gold:
        Progress->AddGold(Amount);
        Status.TeamScore += Amount;
        break;
    case EVaultPickupKind::Potion:
        Progress->AddItem(TEXT("Tonic"), Amount);
        break;
    case EVaultPickupKind::RuneKey:
        if (!Status.bHasKey)
        {
            Status.bHasKey = true;
            Status.TeamScore += 25;
            Dungeon->SetKeyGateUnlocked(true);
        }
        break;
    case EVaultPickupKind::Relic:
        Progress->AddItem(TEXT("Relic"), Amount);
        Status.TeamScore += 50 * Amount;
        break;
    }
    PublishStatus();
}

void AVaultGameMode::OnEnemyDefeated(AVaultEnemy*, bool bIsBoss)
{
    if (bStartingFloor || Status.bWon || Status.bFailed)
    {
        return;
    }

    Status.EnemiesRemaining = FMath::Max(0, Status.EnemiesRemaining - 1);
    Status.TeamScore += bIsBoss ? 200 : 50;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (APlayerController* PC = It->Get())
        {
            if (AVaultPlayerState* Progress = PC->GetPlayerState<AVaultPlayerState>())
            {
                Progress->AwardExperience(bIsBoss ? 100 : 38);
                if (bIsBoss)
                {
                    Progress->AddItem(Status.Floor == 1 ? TEXT("GuardCoat") : TEXT("SunBlade"), 1);
                }
                else if (Progress->GetLevel() == 1)
                {
                    if (!Progress->GetInventory().ContainsByPredicate([](const FVaultItemStack& Stack)
                        { return Stack.ItemId == TEXT("BronzeBlade"); }))
                    {
                        Progress->AddItem(TEXT("BronzeBlade"), 1);
                    }
                }
            }
        }
    }
    PublishStatus();
}

void AVaultGameMode::PublishStatus()
{
    Status.bExitOpen = Status.bHasKey && Status.EnemiesRemaining == 0 && !Status.bWon && !Status.bFailed;
    if (Dungeon)
    {
        Dungeon->SetExitUnlocked(Status.bExitOpen);
    }
    if (AVaultGameState* State = GetGameState<AVaultGameState>())
    {
        State->SetRunStatus(Status);
    }
}

void AVaultGameMode::OnExitReached(APawn* Player)
{
    if (!IsValid(Player) || bStartingFloor || !Status.bExitOpen || Status.bWon || Status.bFailed)
    {
        return;
    }

    Status.bExitOpen = false;
    Dungeon->SetExitUnlocked(false);
    if (Status.Floor == FloorCount)
    {
        Status.bWon = true;
        Status.TeamScore += 500;
        PublishStatus();
        return;
    }

    const int32 Generation = RunGeneration;
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Generation]()
    {
        if (Generation == RunGeneration && !Status.bFailed)
        {
            StartFloor(Status.Floor + 1, Status.TeamScore, false);
            if (GetNetMode() == NM_Standalone)
            {
                if (auto* PC = Cast<AVaultPlayerController>(GetWorld()->GetFirstPlayerController()))
                {
                    PC->ShowVaultFeedback(FText::FromString(SaveCheckpoint(*PC, true)
                        ? TEXT("已自动保存第二层入口进度，可从自动槽读取。") : TEXT("自动保存失败，请检查磁盘空间。")));
                }
            }
        }
    }));
}

void AVaultGameMode::OnPlayerDefeated(AVaultCharacter& Player)
{
    if (Status.bWon || Status.bFailed)
    {
        return;
    }

    bool bHasSurvivor = false;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (const APlayerController* PC = It->Get())
        {
            if (const AVaultCharacter* Pawn = PC->GetPawn<AVaultCharacter>())
            {
                bHasSurvivor |= Pawn != &Player && Pawn->GetCombat()->IsAlive();
            }
        }
    }

    if (!bHasSurvivor)
    {
        Status.bFailed = true;
        PublishStatus();
        return;
    }

    const int32 Generation = RunGeneration;
    TWeakObjectPtr<AController> Controller = Player.GetController();
    FTimerHandle RespawnTimer;
    GetWorldTimerManager().SetTimer(RespawnTimer, FTimerDelegate::CreateWeakLambda(this, [this, Controller, Generation]()
    {
        if (AController* PC = Controller.Get(); PC && Generation == RunGeneration && !Status.bFailed && !Status.bWon)
        {
            int32 Index = 0;
            for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++Index)
            {
                if (It->Get() == PC)
                {
                    PositionPlayer(*PC, Index, true);
                    break;
                }
            }
        }
    }), 3.f, false);
}

void AVaultGameMode::SampleDiscoveredRooms()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(RuneVault_ExploreRooms);
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC = It->Get();
        const AVaultCharacter* Pawn = PC ? PC->GetPawn<AVaultCharacter>() : nullptr;
        if (Pawn && Pawn->GetCombat()->IsAlive())
        {
            if (AVaultPlayerState* Progress = Pawn->GetVaultPlayerState())
            {
                const double X = Pawn->GetActorLocation().X;
                Progress->RecordRoom(X < -365.0 ? 0 : (X < 340.0 ? 1 : 2));
            }
        }
    }
}

bool AVaultGameMode::CanChangeRun(const AVaultPlayerController& Requester) const
{
    const AVaultGameState* State = GetGameState<AVaultGameState>();
    return Requester.IsLocalController() && State && State->PlayerArray.Num() == 1 && Dungeon && !bStartingFloor;
}

bool AVaultGameMode::SaveCheckpoint(AVaultPlayerController& Requester, bool bAutomatic) const
{
    const AVaultCharacter* Pawn = Requester.GetPawn<AVaultCharacter>();
    const AVaultPlayerState* Player = Requester.GetPlayerState<AVaultPlayerState>();
    if (!CanChangeRun(Requester) || !Pawn || !Player || !Pawn->GetCombat()->IsAlive())
    {
        return false;
    }

    auto* Save = Cast<UVaultSaveGame>(UGameplayStatics::CreateSaveGameObject(UVaultSaveGame::StaticClass()));
    if (!Save)
    {
        return false;
    }

    Save->RunSeed = RunSeed;
    Save->Floor = Status.Floor;
    Save->Score = Status.TeamScore;
    Save->bHasKey = Status.bHasKey;
    Save->bCompleted = Status.bWon;
    Save->Player = Player->GetProgress();
    Save->Health = Pawn->GetCombat()->GetHealth();
    Save->Mana = Pawn->GetCombat()->GetMana();
    Save->Stamina = Pawn->GetCombat()->GetStamina();
    return GetGameInstance()->GetSubsystem<UVaultSaveSubsystem>()->Write(Save, bAutomatic);
}

bool AVaultGameMode::LoadCheckpoint(AVaultPlayerController& Requester)
{
    AVaultPlayerState* Player = Requester.GetPlayerState<AVaultPlayerState>();
    if (!CanChangeRun(Requester) || !Player)
    {
        return false;
    }
    const auto* Save = GetGameInstance()->GetSubsystem<UVaultSaveSubsystem>()->Read();
    if (!Save || Save->Version != UVaultSaveGame::CurrentVersion || !FMath::IsFinite(Save->Health) ||
        !FMath::IsFinite(Save->Mana) || !FMath::IsFinite(Save->Stamina))
    {
        return false;
    }

    RunSeed = FMath::Clamp(Save->RunSeed, 1, MAX_int32 - 10);
    Player->RestoreProgress(Save->Player);
    StartFloor(Save->Floor, FMath::Clamp(Save->Score, 0, 1000000), true);
    if (AVaultCharacter* Pawn = Requester.GetPawn<AVaultCharacter>())
    {
        UVaultCombatComponent* Combat = Pawn->GetCombat();
        Combat->RestoreVitals(FMath::Clamp(Save->Health, 1.f, Combat->GetMaxHealth()),
            FMath::Clamp(Save->Mana, 0.f, Combat->GetMaxMana()), FMath::Clamp(Save->Stamina, 0.f, Combat->GetMaxStamina()));
    }
    if (Save->bHasKey || Save->bCompleted)
    {
        for (AVaultPickup* Item : Dungeon->GetPickups())
            if (Item->GetKind() == EVaultPickupKind::RuneKey) Item->Destroy();
        Status.bHasKey = true;
        Dungeon->SetKeyGateUnlocked(true);
        PublishStatus();
    }
    if (Save->bCompleted)
    {
        for (AVaultEnemy* Enemy : Dungeon->GetLiveEnemies())
        {
            Enemy->Destroy();  // A completed checkpoint restores a cleared dungeon.
        }
        Status.EnemiesRemaining = 0;
        Status.bHasKey = true;
        Status.bWon = true;
        Dungeon->SetKeyGateUnlocked(true);
        PublishStatus();
    }
    return true;
}

bool AVaultGameMode::RestartRun(AVaultPlayerController& Requester)
{
    if (!Requester.IsLocalController() || !Dungeon || bStartingFloor)
    {
        return false;
    }
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (const APlayerController* PC = It->Get())
        {
            if (AVaultPlayerState* Progress = PC->GetPlayerState<AVaultPlayerState>())
            {
                Progress->InitializeRun();
            }
        }
    }
    RunSeed = 0;
    StartFloor(1, 0, true);
    return true;
}
