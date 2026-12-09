#include "VaultPlayerController.h"

#include "AudioDevice.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "VaultCharacter.h"
#include "VaultGameMode.h"
#include "VaultGameState.h"
#include "VaultHUD.h"
#include "VaultPlayerState.h"
#include "VaultPerformance.h"
#include "VaultSaveSubsystem.h"

#define LOCTEXT_NAMESPACE "VaultController"

namespace
{
constexpr TCHAR LevelPackage[] = TEXT("/Engine/Maps/Entry");
constexpr TCHAR SettingsSection[] = TEXT("RuneVault.Settings");

FText SlotLabel(int32 Slot)
{
    return Slot == UVaultSaveSubsystem::AutoSlot ? LOCTEXT("AutomaticSlot", "自动存档（只读）") :
        FText::Format(LOCTEXT("ManualSlot", "手动存档 {0}"), FText::AsNumber(Slot));
}
}

void AVaultPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController())
    {
        GConfig->GetFloat(SettingsSection, TEXT("LookSensitivity"), LookSensitivity, GGameUserSettingsIni);
        LookSensitivity = FMath::Clamp(LookSensitivity, 0.35f, 2.0f);
        GConfig->GetBool(SettingsSection, TEXT("SwapSpells"), bSwapSpells, GGameUserSettingsIni);
        GConfig->GetFloat(SettingsSection, TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
        MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);
        ApplyMasterVolume();
        bOpenFrontPageOnStart = GetNetMode() == NM_Standalone && FParse::Param(FCommandLine::Get(), TEXT("VaultMainMenu"));
        GetWorldTimerManager().SetTimer(HudTimer, this, &AVaultPlayerController::Refresh, 0.1f, true);
        Refresh();
    }
}

void AVaultPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(HudTimer);
    if (AVaultHUD* HUD = ObservedHUD.Get()) { HUD->OnCommand.RemoveAll(this); }
    if (AVaultGameState* State = ObservedGameState.Get()) { State->OnRunChanged.RemoveDynamic(this, &AVaultPlayerController::RefreshHUD); }
    if (AVaultPlayerState* State = ObservedPlayerState.Get()) { State->OnProgressChanged.RemoveDynamic(this, &AVaultPlayerController::RefreshHUD); }
    if (UVaultCombatComponent* Combat = ObservedCombat.Get())
    {
        Combat->OnVitalsChanged.RemoveDynamic(this, &AVaultPlayerController::RefreshHUD);
        Combat->OnActionRejected.RemoveDynamic(this, &AVaultPlayerController::HandleActionRejected);
    }
    Super::EndPlay(Reason);
}

void AVaultPlayerController::ApplyMasterVolume()
{
    if (FAudioDeviceHandle Audio = GetWorld()->GetAudioDevice(); Audio.IsValid())
    {
        Audio->SetTransientPrimaryVolume(MasterVolume);
    }
}

void AVaultPlayerController::ShowVaultFeedback(const FText& Message)
{
    if (IsLocalController())
    {
        ClientFeedback_Implementation(Message);
    }
    else if (HasAuthority())
    {
        ClientFeedback(Message);
    }
}

void AVaultPlayerController::CycleCheckpointSlot()
{
    if (IsLocalController())
    {
        if (UVaultSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UVaultSaveSubsystem>())
        {
            Saves->CycleSlot();
            ShowVaultFeedback(FText::Format(LOCTEXT("SlotChanged", "当前槽位：{0}"), SlotLabel(Saves->GetSlotIndex())));
        }
    }
}

void AVaultPlayerController::OpenPanel(EVaultMenuPanel Panel)
{
    if (AVaultHUD* HUD = GetHUD<AVaultHUD>())
    {
        HUD->TogglePanel(Panel);
    }
}

bool AVaultPlayerController::BlocksGameplayInput() const
{
    const AVaultHUD* HUD = GetHUD<AVaultHUD>();
    return HUD && HUD->IsMenuOpen();
}

void AVaultPlayerController::UseInventoryIndex(int32 Index)
{
    if (const FName ItemId = GetItemAt(Index); !ItemId.IsNone())
    {
        ServerChangeItem(ItemId, false);
    }
}

FName AVaultPlayerController::GetItemAt(int32 Index) const
{
    const AVaultPlayerState* State = GetPlayerState<AVaultPlayerState>();
    if (State && State->GetInventory().IsValidIndex(Index))
    {
        return State->GetInventory()[Index].ItemId;
    }
    return NAME_None;
}

