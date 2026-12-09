#pragma once

class UVaultCombatComponent;

namespace VaultCombatTests
{
#if !UE_BUILD_SHIPPING
    bool RunImmediate(UVaultCombatComponent& Combat);
#endif
}
