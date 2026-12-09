#include "VaultGameMode.h"

#if !UE_BUILD_SHIPPING

#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "VaultAnim.h"
#include "VaultCharacter.h"
#include "VaultCombatTests.h"
#include "VaultDungeon.h"
#include "VaultEnemy.h"
#include "VaultHUD.h"
#include "VaultPickup.h"
#include "VaultPlayerController.h"
#include "VaultPlayerState.h"
#include "VaultSaveSubsystem.h"
#include "Engine/GameInstance.h"

namespace
{
void Report(bool& bPassed, bool bCondition, const TCHAR* Name)
{
    if (bCondition)
    {
        UE_LOG(LogTemp, Display, TEXT("VaultSmoke PASS: %s"), Name);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("VaultSmoke FAIL: %s"), Name);
    }
    bPassed &= bCondition;
}

void CompleteVaultSmoke(bool bPassed)
{
    UE_LOG(LogTemp, Display, TEXT("VaultSmokeTest %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"));
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
}

void VerifyInputAfterDefeatRetry(TWeakObjectPtr<AVaultPlayerController> PlayerController,
    TWeakObjectPtr<AVaultCharacter> Defeated, bool bPassed)
{
    AVaultPlayerController* Controller = PlayerController.Get();
    AVaultCharacter* Explorer = Controller ? Controller->GetPawn<AVaultCharacter>() : nullptr;
    AVaultHUD* HUD = Controller ? Controller->GetHUD<AVaultHUD>() : nullptr;
    const ULocalPlayer* Local = Controller ? Controller->GetLocalPlayer() : nullptr;
    if (!Controller || !Explorer || !HUD || !Local)
    {
        Report(bPassed, false, TEXT("Retry produces a local player and HUD"));
        CompleteVaultSmoke(bPassed);
        return;
    }

    Report(bPassed, TWeakObjectPtr<AVaultCharacter>(Explorer) != Defeated && Explorer->GetCombat()->IsAlive() &&
        !HUD->IsDefeatPromptOpen() && !HUD->IsMenuOpen() && !Controller->IsMoveInputIgnored() &&
        !Controller->IsLookInputIgnored() && !Controller->IsPaused(),
        TEXT("Retry replaces the defeated pawn and restores gameplay input"));

    const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(Local->GetPlatformUserId());
    const FVector Origin = Explorer->GetActorLocation();
    const FRotator InitialLook = Controller->GetControlRotation();
    const uint64 Timestamp = FPlatformTime::Cycles64();
    const float FrameDelta = Controller->GetWorld()->GetDeltaSeconds();
    Controller->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::W, IE_Pressed, Timestamp));
    Controller->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseX, 100.f, FrameDelta, 1, Timestamp));
    Controller->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseY, 50.f, FrameDelta, 1, Timestamp));

    FTSTicker::GetCoreTicker().AddTicker(TEXT("VaultVerifyRetryControls"), 0.34f,
        [PlayerController, Device, Origin, InitialLook, bPassed](float) mutable
        {
            AVaultPlayerController* PC = PlayerController.Get();
            const AVaultCharacter* Character = PC ? PC->GetPawn<AVaultCharacter>() : nullptr;
            if (PC)
            {
                PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::W, IE_Released, FPlatformTime::Cycles64()));
                const FRotator Look = PC->GetControlRotation();
                const double Yaw = FMath::FindDeltaAngleDegrees(InitialLook.Yaw, Look.Yaw);
                const double Pitch = FMath::FindDeltaAngleDegrees(InitialLook.Pitch, Look.Pitch);
                Report(bPassed, Character && FVector::Dist2D(Character->GetActorLocation(), Origin) > 24.0,
                    TEXT("real W input moves the pawn after Retry"));
                Report(bPassed, Yaw > 1.0 && Pitch > 0.5,
                    *FString::Printf(TEXT("real MouseX and MouseY input resume after Retry (yaw %+.2f, pitch %+.2f)"),
                        Yaw, Pitch));
            }
            else
            {
                Report(bPassed, false, TEXT("Retry keeps the local controller"));
            }
            CompleteVaultSmoke(bPassed);
            return false;
        });
}