void AVaultPlayerController::HostVault()
{
    if (IsLocalController() && GetNetMode() == NM_Standalone)
    {
        UGameplayStatics::OpenLevel(this, FName(LevelPackage), true, TEXT("listen"));
    }
}

void AVaultPlayerController::JoinVault(const FString& Address)
{
    if (!IsLocalController() || Address.IsEmpty() || Address.Len() > 64)
    {
        return;
    }
    for (TCHAR Ch : Address)
    {
        if (!FChar::IsDigit(Ch) && Ch != TEXT('.') && Ch != TEXT(':'))
        {
            ClientFeedback(LOCTEXT("InvalidAddress", "请输入 IPv4 地址，可在地址后加冒号和端口号。"));
            return;
        }
    }
    ClientTravel(Address, TRAVEL_Absolute);
}

void AVaultPlayerController::VaultBenchmark(int32 Markers)
{
    if (IsLocalController())
    {
        GetWorld()->GetSubsystem<UVaultPerformance>()->RunComparison(Markers > 0 ? Markers : 64, 60);
    }
}

void AVaultPlayerController::Refresh()
{
    BindHUDSources();
    RefreshHUD();
    if (bOpenFrontPageOnStart)
    {
        if (AVaultHUD* HUD = ObservedHUD.Get())
        {
            bOpenFrontPageOnStart = false;
            HUD->ShowPanel(EVaultMenuPanel::FrontPage);
        }
    }
#if !UE_BUILD_SHIPPING
    SampleNetworkSmoke();
#endif
}

void AVaultPlayerController::BindHUDSources()
{
    AVaultHUD* HUD = GetHUD<AVaultHUD>();
    if (ObservedHUD.Get() != HUD)
    {
        if (AVaultHUD* Previous = ObservedHUD.Get()) { Previous->OnCommand.RemoveAll(this); }
        ObservedHUD = HUD;
        if (HUD) { HUD->OnCommand.AddUObject(this, &AVaultPlayerController::OnMenuCommand); }
    }
    AVaultGameState* GameState = GetWorld()->GetGameState<AVaultGameState>();
    if (ObservedGameState.Get() != GameState)
    {
        if (AVaultGameState* Previous = ObservedGameState.Get()) { Previous->OnRunChanged.RemoveDynamic(this, &AVaultPlayerController::RefreshHUD); }
        ObservedGameState = GameState;
        if (GameState) { GameState->OnRunChanged.AddUniqueDynamic(this, &AVaultPlayerController::RefreshHUD); }
    }
    AVaultPlayerState* Progress = GetPlayerState<AVaultPlayerState>();
    if (ObservedPlayerState.Get() != Progress)
    {
        if (AVaultPlayerState* Previous = ObservedPlayerState.Get()) { Previous->OnProgressChanged.RemoveDynamic(this, &AVaultPlayerController::RefreshHUD); }
        ObservedPlayerState = Progress;
        if (Progress) { Progress->OnProgressChanged.AddUniqueDynamic(this, &AVaultPlayerController::RefreshHUD); }
    }
    const auto* Explorer = GetPawn<AVaultCharacter>();
    UVaultCombatComponent* Combat = Explorer ? Explorer->GetCombat() : nullptr;
    if (ObservedCombat.Get() != Combat)
    {
        if (UVaultCombatComponent* Previous = ObservedCombat.Get())
        {
            Previous->OnVitalsChanged.RemoveDynamic(this, &AVaultPlayerController::RefreshHUD);
            Previous->OnActionRejected.RemoveDynamic(this, &AVaultPlayerController::HandleActionRejected);
        }
        ObservedCombat = Combat;
        if (Combat)
        {
            Combat->OnVitalsChanged.AddUniqueDynamic(this, &AVaultPlayerController::RefreshHUD);
            Combat->OnActionRejected.AddUniqueDynamic(this, &AVaultPlayerController::HandleActionRejected);
        }
    }
}

