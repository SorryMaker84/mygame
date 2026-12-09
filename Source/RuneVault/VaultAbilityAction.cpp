#include "VaultAbilityAction.h"
#include "VaultAbilityCue.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "VaultAbilityAttributes.h"

namespace VaultAbilityTags
{
    UE_DEFINE_GAMEPLAY_TAG(Guarded, "Vault.State.Guarded");
    UE_DEFINE_GAMEPLAY_TAG(Evading, "Vault.State.Evading");
    UE_DEFINE_GAMEPLAY_TAG(Burning, "Vault.State.Burning");
    UE_DEFINE_GAMEPLAY_TAG(Staggered, "Vault.State.Staggered");
    UE_DEFINE_GAMEPLAY_TAG(HealthDelta, "Vault.Data.HealthDelta");
    UE_DEFINE_GAMEPLAY_TAG(DamageBase, "Vault.Data.DamageBase");
    UE_DEFINE_GAMEPLAY_TAG(UseSourcePower, "Vault.Data.UseSourcePower");

    UE_DEFINE_GAMEPLAY_TAG_STATIC(Casting, "Vault.State.Casting");
    UE_DEFINE_GAMEPLAY_TAG(SharedSpellCooldown, "Vault.Cooldown.SharedSpell");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(FailUnavailable, "Vault.Action.Failure.Unavailable");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(FailDefeated, "Vault.Action.Failure.Defeated");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(FailStaggered, "Vault.Action.Failure.Staggered");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(FailCooldown, "Vault.Action.Failure.Cooldown");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(FailMana, "Vault.Action.Failure.Mana");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(FailStamina, "Vault.Action.Failure.Stamina");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(CooldownMelee, "Vault.Cooldown.Melee");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(CooldownHeavy, "Vault.Cooldown.Heavy");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(CooldownBolt, "Vault.Cooldown.Bolt");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(CooldownDash, "Vault.Cooldown.Dash");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(CooldownHeal, "Vault.Cooldown.Heal");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(CooldownGuard, "Vault.Cooldown.Guard");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(AbilityMelee, "Vault.Ability.Melee");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(AbilityHeavy, "Vault.Ability.Heavy");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(AbilityBolt, "Vault.Ability.Bolt");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(AbilityDash, "Vault.Ability.Dash");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(AbilityHeal, "Vault.Ability.Heal");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(AbilityGuard, "Vault.Ability.Guard");

    FGameplayTag Cooldown(EVaultAction Action)
    {
        switch (Action)
        {
        case EVaultAction::Melee: return CooldownMelee;
        case EVaultAction::Heavy: return CooldownHeavy;
        case EVaultAction::Bolt: return CooldownBolt;
        case EVaultAction::Dash: return CooldownDash;
        case EVaultAction::Heal: return CooldownHeal;
        case EVaultAction::Guard: return CooldownGuard;
        }
        return FGameplayTag();
    }

    FGameplayTag Ability(EVaultAction Action)
    {
        switch (Action)
        {
        case EVaultAction::Melee: return AbilityMelee;
        case EVaultAction::Heavy: return AbilityHeavy;
        case EVaultAction::Bolt: return AbilityBolt;
        case EVaultAction::Dash: return AbilityDash;
        case EVaultAction::Heal: return AbilityHeal;
        case EVaultAction::Guard: return AbilityGuard;
        }
        return FGameplayTag();
    }

    FGameplayTag Failure(EVaultActionFailure Reason)
    {
        switch (Reason)
        {
        case EVaultActionFailure::Defeated: return FailDefeated;
        case EVaultActionFailure::Staggered: return FailStaggered;
        case EVaultActionFailure::Cooldown: return FailCooldown;
        case EVaultActionFailure::InsufficientMana: return FailMana;
        case EVaultActionFailure::InsufficientStamina: return FailStamina;
        default: return FailUnavailable;
        }
    }