void ActivateDefeatRetry(TWeakObjectPtr<AVaultPlayerController> PlayerController,
    TWeakObjectPtr<AVaultCharacter> DefeatedPawn, bool bPassed)
{
    AVaultPlayerController* Controller = PlayerController.Get();
    AVaultHUD* HUD = Controller ? Controller->GetHUD<AVaultHUD>() : nullptr;
    const bool bRetry = HUD && HUD->ActivateDefeatRetryForTest();
    Report(bPassed, bRetry, TEXT("visible defeat Retry button accepts activation"));
    if (!bRetry)
    {
        CompleteVaultSmoke(bPassed);
        return;
    }

    FTSTicker::GetCoreTicker().AddTicker(TEXT("VaultVerifyRetryPawn"), 0.18f,
        [PlayerController, DefeatedPawn, bPassed](float)
        {
            VerifyInputAfterDefeatRetry(PlayerController, DefeatedPawn, bPassed);
            return false;
        });
}

void VerifyDefeatRetry(AVaultPlayerController& Controller, AVaultCharacter& Defeated, bool bPassed)
{
    const TWeakObjectPtr<AVaultPlayerController> PlayerController = &Controller;
    const TWeakObjectPtr<AVaultCharacter> DefeatedPawn = &Defeated;
    // The core ticker keeps UI verification moving while the standalone world is paused.
    FTSTicker::GetCoreTicker().AddTicker(TEXT("VaultVerifyDefeatPrompt"), 0.15f,
        [PlayerController, DefeatedPawn, bPassed](float) mutable
        {
            AVaultPlayerController* PC = PlayerController.Get();
            const AVaultHUD* HUD = PC ? PC->GetHUD<AVaultHUD>() : nullptr;
            const bool bPromptOpen = HUD && HUD->IsDefeatPromptOpen();
            Report(bPassed, bPromptOpen, TEXT("solo defeat opens the recovery prompt"));
            if (!bPromptOpen)
            {
                CompleteVaultSmoke(bPassed);
                return false;
            }

            if (FParse::Param(FCommandLine::Get(), TEXT("VaultDefeatScreenshot")))
            {
                const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Verification"));
                IFileManager::Get().MakeDirectory(*Directory, true);
                const FString Destination = FPaths::Combine(Directory, TEXT("RuneVault-Defeat.png"));
                FScreenshotRequest::RequestScreenshot(Destination, true, false, false);
                FTSTicker::GetCoreTicker().AddTicker(TEXT("VaultCaptureDefeatPrompt"), 0.25f,
                    [PlayerController, DefeatedPawn, bPassed](float)
                    {
                        ActivateDefeatRetry(PlayerController, DefeatedPawn, bPassed);
                        return false;
                    });
            }
            else
            {
                ActivateDefeatRetry(PlayerController, DefeatedPawn, bPassed);
            }
            return false;
        });
}

bool TouchPickup(AVaultDungeon& Dungeon, AVaultCharacter& Pawn, EVaultPickupKind Kind)
{
    for (AVaultPickup* Pickup : Dungeon.GetPickups())
    {
        if (IsValid(Pickup) && Pickup->GetKind() == Kind)
        {
            Pawn.SetActorLocation(Pickup->GetActorLocation() + FVector(0, 0, 24), false, nullptr, ETeleportType::TeleportPhysics);
            return true;
        }
    }
    return false;
}
}