void AVaultPlayerController::RefreshHUD()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(RuneVault_UpdateHUD);
    AVaultHUD* HUD = ObservedHUD.Get();
    if (!HUD)
    {
        return;
    }

    FVaultHUDSnapshot View;
    View.MaxFloor = AVaultGameMode::FloorCount;
    if (const APawn* Explorer = GetPawn())
    {
        View.PawnInstanceId = Explorer->GetUniqueID();
    }
    View.SensitivityPercent = FMath::RoundToInt(LookSensitivity * 100.f);
    View.VolumePercent = FMath::RoundToInt(MasterVolume * 100.f);
    if (const UVaultSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UVaultSaveSubsystem>())
    {
        View.SaveSlot = Saves->GetSlotIndex();
    }
    if (const UVaultCombatComponent* Combat = ObservedCombat.Get())
    {
        View.Health = Combat->GetHealth();
        View.MaxHealth = Combat->GetMaxHealth();
        View.Mana = Combat->GetMana();
        View.MaxMana = Combat->GetMaxMana();
        View.Stamina = Combat->GetStamina();
        View.MaxStamina = Combat->GetMaxStamina();
        struct FSkillRow { EVaultAction Action; const TCHAR* Key; FText Name; };
        FSkillRow Skills[] = {
            {EVaultAction::Bolt, TEXT("Q"), LOCTEXT("Bolt", "符文弹")},
            {EVaultAction::Dash, TEXT("E"), LOCTEXT("Dash", "相位冲刺")},
            {EVaultAction::Heal, TEXT("R"), LOCTEXT("Heal", "治疗术")},
            {EVaultAction::Guard, TEXT("F"), LOCTEXT("Guard", "格挡")}
        };
        if (bSwapSpells)
        {
            Swap(Skills[0].Action, Skills[2].Action);
            Swap(Skills[0].Name, Skills[2].Name);
        }
        for (const FSkillRow& Row : Skills)
        {
            FVaultHUDSkill& Skill = View.Skills.AddDefaulted_GetRef();
            Skill.Key = FText::FromString(Row.Key);
            Skill.Label = Row.Name;
            Skill.CooldownRemaining = Combat->GetCooldownRemaining(Row.Action);
            Skill.CooldownDuration = Combat->GetCooldownDuration(Row.Action);
        }
    }

    if (const AVaultGameState* Game = ObservedGameState.Get())
    {
        const FVaultRunStatus Status = Game->GetRunStatus();
        View.Floor = Status.Floor;
        View.EnemiesRemaining = Status.EnemiesRemaining;
        View.TeamScore = Status.TeamScore;
        View.bHasKey = Status.bHasKey;
        View.bExitOpen = Status.bExitOpen;
        View.bRunWon = Status.bWon;
        View.bRunFailed = Status.bFailed;
        View.bCanManageRun = HasAuthority() && IsLocalController();
        View.bCanLoadCheckpoint = View.bCanManageRun && Game->PlayerArray.Num() == 1;
        if (Status.bWon) { View.Objective = LOCTEXT("Won", "地牢清理完毕，两层均已通关。"); }
        else if (Status.bFailed) { View.Objective = LOCTEXT("Failed", "队伍阵亡。"); }
        else if (!Status.bHasKey) { View.Objective = LOCTEXT("Key", "拾取琥珀符文钥匙，开启内部门。"); }
        else if (Status.EnemiesRemaining > 0) { View.Objective = LOCTEXT("Defeat", "击败哨兵和地牢守卫。"); }
        else { View.Objective = LOCTEXT("Exit", "出口已解锁，进入标记的传送门。"); }
    }

    if (const AVaultPlayerState* PlayerProgress = ObservedPlayerState.Get())
    {
        const FVaultProgress Progress = PlayerProgress->GetProgress();
        View.Profession = FText::FromString(Progress.Profession == 1 ? TEXT("守卫") :
            Progress.Profession == 2 ? TEXT("术士") : TEXT("探索者"));
        View.Gold = Progress.Gold;
        View.Level = Progress.Level;
        View.Experience = Progress.Experience;
        View.AvailablePoints = Progress.AttributePoints;
        View.Strength = Progress.Strength;
        View.Vitality = Progress.Vitality;
        View.Defense = Progress.Defense;
        const UVaultCatalog* Catalog = GetGameInstance()->GetSubsystem<UVaultCatalog>();
        for (const FVaultItemStack& Stack : Progress.Inventory)
        {
            const FVaultItemRow* Row = Catalog ? Catalog->FindItem(Stack.ItemId) : nullptr;
            FVaultHUDItem& Item = View.Items.AddDefaulted_GetRef();
            Item.Label = Row ? Row->Label : FText::FromName(Stack.ItemId);
            Item.Detail = Row ? Row->Detail : FText::GetEmpty();
            Item.Quantity = Stack.Quantity;
            Item.bEquipped = Stack.ItemId == Progress.Weapon || Stack.ItemId == Progress.Armor;
            Item.bCanUse = Row && Row->Category == EVaultItemCategory::Consumable;
            Item.bCanEquip = Row && (Row->Category == EVaultItemCategory::Weapon || Row->Category == EVaultItemCategory::Armor);
            if (Row)
            {
                switch (Row->Category)
                {
                case EVaultItemCategory::Consumable: Item.CategoryColor = FLinearColor(0.32f, 0.83f, 0.58f); break;
                case EVaultItemCategory::Weapon: Item.CategoryColor = FLinearColor(0.95f, 0.70f, 0.33f); break;
                case EVaultItemCategory::Armor: Item.CategoryColor = FLinearColor(0.36f, 0.68f, 0.95f); break;
                case EVaultItemCategory::Material: Item.CategoryColor = FLinearColor(0.69f, 0.55f, 0.87f); break;
                }
            }
            View.Relics += Stack.ItemId == TEXT("Relic") ? Stack.Quantity : 0;
        }
        View.RelicsRequired = View.MaxFloor;
        if (HUD->IsMenuOpen())
        {
            const uint8 Discovered = PlayerProgress->GetDiscoveredRooms();
            const auto Mark = [&View](FVector Position, FText Label, FLinearColor Color)
            {
                FVaultHUDMapMarker& Marker = View.MapMarkers.AddDefaulted_GetRef();
                Marker.Position = FVector2D(FMath::Clamp((Position.X + 1150.0) / 2300.0, 0.0, 1.0),
                    FMath::Clamp(1.0 - (Position.Y + 740.0) / 1480.0, 0.0, 1.0));
                Marker.Label = MoveTemp(Label);
                Marker.Color = Color;
            };
            if (Discovered & 1) { Mark(FVector(-825, -450, 0), LOCTEXT("EntryRoom", "入口"), FLinearColor::Gray); }
            if (Discovered & 2) { Mark(FVector(-15, -450, 0), LOCTEXT("HallRoom", "大厅"), FLinearColor::Gray); }
            if (Discovered & 4) { Mark(FVector(875, -450, 0), LOCTEXT("VaultRoom", "守卫"), FLinearColor::Gray); }
            if (View.bExitOpen) { Mark(FVector(1040, 0, 0), LOCTEXT("Portal", "出口"), FLinearColor::Green); }
            if (const APawn* Explorer = GetPawn()) { Mark(Explorer->GetActorLocation(), LOCTEXT("You", "你"), FLinearColor(0.10f, 0.84f, 0.82f)); }
        }
    }

    if (GetWorld()->GetRealTimeSeconds() < FeedbackUntil)
    {
        View.Status = Feedback;
        View.DefeatFeedback = Feedback;
    }
    else if (ObservedCombat.IsValid())
    {
        const UVaultCombatComponent* Combat = ObservedCombat.Get();
        if (!Combat->IsAlive()) { View.Status = LOCTEXT("Down", "已倒下"); }
        else if (Combat->IsStaggered()) { View.Status = LOCTEXT("Staggered", "硬直中"); }
        else if (Combat->IsBurning()) { View.Status = LOCTEXT("Burning", "灼烧中"); }
        else if (Combat->IsGuarding()) { View.Status = LOCTEXT("Guarding", "格挡中"); }
        else if (Combat->GetComboStep() > 0)
        {
            View.Status = FText::Format(LOCTEXT("Chain", "连击 {0}/3"), Combat->GetComboStep());
        }
    }
    HUD->SetSnapshot(View);
}