    EVaultActionFailure DecodeFailure(const FGameplayTagContainer& Tags)
    {
        for (const EVaultActionFailure Reason : {EVaultActionFailure::Defeated, EVaultActionFailure::Staggered,
            EVaultActionFailure::Cooldown, EVaultActionFailure::InsufficientMana, EVaultActionFailure::InsufficientStamina})
        {
            if (Tags.HasTagExact(Failure(Reason)))
            {
                return Reason;
            }
        }
        return EVaultActionFailure::Unavailable;
    }
}

namespace
{
    bool UsesMana(EVaultAction Action)
    {
        return Action == EVaultAction::Bolt || Action == EVaultAction::Heal;
    }

    FGameplayModifierInfo FixedModifier(const FGameplayAttribute& Attribute, float Value)
    {
        FGameplayModifierInfo Modifier;
        Modifier.Attribute = Attribute;
        Modifier.ModifierOp = EGameplayModOp::AddBase;
        Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Value));
        return Modifier;
    }

    FGameplayModifierInfo DynamicHealthModifier()
    {
        FSetByCallerFloat Magnitude;
        Magnitude.DataTag = VaultAbilityTags::HealthDelta;

        FGameplayModifierInfo Modifier;
        Modifier.Attribute = UVaultAbilityAttributes::GetHealthAttribute();
        Modifier.ModifierOp = EGameplayModOp::AddBase;
        Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
        return Modifier;
    }

    FGameplayModifierInfo DamageModifier()
    {
        FCustomCalculationBasedFloat Magnitude;
        Magnitude.CalculationClassMagnitude = UVaultAbilityDamageMagnitude::StaticClass();

        FGameplayModifierInfo Modifier;
        Modifier.Attribute = UVaultAbilityAttributes::GetHealthAttribute();
        Modifier.ModifierOp = EGameplayModOp::AddBase;
        Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
        return Modifier;
    }
}

UVaultAbilityAction::UVaultAbilityAction()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    CooldownGameplayEffectClass = UVaultAbilityTimedEffect::StaticClass();
    ActivationBlockedTags.AddTag(VaultAbilityTags::Staggered);
}

void UVaultAbilityAction::Configure(EVaultAction InAction, float InCooldownSeconds,
    TSubclassOf<UGameplayEffect> CostClass)
{
    Action = InAction;
    CooldownSeconds = InCooldownSeconds;
    CostGameplayEffectClass = CostClass;

    CooldownTags.AddTag(VaultAbilityTags::Cooldown(Action));
    if (UsesMana(Action))
    {
        CooldownTags.AddTag(VaultAbilityTags::SharedSpellCooldown);
    }
    if (Action == EVaultAction::Bolt)
    {
        ActivationOwnedTags.AddTag(VaultAbilityTags::Casting);
    }
    if (Action == EVaultAction::Dash)
    {
        CancelAbilitiesWithTag.AddTag(VaultAbilityTags::Ability(EVaultAction::Bolt));
    }
    FGameplayTagContainer Asset;
    Asset.AddTag(VaultAbilityTags::Ability(Action));
    SetAssetTags(Asset);
}

TSubclassOf<UGameplayAbility> UVaultAbilityAction::ClassFor(EVaultAction Action)
{
    switch (Action)
    {
    case EVaultAction::Melee: return UVaultAbilityMelee::StaticClass();
    case EVaultAction::Heavy: return UVaultAbilityHeavy::StaticClass();
    case EVaultAction::Bolt: return UVaultAbilityBolt::StaticClass();
    case EVaultAction::Dash: return UVaultAbilityDash::StaticClass();
    case EVaultAction::Heal: return UVaultAbilityHeal::StaticClass();
    case EVaultAction::Guard: return UVaultAbilityGuard::StaticClass();
    }
    return nullptr;
}

const FGameplayTagContainer* UVaultAbilityAction::GetCooldownTags() const
{
    return &CooldownTags;
}