void AVaultGameMode::BeginSmokeTest()
{
    auto* PC = Cast<AVaultPlayerController>(GetWorld()->GetFirstPlayerController());
    AVaultCharacter* Explorer = PC ? PC->GetPawn<AVaultCharacter>() : nullptr;
    const ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
    if (!FApp::CanEverRender() || !Explorer || !Local)
    {
        RunSmokeTest();
        return;
    }

    const FVector Origin = Explorer->GetActorLocation();
    const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(Local->GetPlatformUserId());
    PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::W, IE_Pressed, FPlatformTime::Cycles64()));
    PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::LeftShift, IE_Pressed, FPlatformTime::Cycles64()));
    TWeakObjectPtr<AVaultPlayerController> PlayerController = PC;
    FTimerHandle Run;
    GetWorldTimerManager().SetTimer(Run, FTimerDelegate::CreateWeakLambda(this, [this, PlayerController, Device, Origin]()
    {
        if (AVaultPlayerController* Controller = PlayerController.Get())
        {
            Controller->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::W, IE_Released, FPlatformTime::Cycles64()));
            Controller->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::LeftShift, IE_Released, FPlatformTime::Cycles64()));
            if (AVaultCharacter* Character = Controller->GetPawn<AVaultCharacter>())
            {
                const auto* Animation = Character->FindComponentByClass<UVaultAnimMotionComponent>();
                const bool bRan = FVector::Dist2D(Character->GetActorLocation(), Origin) > 40.0 &&
                    Animation && Animation->GetLocomotion() == EVaultLocomotion::Run;
                Character->GetCharacterMovement()->StopMovementImmediately();
                Character->SetActorLocation(Origin, false, nullptr, ETeleportType::TeleportPhysics);
                bool bPassed = true;
                Report(bPassed, Controller->GetHUD<AVaultHUD>() && Controller->GetHUD<AVaultHUD>()->HasDesignerBindings(),
                    TEXT("WBP_VaultHUD has live designer bindings"));
                Report(bPassed, bRan, TEXT("Enhanced Input keys move the pawn and transition to the run animation"));
                Report(bPassed, Character->GetMesh()->GetSkeletalMeshAsset() &&
                    Cast<UVaultCourseAnimInstance>(Character->GetMesh()->GetAnimInstance()) &&
                    CastChecked<UVaultCourseAnimInstance>(Character->GetMesh()->GetAnimInstance())->GroundSpeed > 200.f,
                    TEXT("ABP_VaultExplorer receives actual running speed"));
                VerifyMouseLook(*Controller, Device, bPassed);
                return;
            }
        }
        RunSmokeTest(false);
    }), 0.38f, false);
}

void AVaultGameMode::VerifyMouseLook(AVaultPlayerController& Controller, FInputDeviceId Device, bool bPassed)
{
    AVaultHUD* HUD = Controller.GetHUD<AVaultHUD>();
    Report(bPassed, HUD != nullptr, TEXT("local player owns a UMG HUD"));
    if (HUD)
    {
        HUD->ShowPanel(EVaultMenuPanel::Settings);
        Report(bPassed, HUD->IsMenuOpen() && UGameplayStatics::IsGamePaused(this), TEXT("settings pauses solo gameplay"));
        HUD->CloseMenu();
        Report(bPassed, !HUD->IsMenuOpen() && !UGameplayStatics::IsGamePaused(this) && !Controller.IsLookInputIgnored(),
            TEXT("closing settings resumes gameplay and look input"));
    }

    const FRotator InitialLook = Controller.GetControlRotation();
    const float FrameDelta = GetWorld()->GetDeltaSeconds();
    const uint64 Timestamp = FPlatformTime::Cycles64();
    // The viewport sends upward movement as positive MouseY.
    Controller.InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseX, 100.f, FrameDelta, 1, Timestamp));
    Controller.InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseY, 50.f, FrameDelta, 1, Timestamp));

    TWeakObjectPtr<AVaultPlayerController> PlayerController = &Controller;
    FTimerHandle Look;
    GetWorldTimerManager().SetTimer(Look, FTimerDelegate::CreateWeakLambda(this, [this, PlayerController, InitialLook, bPassed]() mutable
    {
        if (AVaultPlayerController* PC = PlayerController.Get())
        {
            FVector ViewLocation;
            FRotator ViewRotation;
            PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
            const double Yaw = FMath::FindDeltaAngleDegrees(InitialLook.Yaw, ViewRotation.Yaw);
            const double Pitch = FMath::FindDeltaAngleDegrees(InitialLook.Pitch, ViewRotation.Pitch);
            const double Sensitivity = PC->GetLookSensitivity();
            // Enhanced Input applies BaseInput.ini's 0.07 degrees per count for Mouse2D.
            Report(bPassed, FMath::IsNearlyEqual(Yaw, 7.0 * Sensitivity, 0.1) && FMath::IsNearlyEqual(Pitch, 3.5 * Sensitivity, 0.1),
                *FString::Printf(TEXT("mouse moves the gameplay camera right and up after settings (yaw %+.2f, pitch %+.2f)"), Yaw, Pitch));
            PC->SetControlRotation(InitialLook);
        }
        RunSmokeTest(bPassed);
    }), 0.08f, false);
}

