#pragma once

#include "AbilitySystemComponent.h"
#include "VaultCombatComponent.generated.h"

struct FOnAttributeChangeData;

UENUM(BlueprintType)
enum class EVaultAction : uint8
{
    Melee,
    Heavy,
    Bolt,
    Dash,
    Heal,
    Guard
};

UENUM(BlueprintType)
enum class EVaultActionFailure : uint8
{
    Unavailable,
    Defeated,
    Staggered,
    Cooldown,
    InsufficientMana,
    InsufficientStamina,
    Interrupted
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVaultVitalsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVaultDefeated, AActor*, InstigatorActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVaultActionPerformed, EVaultAction, Action);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVaultActionRejected, EVaultAction, Action, EVaultActionFailure, Reason);

/** The pawn owns this ASC. The server owns gameplay changes, while clients observe replicated state. */
UCLASS(ClassGroup=(RuneVault), meta=(BlueprintSpawnableComponent))
class RUNEVAULT_API UVaultCombatComponent : public UAbilitySystemComponent
{
    GENERATED_BODY()

public:
    UVaultCombatComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UVaultCombatComponent* GetAbilitySystemComponent() { return this; }
    const UVaultCombatComponent* GetAbilitySystemComponent() const { return this; }
    static UVaultCombatComponent* FindOn(const AActor* Actor);
    void Initialize();

    /** An owning client requests an action over the ASC's built-in RPC. Gameplay executes on the server. */
    UFUNCTION(BlueprintCallable, Category="Vault|Combat")
    bool UseAction(EVaultAction Action);

    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetHealth() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetMaxHealth() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetMana() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetMaxMana() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetStamina() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetMaxStamina() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    bool IsAlive() const { return GetHealth() > 0.0f; }
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    bool IsGuarding() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    bool IsBurning() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    bool IsStaggered() const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetStatusRemaining(FGameplayTag Status) const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetCooldownRemaining(EVaultAction Action) const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    float GetCooldownDuration(EVaultAction Action) const;
    UFUNCTION(BlueprintPure, Category="Vault|Combat")
    int32 GetComboStep() const { return ComboStep; }

    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vault|Combat")
    void ApplyDamage(float Amount, AActor* Source = nullptr);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vault|Combat")
    void RestoreVitals(float Health, float Mana, float Stamina);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vault|Combat")
    void SetMaximumHealth(float Maximum);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vault|Combat")
    void SetEquipmentModifiers(float Outgoing, float Incoming);
    void SetPowerMultiplier(float Multiplier);
    bool IsHostileTo(const UVaultCombatComponent& Other) const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Vault|Combat", meta=(ClampMin="0"))
    int32 TeamId = 0;

    UPROPERTY(BlueprintAssignable, Category="Vault|Combat")
    FVaultVitalsChanged OnVitalsChanged;

    UPROPERTY(BlueprintAssignable, Category="Vault|Combat")
    FVaultDefeated OnDefeated;

    UPROPERTY(BlueprintAssignable, Category="Vault|Combat")
    FVaultActionPerformed OnActionPerformed;

    UPROPERTY(BlueprintAssignable, Category="Vault|Combat")
    FVaultActionRejected OnActionRejected;

private:
    friend class UVaultAbilityAction;
    friend class AVaultBoltProjectile;

    void ExecuteAction(EVaultAction Action);
    bool PerformCloseAttack(float BaseDamage, float Range, float Radius, float LiftSpeed = 0.0f);
    void LaunchBolt();
    void HealNearbyAllies();
    void ApplyBurn(UVaultCombatComponent& Target);
    void ApplyDamageInternal(float Amount, AActor* Source, bool bUseSourcePower);
    void ApplyHealthEffect(float Delta, AActor* Source);
    void ApplyStagger();
    void HandleAbilityFailed(const UGameplayAbility* Ability, const FGameplayTagContainer& Reasons);
    void ReportActionFailure(EVaultAction Action, EVaultActionFailure Reason);
    TPair<float, float> GetLongestEffectTiming(const FGameplayTagContainer& Tags) const;
    void HandleAttributeChanged(const FOnAttributeChangeData& Change);
    void RegenerateResources();
    void ResetCombo();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastAction(EVaultAction Action);

    UFUNCTION(Client, Reliable)
    void ClientActionRejected(EVaultAction Action, EVaultActionFailure Reason);

    UPROPERTY(Replicated)
    int32 ComboStep = 0;

    FTimerHandle RegenerationTimer;
    FTimerHandle ComboTimer;
    double PerfectGuardUntil = 0.0;
    bool bInitialized = false;
    bool bDefeatBroadcast = false;
};