bool UVaultAbilityAction::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
    const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
    const auto* Combat = ActorInfo ? Cast<UVaultCombatComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;
    EVaultActionFailure Reason = EVaultActionFailure::Unavailable;
    if (!Combat || !Combat->IsAlive())
    {
        Reason = EVaultActionFailure::Defeated;
    }
    else if (Combat->IsStaggered())
    {
        Reason = EVaultActionFailure::Staggered;
    }
    else if (Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
    {
        return true;
    }
    else if (OptionalRelevantTags)
    {
        if (!CheckCooldown(Handle, ActorInfo))
        {
            Reason = EVaultActionFailure::Cooldown;
        }
        else if (!CheckCost(Handle, ActorInfo))
        {
            Reason = UsesMana(Action) ? EVaultActionFailure::InsufficientMana : EVaultActionFailure::InsufficientStamina;
        }
    }
    if (OptionalRelevantTags)
    {
        OptionalRelevantTags->AddTag(VaultAbilityTags::Failure(Reason));
    }
    return false;
}

void UVaultAbilityAction::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    auto* Combat = ActorInfo ? Cast<UVaultCombatComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;
    if (!Combat || !CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        if (Combat)
        {
            Combat->ReportActionFailure(Action, EVaultActionFailure::Unavailable);
        }
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    if (Action == EVaultAction::Bolt)
    {
        bBoltPending = true;
        auto* Windup = UAbilityTask_WaitDelay::WaitDelay(this, 0.18f);
        Windup->OnFinish.AddDynamic(this, &UVaultAbilityAction::FinishBoltWindup);
        Windup->ReadyForActivation();
        return;
    }

    Combat->ExecuteAction(Action);
    EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UVaultAbilityAction::FinishBoltWindup()
{
    bBoltPending = false;
    auto* Combat = Cast<UVaultCombatComponent>(GetAbilitySystemComponentFromActorInfo());
    const bool bCanRelease = Combat && Combat->IsAlive() && !Combat->IsStaggered();
    if (bCanRelease)
    {
        Combat->ExecuteAction(Action);
    }
    EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, !bCanRelease);
}

void UVaultAbilityAction::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    const bool bInterrupted = bBoltPending && bWasCancelled;
    bBoltPending = false;
    if (bInterrupted)
    {
        auto* Combat = Cast<UVaultCombatComponent>(GetAbilitySystemComponentFromActorInfo());
        if (Combat && Combat->IsAlive())
        {
            Combat->ReportActionFailure(Action, EVaultActionFailure::Interrupted);
        }
    }
    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UVaultAbilityAction::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
    const auto Apply = [&](FGameplayTag Tag, float Seconds)
    {
        const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(
            Handle, ActorInfo, ActivationInfo, CooldownGameplayEffectClass);
        if (Spec.IsValid())
        {
            Spec.Data->SetDuration(Seconds, true);
            Spec.Data->DynamicGrantedTags.AddTag(Tag);
            ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, Spec);
        }
    };

    Apply(VaultAbilityTags::Cooldown(Action), CooldownSeconds);
    if (UsesMana(Action))
    {
        Apply(VaultAbilityTags::SharedSpellCooldown, 0.45f);
    }
}

UVaultAbilityDamageMagnitude::UVaultAbilityDamageMagnitude()
    : SourcePower(UVaultAbilityAttributes::GetDamagePowerAttribute(), EGameplayEffectAttributeCaptureSource::Source, true),
      TargetDamageReceived(UVaultAbilityAttributes::GetDamageReceivedAttribute(), EGameplayEffectAttributeCaptureSource::Target, false)
{
    RelevantAttributesToCapture.Add(SourcePower);
    RelevantAttributesToCapture.Add(TargetDamageReceived);
}