void AVaultGameMode::RunSmokeTest(bool bPassed)
{
    auto* PC = Cast<AVaultPlayerController>(GetWorld()->GetFirstPlayerController());
    auto* Pawn = PC ? PC->GetPawn<AVaultCharacter>() : nullptr;
    auto* Player = Pawn ? Pawn->GetVaultPlayerState() : nullptr;
    if (!Pawn || !Player || !Dungeon)
    {
        UE_LOG(LogTemp, Error, TEXT("VaultSmoke FAIL: missing player or dungeon."));
        FPlatformMisc::RequestExitWithStatus(false, 1);
        return;
    }

    Report(bPassed, Status.Floor == 1 && Status.EnemiesRemaining >= 2 && !Status.bExitOpen &&
        Player->GetInventory().Num() == 1 && Player->GetInventory()[0].Quantity == 2, TEXT("initial run, catalog, inventory and locked exit"));
    Report(bPassed, Player->ChooseProfession(1) && Player->GetProgress().Profession == 1 &&
        Player->ChooseProfession(2) && Player->ChooseProfession(0) && !Player->ChooseProfession(5),
        TEXT("entrance professions can be changed and invalid roles rejected"));
    Report(bPassed, VaultCombatTests::RunImmediate(*Pawn->GetCombat()), TEXT("GAS attributes, abilities, cost, cooldown, guard and hit"));
    Report(bPassed, TouchPickup(*Dungeon, *Pawn, EVaultPickupKind::Gold) && Player->GetGold() > 0, TEXT("physics overlap gives gold"));
    const int32 KeyScore = Status.TeamScore;
    const int32 KeyGold = Player->GetGold();
    Report(bPassed, TouchPickup(*Dungeon, *Pawn, EVaultPickupKind::RuneKey) && Status.bHasKey && Dungeon->IsKeyGateUnlocked() &&
        !Status.bExitOpen, TEXT("key opens the inner gate while keeping exit locked"));

    OnPickup(Pawn, EVaultPickupKind::RuneKey, 1);
    Report(bPassed, Status.TeamScore == KeyScore + 25 && Player->GetGold() == KeyGold, TEXT("key awards team exactly once"));
    for (int32 Trial = 0; Trial < 2; ++Trial)
    {
        if (Trial) Pawn->SetActorLocation(Dungeon->GetPlayerStartTransform().GetLocation());
        const bool bLoaded = SaveCheckpoint(*PC) && LoadCheckpoint(*PC);
        Pawn = PC->GetPawn<AVaultCharacter>();
        if (!Pawn) { CompleteVaultSmoke(false); return; }
        Report(bPassed, bLoaded && Status.bHasKey && Dungeon->IsKeyGateUnlocked() &&
            Status.TeamScore == KeyScore + 25 && !TouchPickup(*Dungeon, *Pawn, EVaultPickupKind::RuneKey),
            TEXT("loaded key stays unlocked without respawn or duplicate score"));
    }
    for (AVaultEnemy* Enemy : Dungeon->GetLiveEnemies())
    {
        if (Enemy->IsBoss())
        {
            Enemy->GetCombat()->ApplyDamage(Enemy->GetCombat()->GetMaxHealth() * 0.40f, Pawn);
            Report(bPassed, Enemy->GetBossPhase() >= 2 && Enemy->GetCombat()->IsAlive(), TEXT("boss enters second phase"));
        }
        Enemy->GetCombat()->ApplyDamage(10000.f, Pawn);
    }
    Report(bPassed, Status.bExitOpen && Status.EnemiesRemaining == 0 && Player->GetLevel() >= 2, TEXT("defeat unlocks exit and awards XP"));
    Report(bPassed, !Player->ChooseProfession(1), TEXT("earning experience locks profession"));
    Report(bPassed, Player->Equip(TEXT("GuardCoat")) && Player->AllocatePoint(EVaultAttribute::Vitality),
        TEXT("loot can be equipped and earned point allocated"));
    Player->ApplyBuild(*Pawn->GetCombat());
    const float DesiredHealth = Pawn->GetCombat()->GetMaxHealth() - 30.f;
    Pawn->GetCombat()->RestoreVitals(DesiredHealth, Pawn->GetCombat()->GetMaxMana(), Pawn->GetCombat()->GetMaxStamina());
    Report(bPassed, Player->UseItem(TEXT("Tonic"), *Pawn->GetCombat()) && Pawn->GetCombat()->GetHealth() > DesiredHealth,
        TEXT("consumable consumes inventory and restores health"));
    Pawn->GetCombat()->RestoreVitals(DesiredHealth, Pawn->GetCombat()->GetMaxMana(), Pawn->GetCombat()->GetMaxStamina());
    const int32 Gold = Player->GetGold();
    Pawn->SetActorLocation(Dungeon->GetExitLocation(), false, nullptr, ETeleportType::TeleportPhysics);

    FTimerHandle Resume;
    GetWorldTimerManager().SetTimer(Resume, FTimerDelegate::CreateWeakLambda(this, [this, PC, bPassed, Gold, DesiredHealth]() mutable
    {
        Report(bPassed, Status.Floor == 2 && !Status.bHasKey && Status.EnemiesRemaining > 0, TEXT("portal starts floor two with fresh objectives"));
        Report(bPassed, SaveCheckpoint(*PC), TEXT("writes a checkpoint to disk"));
        AVaultPlayerState* State = PC->GetPlayerState<AVaultPlayerState>();
        auto* Saves = GetGameInstance()->GetSubsystem<UVaultSaveSubsystem>();
        const FGuid ArmorId = State->GetInventory().Last().EquipmentIds.IsEmpty() ? FGuid() : State->GetInventory().Last().EquipmentIds[0];
        Saves->CycleSlot();
        State->AddGold(241);
        Report(bPassed, SaveCheckpoint(*PC) && Saves->Read() && Saves->Read()->Player.Gold == Gold + 241, TEXT("independent second slot"));
        Saves->CycleSlot();
        Saves->CycleSlot();
        auto* Automatic = Saves->Read();
        Report(bPassed, Automatic && Automatic->Floor == 2 && Automatic->Player.Gold == Gold && !SaveCheckpoint(*PC),
            TEXT("floor transition auto slot is isolated and read-only"));
        Saves->CycleSlot();
        Report(bPassed, LoadCheckpoint(*PC), TEXT("loads the checkpoint and reconstructs floor two"));
        Report(bPassed, ArmorId.IsValid() && State->GetInventory().ContainsByPredicate([ArmorId](const FVaultItemStack& Item)
            { return Item.EquipmentIds.Contains(ArmorId); }), TEXT("equipment instance ID survives disk round trip"));
        AVaultCharacter* Restored = PC->GetPawn<AVaultCharacter>();
        if (!Restored)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultSmoke FAIL: restore produced no pawn."));
            FPlatformMisc::RequestExitWithStatus(false, 1);
            return;
        }

        Report(bPassed, Status.Floor == 2 && State->GetGold() == Gold && State->GetProgress().Armor == TEXT("GuardCoat") &&
            FMath::IsNearlyEqual(Restored->GetCombat()->GetHealth(), DesiredHealth) && Restored->GetCombat()->GetMaxHealth() > 100.f,
            TEXT("checkpoint restores stats, equipment, gold and current health"));
        TouchPickup(*Dungeon, *Restored, EVaultPickupKind::RuneKey);
        for (AVaultEnemy* Enemy : Dungeon->GetLiveEnemies())
        {
            if (Enemy->IsBoss())
            {
                Enemy->GetCombat()->ApplyDamage(Enemy->GetCombat()->GetMaxHealth() * 0.41f, Restored);
                Report(bPassed, Enemy->GetBossPhase() == 2, TEXT("final boss phase two"));
                Enemy->GetCombat()->ApplyDamage(Enemy->GetCombat()->GetMaxHealth() * 0.37f, Restored);
                Report(bPassed, Enemy->GetBossPhase() == 3 && Enemy->GetCombat()->IsAlive(), TEXT("final boss phase three"));
            }
            Enemy->GetCombat()->ApplyDamage(10000.f, Restored);
        }
        Restored->SetActorLocation(Dungeon->GetExitLocation(), false, nullptr, ETeleportType::TeleportPhysics);
        Report(bPassed, Status.bWon && State->GetInventory().ContainsByPredicate([](const FVaultItemStack& Stack)
            { return Stack.ItemId == TEXT("SunBlade"); }), TEXT("second floor awards final loot and wins the run"));
        Report(bPassed, SaveCheckpoint(*PC) && LoadCheckpoint(*PC) && Status.bWon &&
            Status.EnemiesRemaining == 0 && Dungeon->GetLiveEnemies().IsEmpty() && Dungeon->IsKeyGateUnlocked(),
            TEXT("completed checkpoint restores a cleared dungeon"));
        Report(bPassed, RestartRun(*PC) && Status.Floor == 1 && !Status.bWon && State->GetGold() == 0,
            TEXT("restart creates a new run"));
        if (AVaultCharacter* NewExplorer = PC->GetPawn<AVaultCharacter>())
        {
            NewExplorer->GetCombat()->ApplyDamage(10000.f);
            Report(bPassed, Status.bFailed && !Status.bExitOpen && !NewExplorer->GetCombat()->IsAlive(),
                TEXT("solo defeat ends the run"));
            if (FApp::CanEverRender() && PC->GetLocalPlayer())
            {
                VerifyDefeatRetry(*PC, *NewExplorer, bPassed);
                return;
            }
        }
        else
        {
            Report(bPassed, false, TEXT("restart has a player pawn"));
        }
        Report(bPassed, RestartRun(*PC) && !Status.bFailed, TEXT("restart recovers from defeat"));
        CompleteVaultSmoke(bPassed);
    }), 0.25f, false);
}

