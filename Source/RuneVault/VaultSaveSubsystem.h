#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VaultSaveSubsystem.generated.h"

class UVaultSaveGame;

UCLASS()
class UVaultSaveSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static constexpr int32 AutoSlot = 4;
    int32 GetSlotIndex() const { return Selected; }
    void CycleSlot() { Selected = Selected % AutoSlot + 1; }
    bool Write(UVaultSaveGame* Save, bool bAutomatic) const;
    UVaultSaveGame* Read() const;

private:
    FString SlotName(int32 Index) const;
    int32 Selected = 1;
};
