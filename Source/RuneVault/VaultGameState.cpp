#include "VaultGameState.h"

#include "Net/UnrealNetwork.h"

void AVaultGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AVaultGameState, Status);
}

void AVaultGameState::SetRunStatus(const FVaultRunStatus& NewStatus)
{
    if (HasAuthority())
    {
        Status = NewStatus;
        ForceNetUpdate();
        OnRunChanged.Broadcast();
    }
}

void AVaultGameState::OnRep_Status()
{
    OnRunChanged.Broadcast();
}
