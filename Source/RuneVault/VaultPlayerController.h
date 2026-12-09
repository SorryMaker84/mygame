#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "VaultCombatComponent.h"
#include "VaultProgress.h"
#include "VaultPlayerController.generated.h"

class AVaultGameState;
class AVaultHUD;
class AVaultPlayerState;
class UVaultCombatComponent;
enum class EVaultMenuPanel : uint8;
enum class EVaultMenuCommand : uint8;

UCLASS()
class AVaultPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    void OpenPanel(EVaultMenuPanel Panel);
    bool BlocksGameplayInput() const;
    float GetLookSensitivity() const { return LookSensitivity; }
    bool SpellsSwapped() const { return bSwapSpells; }
    void UseInventoryIndex(int32 Index);
    void ShowVaultFeedback(const FText& Message);
    void QuickCheckpoint(bool bLoad) { ServerRequestRun(bLoad ? 1 : 0); }
    void CycleCheckpointSlot();

    UFUNCTION(Exec)
    void HostVault();

    UFUNCTION(Exec)
    void JoinVault(const FString& Address);

    UFUNCTION(Exec)
    void VaultBenchmark(int32 Markers);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    void Refresh();
    void BindHUDSources();
    void OnMenuCommand(EVaultMenuCommand Command, int32 Index);
    FName GetItemAt(int32 Index) const;

    UFUNCTION(Server, Reliable)
    void ServerChangeItem(FName ItemId, bool bEquip);

    UFUNCTION(Server, Reliable)
    void ServerAllocate(EVaultAttribute Attribute);

    UFUNCTION(Server, Reliable)
    void ServerChooseProfession(int32 Index);

    bool bSwapSpells = false;

    UFUNCTION(Server, Reliable)
    void ServerRequestRun(uint8 Operation);

    UFUNCTION(Client, Reliable)
    void ClientFeedback(const FText& Message);

    UFUNCTION()
    void RefreshHUD();
    UFUNCTION()
    void HandleActionRejected(EVaultAction Action, EVaultActionFailure Reason);
    void ApplyMasterVolume();

#if !UE_BUILD_SHIPPING
    void SampleNetworkSmoke();
    bool bRequestedSmokeAction = false;
#endif

    UFUNCTION(Server, Reliable)
    void ServerConfirmNetSmoke();

    float LookSensitivity = 1.f;
    float MasterVolume = 1.f;
    bool bOpenFrontPageOnStart = false;
    FText Feedback;
    double FeedbackUntil = 0.0;

    FTimerHandle HudTimer;
    TWeakObjectPtr<AVaultHUD> ObservedHUD;
    TWeakObjectPtr<AVaultGameState> ObservedGameState;
    TWeakObjectPtr<AVaultPlayerState> ObservedPlayerState;
    TWeakObjectPtr<UVaultCombatComponent> ObservedCombat;
};
