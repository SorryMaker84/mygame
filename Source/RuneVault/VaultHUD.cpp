#include "VaultHUD.h"

#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "VaultWidget.h"

AVaultHUD::AVaultHUD()
{
    HUDWidgetClass = TSoftClassPtr<UVaultWidget>(FSoftObjectPath(TEXT("/Game/Course/WBP_VaultHUD.WBP_VaultHUD_C")));
}

void AVaultHUD::BeginPlay()
{
    Super::BeginPlay();
    EnsureWidget();
}

void AVaultHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (View)
    {
        View->ResetPanels();
        View->RemoveFromParent();
        View = nullptr;
    }
    Super::EndPlay(EndPlayReason);
}

void AVaultHUD::EnsureWidget()
{
    APlayerController* PC = GetOwningPlayerController();
    if (View || !PC || !PC->IsLocalController() || !FApp::CanEverRender())
    {
        return;
    }

    UClass* ViewClass = HUDWidgetClass.LoadSynchronous();
    View = CreateWidget<UVaultWidget>(PC, ViewClass ? ViewClass : UVaultWidget::StaticClass());
    if (View)
    {
        if (ViewClass)
        {
            ensureMsgf(View->HasDesignerBindings(), TEXT("RuneVault HUD %s did not bind its named designer widgets."), *GetNameSafe(ViewClass));
        }
        UE_LOG(LogTemp, Display, TEXT("RuneVault HUD created: class=%s designer bindings=%s"),
            *GetNameSafe(View->GetClass()), View->HasDesignerBindings() ? TEXT("yes") : TEXT("no (native fallback)"));
        View->BindHUD(this);
        View->AddToPlayerScreen(0);
        View->Present(Snapshot);
    }
}

void AVaultHUD::SetSnapshot(const FVaultHUDSnapshot& InSnapshot)
{
    Snapshot = InSnapshot;
    EnsureWidget();
    if (View)
    {
        View->Present(Snapshot);
    }
}

void AVaultHUD::ToggleMenu()
{
    if (IsMenuOpen())
    {
        CloseMenu();
    }
    else
    {
        ShowPanel(EVaultMenuPanel::Inventory);
    }
}

void AVaultHUD::TogglePanel(EVaultMenuPanel Panel)
{
    if (IsDefeatPromptOpen())
    {
        return;
    }

    if (IsMenuOpen() && View->GetMenuPanel() == Panel)
    {
        CloseMenu();
    }
    else
    {
        ShowPanel(Panel);
    }
}

void AVaultHUD::ShowPanel(EVaultMenuPanel Panel)
{
    EnsureWidget();
    if (View)
    {
        View->OpenMenu(Panel);
    }
}

void AVaultHUD::CloseMenu()
{
    if (View)
    {
        View->CloseMenu();
    }
}

bool AVaultHUD::IsMenuOpen() const
{
    return View && (View->IsMenuOpen() || View->IsDefeatPromptOpen());
}

bool AVaultHUD::IsDefeatPromptOpen() const
{
    return View && View->IsDefeatPromptOpen();
}

bool AVaultHUD::HasDesignerBindings() const
{
    return View && View->HasDesignerBindings();
}

#if !UE_BUILD_SHIPPING
bool AVaultHUD::ActivateDefeatRetryForTest()
{
    return View && View->ActivateDefeatRetryForTest();
}
#endif
