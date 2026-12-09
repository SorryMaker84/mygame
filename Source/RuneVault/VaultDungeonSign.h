#pragma once

#include "Blueprint/UserWidget.h"
#include "VaultDungeonSign.generated.h"

class STextBlock;

UCLASS()
class UVaultDungeonSign final : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetLabel(const FText& Text, const FLinearColor& Color);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    TSharedPtr<STextBlock> Label;
    FText LabelText;
    FLinearColor LabelColor = FLinearColor::White;
};