void AVaultGameMode::CaptureGameplayFrame()
{
    const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Verification"));
    IFileManager::Get().MakeDirectory(*Directory, true);
    const FString Destination = FPaths::Combine(Directory, TEXT("RuneVault-HUD.png"));
    FScreenshotRequest::RequestScreenshot(Destination, true, false, false);

    if (FParse::Param(FCommandLine::Get(), TEXT("VaultGallery")))
    {
        TWeakObjectPtr<AVaultHUD> HUD = GetWorld()->GetFirstPlayerController()->GetHUD<AVaultHUD>();
        FTSTicker::GetCoreTicker().AddTicker(TEXT("VaultGallery"), 0.5f, [HUD, Directory, Step = 0](float) mutable
        {
            const EVaultMenuPanel Panels[] = {EVaultMenuPanel::Character, EVaultMenuPanel::Settings,
                EVaultMenuPanel::Inventory, EVaultMenuPanel::Map, EVaultMenuPanel::FrontPage};
            const TCHAR* Names[] = {TEXT("Character"), TEXT("Settings"), TEXT("Inventory"), TEXT("Map"), TEXT("Menu")};
            if (!HUD.IsValid() || Step >= 2 * UE_ARRAY_COUNT(Panels))
            {
                FPlatformMisc::RequestExitWithStatus(false, HUD.IsValid() ? 0 : 1);
                return false;
            }
            if (Step % 2 == 0) HUD->ShowPanel(Panels[Step / 2]);
            else FScreenshotRequest::RequestScreenshot(Directory / FString::Printf(TEXT("RuneVault-%s.png"), Names[Step / 2]), true, false, false);
            ++Step;
            return true;
        });
        return;
    }
    FTimerHandle Exit;
    GetWorldTimerManager().SetTimer(Exit, FTimerDelegate::CreateLambda([]()
    {
        FPlatformMisc::RequestExitWithStatus(false, 0);
    }), 1.f, false);
}

