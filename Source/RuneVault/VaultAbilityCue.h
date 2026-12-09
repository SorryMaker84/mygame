#pragma once

#include "GameplayCueNotify_Static.h"
#include "VaultAbilityCue.generated.h"

/** Local presentation for an executed health Gameplay Effect. */
UCLASS()
class UVaultAbilityCue : public UGameplayCueNotify_Static
{
    GENERATED_BODY()

public:
    explicit UVaultAbilityCue(const FObjectInitializer& Initializer);

    static FGameplayTag GetHealthCueTag();
    static void RegisterRuntimeCue();

    virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;
};
