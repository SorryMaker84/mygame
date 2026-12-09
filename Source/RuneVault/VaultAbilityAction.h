#pragma once

#include "Abilities/GameplayAbility.h"
#include "GameplayEffect.h"
#include "GameplayModMagnitudeCalculation.h"
#include "NativeGameplayTags.h"
#include "VaultCombatComponent.h"
#include "VaultAbilityAction.generated.h"

namespace VaultAbilityTags
{
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Guarded);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Evading);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Burning);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Staggered);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(SharedSpellCooldown);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(HealthDelta);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(DamageBase);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(UseSourcePower);

    FGameplayTag Cooldown(EVaultAction Action);
    FGameplayTag Ability(EVaultAction Action);
    FGameplayTag Failure(EVaultActionFailure Reason);
    EVaultActionFailure DecodeFailure(const FGameplayTagContainer& Tags);
}

UCLASS(Abstract)
class UVaultAbilityAction : public UGameplayAbility
{
    GENERATED_BODY()

public:
    UVaultAbilityAction();

    static TSubclassOf<UGameplayAbility> ClassFor(EVaultAction Action);
    EVaultAction GetAction() const { return Action; }
    float GetCooldownSeconds() const { return CooldownSeconds; }
    virtual const FGameplayTagContainer* GetCooldownTags() const override;

protected:
    void Configure(EVaultAction InAction, float InCooldownSeconds, TSubclassOf<UGameplayEffect> CostClass);
    virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
        FGameplayTagContainer* OptionalRelevantTags) const override;
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo) const override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    UFUNCTION()
    void FinishBoltWindup();

    EVaultAction Action = EVaultAction::Melee;
    FGameplayTagContainer CooldownTags;
    float CooldownSeconds = 0.0f;
    bool bBoltPending = false;
};

UCLASS()
class UVaultAbilityDamageMagnitude : public UGameplayModMagnitudeCalculation
{
    GENERATED_BODY()

public:
    UVaultAbilityDamageMagnitude();
    virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;

private:
    FGameplayEffectAttributeCaptureDefinition SourcePower;
    FGameplayEffectAttributeCaptureDefinition TargetDamageReceived;
};

UCLASS()
class UVaultAbilityDamageEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityDamageEffect();
};

UCLASS()
class UVaultAbilityTimedEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityTimedEffect();
};

UCLASS()
class UVaultAbilityHealthEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityHealthEffect();
};

UCLASS()
class UVaultAbilityBurnEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityBurnEffect();
};

UCLASS()
class UVaultAbilityMeleeCost : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityMeleeCost();
};

UCLASS()
class UVaultAbilityMelee : public UVaultAbilityAction
{
    GENERATED_BODY()

public:
    UVaultAbilityMelee();
};

UCLASS()
class UVaultAbilityHeavyCost : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityHeavyCost();
};

UCLASS()
class UVaultAbilityHeavy : public UVaultAbilityAction
{
    GENERATED_BODY()

public:
    UVaultAbilityHeavy();
};

UCLASS()
class UVaultAbilityBoltCost : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityBoltCost();
};

UCLASS()
class UVaultAbilityBolt : public UVaultAbilityAction
{
    GENERATED_BODY()

public:
    UVaultAbilityBolt();
};

UCLASS()
class UVaultAbilityDashCost : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityDashCost();
};

UCLASS()
class UVaultAbilityDash : public UVaultAbilityAction
{
    GENERATED_BODY()

public:
    UVaultAbilityDash();
};

UCLASS()
class UVaultAbilityHealCost : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityHealCost();
};

UCLASS()
class UVaultAbilityHeal : public UVaultAbilityAction
{
    GENERATED_BODY()

public:
    UVaultAbilityHeal();
};

UCLASS()
class UVaultAbilityGuardCost : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UVaultAbilityGuardCost();
};

UCLASS()
class UVaultAbilityGuard : public UVaultAbilityAction
{
    GENERATED_BODY()

public:
    UVaultAbilityGuard();
};
