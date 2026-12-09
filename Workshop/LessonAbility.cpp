#include "LessonAbility.h"
#include "VaultAbilityAttributes.h"

ULessonCost::ULessonCost()
{
    DurationPolicy = EGameplayEffectDurationType::Instant; // 支付一次，结束时不返还。
    FGameplayModifierInfo& Cost = Modifiers.AddDefaulted_GetRef();
    Cost.Attribute = UVaultAbilityAttributes::GetStaminaAttribute();
    Cost.ModifierOp = EGameplayModOp::Additive;
    Cost.ModifierMagnitude = FScalableFloat(-20.f);
}

ULessonAbility::ULessonAbility()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    CostGameplayEffectClass = ULessonCost::StaticClass();
}

void ULessonAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* Info, const FGameplayAbilityActivationInfo Activation,
    const FGameplayEventData* Data)
{
    const bool Paid = CommitAbility(Handle, Info, Activation); // 在生效前统一检查并支付。
    UE_LOG(LogTemp, Display, TEXT("Lesson ability committed=%d"), Paid);
    EndAbility(Handle, Info, Activation, true, !Paid); // 成功和取消都结束。
}
