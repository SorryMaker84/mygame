#include "VaultSaveSubsystem.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "VaultProgress.h"

FString UVaultSaveSubsystem::SlotName(int32 Index) const
{
    FString Base = TEXT("RuneVault_Checkpoint");
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("VaultSmokeTest")))
    {
        Base = TEXT("RuneVault_AutomatedCheckpoint");
    }
#endif
    if (Index == AutoSlot) return Base + TEXT("_Auto");
    return Index == 1 ? Base : Base + FString::Printf(TEXT("_%d"), Index);
}

bool UVaultSaveSubsystem::Write(UVaultSaveGame* Save, bool bAutomatic) const
{
    if (!Save || (!bAutomatic && Selected == AutoSlot)) return false;
    return UGameplayStatics::SaveGameToSlot(Save, SlotName(bAutomatic ? AutoSlot : Selected), 0);
}

UVaultSaveGame* UVaultSaveSubsystem::Read() const
{
    auto* Save = Cast<UVaultSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName(Selected), 0));
    if (!Save || Save->Version < 1 || Save->Version > UVaultSaveGame::CurrentVersion) return nullptr;
    // Older saves contain stacked equipment with no per-instance IDs.
    Save->Version = UVaultSaveGame::CurrentVersion;
    return Save;
}
