#pragma once
#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayEffect.h"
#include "LessonAbility.generated.h"

UCLASS()
class ULessonCost : public UGameplayEffect
{
    GENERATED_BODY()
public:
    ULessonCost();
};

UCLASS()
class ULessonAbility : public UGameplayAbility
{
    GENERATED_BODY()
public:
    ULessonAbility();
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* Info, const FGameplayAbilityActivationInfo Activation,
        const FGameplayEventData* Data) override;
};
