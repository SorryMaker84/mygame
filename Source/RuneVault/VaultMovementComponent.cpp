#include "VaultMovementComponent.h"

#include "GameFramework/Character.h"

namespace
{
class FSavedVaultMove final : public FSavedMove_Character
{
public:
    using Super = FSavedMove_Character;

    virtual void Clear() override
    {
        Super::Clear();
        bSprint = false;
    }

    virtual uint8 GetCompressedFlags() const override
    {
        return Super::GetCompressedFlags() | (bSprint ? FLAG_Custom_0 : 0);
    }

    virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override
    {
        const auto* Next = static_cast<const FSavedVaultMove*>(NewMove.Get());
        return bSprint == Next->bSprint && Super::CanCombineWith(NewMove, Character, MaxDelta);
    }

    virtual void SetMoveFor(ACharacter* Character, float Delta, const FVector& NewAcceleration,
        FNetworkPredictionData_Client_Character& ClientData) override
    {
        Super::SetMoveFor(Character, Delta, NewAcceleration, ClientData);
        bSprint = CastChecked<UVaultMovementComponent>(Character->GetCharacterMovement())->WantsSprint();
    }

    virtual void PrepMoveFor(ACharacter* Character) override
    {
        Super::PrepMoveFor(Character);
        CastChecked<UVaultMovementComponent>(Character->GetCharacterMovement())->SetSprinting(bSprint);
    }

private:
    bool bSprint = false;
};

class FVaultPredictionData final : public FNetworkPredictionData_Client_Character
{
public:
    explicit FVaultPredictionData(const UCharacterMovementComponent& Movement)
        : FNetworkPredictionData_Client_Character(Movement)
    {
    }

    virtual FSavedMovePtr AllocateNewMove() override
    {
        return MakeShared<FSavedVaultMove>();
    }
};
}

float UVaultMovementComponent::GetMaxSpeed() const
{
    const float Speed = Super::GetMaxSpeed();
    return bWantsSprint && IsMovingOnGround() && !IsCrouching() ? Speed * 1.52f : Speed;
}

void UVaultMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
    Super::UpdateFromCompressedFlags(Flags);
    bWantsSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UVaultMovementComponent::GetPredictionData_Client() const
{
    if (!ClientPredictionData)
    {
        auto* Mutable = const_cast<UVaultMovementComponent*>(this);
        Mutable->ClientPredictionData = new FVaultPredictionData(*this);
    }
    return ClientPredictionData;
}
