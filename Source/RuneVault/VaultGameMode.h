#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "VaultGameState.h"
#include "VaultGameMode.generated.h"

class AVaultCharacter;
class AVaultDungeon;
class AVaultEnemy;
class AVaultPlayerController;
enum class EVaultPickupKind : uint8;

UCLASS()
class AVaultGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    static constexpr int32 FloorCount = 2;
    AVaultGameMode();
    virtual void StartPlay() override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void RestartPlayer(AController* NewPlayer) override;

    void OnPlayerDefeated(AVaultCharacter& Player);
    bool SaveCheckpoint(AVaultPlayerController& Requester, bool bAutomatic = false) const;
    bool LoadCheckpoint(AVaultPlayerController& Requester);
    bool RestartRun(AVaultPlayerController& Requester);

    AVaultDungeon* GetDungeon() const { return Dungeon; }

#if !UE_BUILD_SHIPPING
    void ConfirmNetworkSmoke(AVaultPlayerController& Requester);
#endif

private:
    void StartFloor(int32 Floor, int32 TeamScore, bool bRestoreExistingPawns);
    void PositionPlayer(AController& Controller, int32 Index, bool bReplace);
    void OnPickup(APawn* Collector, EVaultPickupKind Kind, int32 Amount);
    void OnEnemyDefeated(AVaultEnemy* Enemy, bool bIsBoss);
    void OnExitReached(APawn* Player);
    void PublishStatus();
    void SampleDiscoveredRooms();
    bool CanChangeRun(const AVaultPlayerController& Requester) const;

#if !UE_BUILD_SHIPPING
    void BeginSmokeTest();
    void VerifyMouseLook(AVaultPlayerController& Controller, FInputDeviceId Device, bool bPassed);
    void RunSmokeTest(bool bPassed = true);
    void CaptureGameplayFrame();
    void SampleNetworkSmoke();
    TWeakObjectPtr<AVaultPlayerController> ExpectedSmokeClient;
    TSet<int32> ConfirmedRemoteIds;
    bool bNetworkSmokeStateSent = false;
#endif

    UPROPERTY(Transient)
    TObjectPtr<AVaultDungeon> Dungeon;

    FVaultRunStatus Status;
    FTimerHandle RoomTimer;
    int32 RunSeed = 0;
    int32 RunGeneration = 0;
    bool bStartingFloor = false;
};
