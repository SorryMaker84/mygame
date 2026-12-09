#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "VaultMovementComponent.generated.h"

UCLASS()
class UVaultMovementComponent : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:
    void SetSprinting(bool bEnabled) { bWantsSprint = bEnabled; }
    bool WantsSprint() const { return bWantsSprint; }
    virtual float GetMaxSpeed() const override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

private:
    bool bWantsSprint = false;
};
