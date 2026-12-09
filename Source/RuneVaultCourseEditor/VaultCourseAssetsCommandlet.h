#pragma once

#include "Commandlets/Commandlet.h"
#include "VaultCourseAssetsCommandlet.generated.h"

/** Generates the editor assets used by the course's Blueprint, data-table and materials lessons. */
UCLASS()
class UVaultCourseAssetsCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UVaultCourseAssetsCommandlet();
    virtual int32 Main(const FString& Params) override;
};