void AVaultPlayerController::OnMenuCommand(EVaultMenuCommand Command, int32 Index)
{
    switch (Command)
    {
    case EVaultMenuCommand::UseItem: UseInventoryIndex(Index); break;
    case EVaultMenuCommand::EquipItem:
        if (const FName ItemId = GetItemAt(Index); !ItemId.IsNone()) { ServerChangeItem(ItemId, true); }
        break;
    case EVaultMenuCommand::AllocateVitality: ServerAllocate(EVaultAttribute::Vitality); break;
    case EVaultMenuCommand::AllocateStrength: ServerAllocate(EVaultAttribute::Strength); break;
    case EVaultMenuCommand::AllocateDefense: ServerAllocate(EVaultAttribute::Defense); break;
    case EVaultMenuCommand::Save: QuickCheckpoint(false); break;
    case EVaultMenuCommand::Load: QuickCheckpoint(true); break;
    case EVaultMenuCommand::Restart: ServerRequestRun(2); break;
    case EVaultMenuCommand::SetSensitivity:
        LookSensitivity = FMath::Clamp(Index / 100.f, 0.35f, 2.f);
        GConfig->SetFloat(SettingsSection, TEXT("LookSensitivity"), LookSensitivity, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
        RefreshHUD();
        break;
    case EVaultMenuCommand::ChooseProfession: ServerChooseProfession(Index); break;
    case EVaultMenuCommand::SwapSpells:
        bSwapSpells = !bSwapSpells;
        GConfig->SetBool(SettingsSection, TEXT("SwapSpells"), bSwapSpells, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
        RefreshHUD();
        break;
    case EVaultMenuCommand::SetVolume:
        if (const float Volume = FMath::Clamp(Index / 100.f, 0.f, 1.f); !FMath::IsNearlyEqual(Volume, MasterVolume))
        {
            MasterVolume = Volume;
            ApplyMasterVolume();
            GConfig->SetFloat(SettingsSection, TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
            RefreshHUD();
        }
        break;
    case EVaultMenuCommand::CycleSaveSlot: CycleCheckpointSlot(); break;
    case EVaultMenuCommand::Exit:
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        break;
    }
}

void AVaultPlayerController::ServerChangeItem_Implementation(FName ItemId, bool bEquip)
{
    AVaultPlayerState* Progress = GetPlayerState<AVaultPlayerState>();
    AVaultCharacter* Explorer = GetPawn<AVaultCharacter>();
    if (!Progress || !Explorer || !Explorer->GetCombat()->IsAlive())
    {
        return;
    }
    const bool bChanged = bEquip ? Progress->Equip(ItemId) : Progress->UseItem(ItemId, *Explorer->GetCombat());
    if (bChanged && bEquip)
    {
        Progress->ApplyBuild(*Explorer->GetCombat());
    }
    ClientFeedback(bChanged ? LOCTEXT("ItemAccepted", "物品栏已更新。") : LOCTEXT("ItemRejected", "现在无法使用或装备此物品。"));
}

void AVaultPlayerController::ServerChooseProfession_Implementation(int32 Index)
{
    auto* RunPlayer = GetPlayerState<AVaultPlayerState>();
    auto* Explorer = GetPawn<AVaultCharacter>();
    if (RunPlayer && Explorer && Explorer->GetCombat()->IsAlive() && Explorer->GetActorLocation().X < -600 &&
        Index >= 0 && Index <= 2 && RunPlayer->ChooseProfession(static_cast<uint8>(Index)))
    {
        RunPlayer->ApplyBuild(*Explorer->GetCombat());
        ClientFeedback(FText::FromString(TEXT("职业已切换。")));
    }
    else ClientFeedback(FText::FromString(TEXT("请在获得经验前回到起始区域选择职业。")));
}

void AVaultPlayerController::ServerAllocate_Implementation(EVaultAttribute Attribute)
{
    AVaultPlayerState* Progress = GetPlayerState<AVaultPlayerState>();
    AVaultCharacter* Explorer = GetPawn<AVaultCharacter>();
    if (Progress && Explorer && Explorer->GetCombat()->IsAlive() && Progress->AllocatePoint(Attribute))
    {
        Progress->ApplyBuild(*Explorer->GetCombat());
        ClientFeedback(LOCTEXT("PointSpent", "已分配属性点。"));
    }
}

void AVaultPlayerController::ServerRequestRun_Implementation(uint8 Operation)
{
    AVaultGameMode* Mode = GetWorld()->GetAuthGameMode<AVaultGameMode>();
    if (!Mode)
    {
        return;
    }

    switch (Operation)
    {
    case 0:
        if (const UVaultSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UVaultSaveSubsystem>();
            Saves && Saves->GetSlotIndex() == UVaultSaveSubsystem::AutoSlot)
        {
            ClientFeedback(LOCTEXT("AutoReadOnly", "自动存档槽为只读。按 F6 切换到手动槽。"));
            break;
        }
        ClientFeedback(Mode->SaveCheckpoint(*this) ? LOCTEXT("Saved", "检查点已保存。") :
            LOCTEXT("SaveFailed", "保存检查点需要单人探索且角色存活。"));
        break;
    case 1:
        ClientFeedback(Mode->LoadCheckpoint(*this) ? LOCTEXT("Loaded", "已读取检查点。") :
            LOCTEXT("LoadFailed", "没有可读取的检查点。"));
        break;
    case 2:
        ClientFeedback(Mode->RestartRun(*this) ? LOCTEXT("Restarted", "已重新开始探索。") :
            LOCTEXT("HostOnly", "只有房主可以重新开始。"));
        break;
    default: break;
    }
}

void AVaultPlayerController::ClientFeedback_Implementation(const FText& Message)
{
    Feedback = Message;
    FeedbackUntil = GetWorld()->GetRealTimeSeconds() + 4.0;
    RefreshHUD();
}

void AVaultPlayerController::HandleActionRejected(EVaultAction Action, EVaultActionFailure Reason)
{
    FText Message;
    switch (Reason)
    {
    case EVaultActionFailure::Unavailable: Message = LOCTEXT("SkillUnavailable", "当前无法施放技能"); break;
    case EVaultActionFailure::Defeated: Message = LOCTEXT("SkillDefeated", "角色已倒下"); break;
    case EVaultActionFailure::Staggered: Message = LOCTEXT("SkillStaggered", "硬直中，暂无法施放"); break;
    case EVaultActionFailure::Cooldown: Message = LOCTEXT("SkillCooldown", "技能正在冷却"); break;
    case EVaultActionFailure::InsufficientMana: Message = LOCTEXT("SkillMana", "法力不足"); break;
    case EVaultActionFailure::InsufficientStamina: Message = LOCTEXT("SkillStamina", "耐力不足"); break;
    case EVaultActionFailure::Interrupted: Message = LOCTEXT("SkillInterrupted", "技能已被打断"); break;
    default: return;
    }
    ShowVaultFeedback(Message);
}

#if !UE_BUILD_SHIPPING
void AVaultPlayerController::SampleNetworkSmoke()
{
    if (GetNetMode() != NM_Client || !FParse::Param(FCommandLine::Get(), TEXT("VaultNetworkClient")))
    {
        return;
    }

    UVaultCombatComponent* Combat = ObservedCombat.Get();
    AVaultGameState* State = ObservedGameState.Get();
    const AVaultPlayerState* Progress = ObservedPlayerState.Get();
    if (!Combat || !State || !Progress || !Combat->IsAlive())
    {
        return;
    }

    if (!bRequestedSmokeAction && Combat->UseAction(EVaultAction::Bolt))
    {
        bRequestedSmokeAction = true;
    }
    if (bRequestedSmokeAction && State->GetTeamScore() >= 41 && Progress->GetGold() >= 7 && Combat->GetMana() < Combat->GetMaxMana())
    {
        if (FParse::Param(FCommandLine::Get(), TEXT("VaultCheckPrivacy")))
        {
            if (State->PlayerArray.Num() != 2) return;
            for (const auto& Other : State->PlayerArray)
            {
                const auto* Peer = Cast<AVaultPlayerState>(Other);
                if (!Peer || Peer == Progress) continue;
                if (Peer->GetGold() != 0 || !Peer->GetInventory().IsEmpty())
                {
                    UE_LOG(LogTemp, Error, TEXT("Vault privacy FAIL: remote inventory visible"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("Vault privacy PASS: own gold=%d, remote inventory empty"), Progress->GetGold());
            }
        }
        ServerConfirmNetSmoke();
        UE_LOG(LogTemp, Display, TEXT("VaultNetworkClient PASS: authoritative action, shared state, owner inventory."));
        GetWorldTimerManager().ClearTimer(HudTimer);
        FTimerHandle ExitTimer;
        GetWorldTimerManager().SetTimer(ExitTimer, FTimerDelegate::CreateLambda([]()
        {
            FPlatformMisc::RequestExitWithStatus(false, 0);
        }), 1.0f, false);
    }
}
#endif

void AVaultPlayerController::ServerConfirmNetSmoke_Implementation()
{
#if !UE_BUILD_SHIPPING
    if (AVaultGameMode* Mode = GetWorld()->GetAuthGameMode<AVaultGameMode>())
    {
        Mode->ConfirmNetworkSmoke(*this);
    }
#endif
}

#undef LOCTEXT_NAMESPACE
