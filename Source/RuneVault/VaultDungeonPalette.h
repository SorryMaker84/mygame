#pragma once

#include "CoreMinimal.h"

class UMeshComponent;

namespace VaultDungeonPalette
{
    void Tint(UMeshComponent& Mesh, const FLinearColor& Color, float Glow = 0.08f);
}
