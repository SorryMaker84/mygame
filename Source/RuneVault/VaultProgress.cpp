#include "VaultProgress.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void UVaultCatalog::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ItemTable = NewObject<UDataTable>(this);
    ItemTable->RowStruct = FVaultItemRow::StaticStruct();

    FString Csv;
    const FString ItemPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/Items.csv"));
    if (!FFileHelper::LoadFileToString(Csv, *ItemPath))
    {
        UE_LOG(LogTemp, Error, TEXT("RuneVault item catalog unavailable: %s"), *ItemPath);
        return;
    }
    for (const FString& Message : ItemTable->CreateTableFromCSVString(Csv))
    {
        UE_LOG(LogTemp, Warning, TEXT("RuneVault item catalog: %s"), *Message);
    }
}

const FVaultItemRow* UVaultCatalog::FindItem(FName ItemId) const
{
    return ItemTable && !ItemId.IsNone() ? ItemTable->FindRow<FVaultItemRow>(ItemId, TEXT("Vault catalog"), false) : nullptr;
}