void AVaultGameMode::SampleNetworkSmoke()
{
    if (GetNetMode() == NM_DedicatedServer && GetNumPlayers() < 2) return;
    if (bNetworkSmokeStateSent)
    {
        return;
    }
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        auto* Remote = Cast<AVaultPlayerController>(It->Get());
        auto* Pawn = Remote ? Remote->GetPawn<AVaultCharacter>() : nullptr;
        auto* State = Remote ? Remote->GetPlayerState<AVaultPlayerState>() : nullptr;
        if (Remote && !Remote->IsLocalController() && Pawn && State && Pawn->GetCombat()->GetMana() < Pawn->GetCombat()->GetMaxMana())
        {
            ExpectedSmokeClient = Remote;
            State->AddGold(7);
            if (GetNetMode() == NM_DedicatedServer)
            {
                for (FConstPlayerControllerIterator Other = GetWorld()->GetPlayerControllerIterator(); Other; ++Other)
                    if (Other->Get() && Other->Get() != Remote)
                        Other->Get()->GetPlayerState<AVaultPlayerState>()->AddGold(13);
            }
            Status.TeamScore += 41;
            PublishStatus();
            bNetworkSmokeStateSent = true;
            UE_LOG(LogTemp, Display, TEXT("VaultNetworkHost observed owning client ability on authority."));
            break;
        }
    }
}

void AVaultGameMode::ConfirmNetworkSmoke(AVaultPlayerController& Requester)
{
    if (FParse::Param(FCommandLine::Get(), TEXT("VaultNetworkHost")) && bNetworkSmokeStateSent && (ExpectedSmokeClient.Get() == &Requester || GetNetMode() == NM_DedicatedServer))
    {
        if (GetNetMode() == NM_DedicatedServer)
        {
            ConfirmedRemoteIds.Add(Requester.GetPlayerState<AVaultPlayerState>()->GetPlayerId());
            if (ConfirmedRemoteIds.Num() != 2) return;
            UE_LOG(LogTemp, Display, TEXT("VaultDedicated PASS: two remote owners confirmed isolation"));
        }
        UE_LOG(LogTemp, Display, TEXT("VaultNetworkHost PASS: client confirmed replicated state."));
        FTimerHandle Shutdown;
        GetWorldTimerManager().SetTimer(Shutdown, FTimerDelegate::CreateLambda([]()
        {
            FPlatformMisc::RequestExitWithStatus(false, 0);
        }), 1.6f, false);
    }
}

#endif
