#include "VaultWidgetAssets.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetTree.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "VaultWidget.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"

bool GenerateVaultWidgetAssets()
{
    constexpr TCHAR PackageName[] = TEXT("/Game/Course/WBP_VaultHUD");
    constexpr TCHAR ObjectPath[] = TEXT("/Game/Course/WBP_VaultHUD.WBP_VaultHUD");
    if (const UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, ObjectPath, nullptr, LOAD_NoWarn))
    {
        return Existing->ParentClass == UVaultWidget::StaticClass() && Existing->WidgetTree->RootWidget != nullptr;
    }

    UPackage* Package = CreatePackage(PackageName);
    UWidgetBlueprint* Blueprint = FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(
        Package, TEXT("WBP_VaultHUD"), BPTYPE_Normal, UVaultWidget::StaticClass(), nullptr, NAME_None, false);
    if (!Blueprint)
    {
        UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not create WBP_VaultHUD"));
        return false;
    }

    UVaultWidget::BuildHUDTree(*Blueprint->WidgetTree);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    if (Blueprint->Status == BS_Error)
    {
        UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not compile WBP_VaultHUD"));
        return false;
    }

    FAssetRegistryModule::AssetCreated(Blueprint);
    Package->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Package, Blueprint, *Filename, SaveArgs))
    {
        UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not save WBP_VaultHUD"));
        return false;
    }

    UE_LOG(LogTemp, Display, TEXT("VaultCourseAssets generated WBP_VaultHUD with native BindWidget properties"));
    return true;
}