float UVaultAbilityDamageMagnitude::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
    FAggregatorEvaluateParameters Evaluation;
    Evaluation.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
    Evaluation.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();
    float Power = 1.0f;
    float DamageReceived = 1.0f;
    if (Spec.GetSetByCallerMagnitude(VaultAbilityTags::UseSourcePower, false) > 0.0f)
    {
        GetCapturedAttributeMagnitude(SourcePower, Spec, Evaluation, Power);
    }
    GetCapturedAttributeMagnitude(TargetDamageReceived, Spec, Evaluation, DamageReceived);
    return -Spec.GetSetByCallerMagnitude(VaultAbilityTags::DamageBase, false) * Power * DamageReceived;
}

UVaultAbilityTimedEffect::UVaultAbilityTimedEffect()
{
    DurationPolicy = EGameplayEffectDurationType::HasDuration;
    DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(1.0f));
}

UVaultAbilityHealthEffect::UVaultAbilityHealthEffect()
{
    FGameplayEffectCue& Cue = GameplayCues.Emplace_GetRef(UVaultAbilityCue::GetHealthCueTag(), 0.0f, 80.0f);
    Cue.MagnitudeAttribute = UVaultAbilityAttributes::GetHealthAttribute();
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(DynamicHealthModifier());
}

UVaultAbilityDamageEffect::UVaultAbilityDamageEffect()
{
    FGameplayEffectCue& Cue = GameplayCues.Emplace_GetRef(UVaultAbilityCue::GetHealthCueTag(), 0.0f, 80.0f);
    Cue.MagnitudeAttribute = UVaultAbilityAttributes::GetHealthAttribute();
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(DamageModifier());
}

UVaultAbilityBurnEffect::UVaultAbilityBurnEffect()
{
    DurationPolicy = EGameplayEffectDurationType::HasDuration;
    DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(2.5f));
    Period = FScalableFloat(0.75f);
    bExecutePeriodicEffectOnApplication = false;

    StackingType = EGameplayEffectStackingType::AggregateByTarget;
    StackLimitCount = 1;
    StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;

    Modifiers.Add(DamageModifier());
}

UVaultAbilityMeleeCost::UVaultAbilityMeleeCost()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(FixedModifier(UVaultAbilityAttributes::GetStaminaAttribute(), -10.0f));
}

UVaultAbilityMelee::UVaultAbilityMelee()
{
    Configure(EVaultAction::Melee, 0.35f, UVaultAbilityMeleeCost::StaticClass());
}

UVaultAbilityHeavyCost::UVaultAbilityHeavyCost()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(FixedModifier(UVaultAbilityAttributes::GetStaminaAttribute(), -24.0f));
}

UVaultAbilityHeavy::UVaultAbilityHeavy()
{
    Configure(EVaultAction::Heavy, 1.25f, UVaultAbilityHeavyCost::StaticClass());
}

UVaultAbilityBoltCost::UVaultAbilityBoltCost()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(FixedModifier(UVaultAbilityAttributes::GetManaAttribute(), -18.0f));
}

UVaultAbilityBolt::UVaultAbilityBolt()
{
    Configure(EVaultAction::Bolt, 1.8f, UVaultAbilityBoltCost::StaticClass());
}

UVaultAbilityDashCost::UVaultAbilityDashCost()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(FixedModifier(UVaultAbilityAttributes::GetStaminaAttribute(), -20.0f));
}

UVaultAbilityDash::UVaultAbilityDash()
{
    Configure(EVaultAction::Dash, 1.4f, UVaultAbilityDashCost::StaticClass());
}

UVaultAbilityHealCost::UVaultAbilityHealCost()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(FixedModifier(UVaultAbilityAttributes::GetManaAttribute(), -27.0f));
}

UVaultAbilityHeal::UVaultAbilityHeal()
{
    Configure(EVaultAction::Heal, 4.5f, UVaultAbilityHealCost::StaticClass());
}

UVaultAbilityGuardCost::UVaultAbilityGuardCost()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(FixedModifier(UVaultAbilityAttributes::GetStaminaAttribute(), -12.0f));
}

UVaultAbilityGuard::UVaultAbilityGuard()
{
    Configure(EVaultAction::Guard, 1.7f, UVaultAbilityGuardCost::StaticClass());
}
