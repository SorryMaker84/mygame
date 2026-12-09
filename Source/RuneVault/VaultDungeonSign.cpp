#include "VaultDungeonSign.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

void UVaultDungeonSign::SetLabel(const FText& Text, const FLinearColor& Color)
{
    LabelText = Text;
    LabelColor = Color;
    if (Label)
    {
        Label->SetText(LabelText);
        Label->SetColorAndOpacity(FSlateColor(LabelColor));
    }
}

TSharedRef<SWidget> UVaultDungeonSign::RebuildWidget()
{
    // Slate supplies a composite font with CJK glyphs in cooked games.
    FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 48.0f);
    Font.OutlineSettings.OutlineSize = 2;
    return SNew(SBox)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            SAssignNew(Label, STextBlock)
            .Font(Font)
            .Text(LabelText)
            .ColorAndOpacity(FSlateColor(LabelColor))
        ];
}

void UVaultDungeonSign::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Label.Reset();
}
