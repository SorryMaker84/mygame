#include "VaultDungeonPalette.h"

#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/SoftObjectPtr.h"

namespace
{
UMaterialInterface* ResolveVaultSurface()
{
    static TSoftObjectPtr<UMaterialInterface> Surface(
        FSoftObjectPath(TEXT("/Game/Course/M_VaultSurface.M_VaultSurface")));
    static bool bMissing = false;
    if (UMaterialInterface* Material = Surface.Get())
    {
        return Material;
    }
    if (bMissing)
    {
        return nullptr;
    }

    UMaterialInterface* Material = Surface.LoadSynchronous();
    // The editor asset generator can run later. ResolveObject still succeeds if it loads the asset.
    bMissing = Material == nullptr;
    return Material;
}
}

void VaultDungeonPalette::Tint(UMeshComponent& Mesh, const FLinearColor& Color, float Glow)
{
    UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(0));
    if (!Material)
    {
        // When the optional asset has yet to be generated the mesh keeps its default material.
        if (UMaterialInterface* Surface = ResolveVaultSurface())
        {
            Material = Mesh.CreateDynamicMaterialInstance(0, Surface);
        }
    }
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Color"), Color);
        Material->SetScalarParameterValue(TEXT("Glow"), Glow);
    }
}
