#include "VaultPlayerState.h"

#include "Engine/GameInstance.h"
#include "Net/UnrealNetwork.h"
#include "VaultCombatComponent.h"

namespace
{
void RefreshEquipmentIds(FVaultItemStack& Stack, const FVaultItemRow& Item, TSet<FGuid>& Seen)
{
    const bool bEquipment = Item.Category == EVaultItemCategory::Weapon || Item.Category == EVaultItemCategory::Armor;
    Stack.EquipmentIds.SetNum(bEquipment ? Stack.Quantity : 0);
    for (FGuid& Id : Stack.EquipmentIds)
    {
        if (!Id.IsValid() || Seen.Contains(Id)) Id = FGuid::NewGuid();
        Seen.Add(Id);
    }
}
}

AVaultPlayerState::AVaultPlayerState()
{
    SetNetUpdateFrequency(10.f);
}

void AVaultPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AVaultPlayerState, Progress, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AVaultPlayerState, DiscoveredRooms, COND_OwnerOnly);
}

void AVaultPlayerState::InitializeRun()
{
    if (HasAuthority())
    {
        Progress = FVaultProgress{};
        DiscoveredRooms = 0;
        AddItem(TEXT("Tonic"), 2);
    }
}

bool AVaultPlayerState::ChooseProfession(uint8 Choice)
{
    if (!HasAuthority() || Choice > 2 || Progress.Level != 1 || Progress.Experience != 0) return false;
    Progress.Profession = Choice;
    Changed();
    return true;
}

void AVaultPlayerState::RecordRoom(int32 Room)
{
    if (HasAuthority() && Room >= 0 && Room < 3)
    {
        const uint8 Mask = static_cast<uint8>(1 << Room);
        if (!(DiscoveredRooms & Mask))
        {
            DiscoveredRooms |= Mask;
            Changed();
        }
    }
}

void AVaultPlayerState::ResetMap()
{
    if (HasAuthority())
    {
        DiscoveredRooms = 0;
        Changed();
    }
}

const FVaultItemRow* AVaultPlayerState::FindItem(FName ItemId) const
{
    const UGameInstance* Instance = GetGameInstance();
    const UVaultCatalog* Catalog = Instance ? Instance->GetSubsystem<UVaultCatalog>() : nullptr;
    return Catalog ? Catalog->FindItem(ItemId) : nullptr;
}

int32 AVaultPlayerState::FindStack(FName ItemId) const
{
    return Progress.Inventory.IndexOfByPredicate([ItemId](const FVaultItemStack& Stack)
    {
        return Stack.ItemId == ItemId;
    });
}

bool AVaultPlayerState::AddItem(FName ItemId, int32 Quantity)
{
    if (!HasAuthority() || Quantity <= 0 || !FindItem(ItemId))
    {
        return false;
    }
    const int32 Index = FindStack(ItemId);
    if (Index == INDEX_NONE)
    {
        FVaultItemStack& Stack = Progress.Inventory.AddDefaulted_GetRef();
        Stack.ItemId = ItemId;
        Stack.Quantity = FMath::Min(Quantity, 99);
    }
    else
    {
        Progress.Inventory[Index].Quantity = FMath::Min(99, Progress.Inventory[Index].Quantity + FMath::Min(Quantity, 99));
    }
    TSet<FGuid> Seen;
    RefreshEquipmentIds(Progress.Inventory[FindStack(ItemId)], *FindItem(ItemId), Seen);
    Changed();
    return true;
}

void AVaultPlayerState::AddGold(int32 Amount)
{
    if (HasAuthority() && Amount > 0)
    {
        Progress.Gold = FMath::Min(99999, Progress.Gold + FMath::Min(Amount, 99999));
        Changed();
    }
}

void AVaultPlayerState::AwardExperience(int32 Amount)
{
    if (!HasAuthority() || Amount <= 0 || Progress.Level >= 20)
    {
        return;
    }
    Progress.Experience += FMath::Min(Amount, 10000);
    while (Progress.Level < 20 && Progress.Experience >= Progress.Level * 60)
    {
        Progress.Experience -= Progress.Level * 60;
        ++Progress.Level;
        ++Progress.AttributePoints;
    }
    Changed();
}

bool AVaultPlayerState::Equip(FName ItemId)
{
    if (!HasAuthority() || FindStack(ItemId) == INDEX_NONE)
    {
        return false;
    }
    const FVaultItemRow* Item = FindItem(ItemId);
    if (!Item)
    {
        return false;
    }
    if (Item->Category == EVaultItemCategory::Weapon)
    {
        Progress.Weapon = Progress.Weapon == ItemId ? NAME_None : ItemId;
    }
    else if (Item->Category == EVaultItemCategory::Armor)
    {
        Progress.Armor = Progress.Armor == ItemId ? NAME_None : ItemId;
    }
    else
    {
        return false;
    }
    Changed();
    return true;
}

bool AVaultPlayerState::UseItem(FName ItemId, UVaultCombatComponent& Combat)
{
    if (!HasAuthority() || !Combat.IsAlive() || Combat.GetHealth() >= Combat.GetMaxHealth())
    {
        return false;
    }
    const int32 Index = FindStack(ItemId);
    const FVaultItemRow* Item = FindItem(ItemId);
    if (Index == INDEX_NONE || !Item || Item->Category != EVaultItemCategory::Consumable || Item->Heal <= 0.f)
    {
        return false;
    }
    Combat.RestoreVitals(FMath::Min(Combat.GetHealth() + Item->Heal, Combat.GetMaxHealth()), Combat.GetMana(), Combat.GetStamina());
    if (--Progress.Inventory[Index].Quantity == 0)
    {
        Progress.Inventory.RemoveAt(Index);
    }
    Changed();
    return true;
}

bool AVaultPlayerState::AllocatePoint(EVaultAttribute Attribute)
{
    if (!HasAuthority() || Progress.AttributePoints <= 0)
    {
        return false;
    }
    switch (Attribute)
    {
    case EVaultAttribute::Vitality: ++Progress.Vitality; break;
    case EVaultAttribute::Strength: ++Progress.Strength; break;
    case EVaultAttribute::Defense: ++Progress.Defense; break;
    default: return false;
    }
    --Progress.AttributePoints;
    Changed();
    return true;
}

void AVaultPlayerState::ApplyBuild(UVaultCombatComponent& Combat) const
{
    const FVaultItemRow* Weapon = FindItem(Progress.Weapon);
    const FVaultItemRow* Armor = FindItem(Progress.Armor);
    const float ProfessionPower = Progress.Profession == 2 ? 1.20f : Progress.Profession == 1 ? 0.90f : 1.f;
    const float ProfessionDamage = Progress.Profession == 2 ? 1.12f : Progress.Profession == 1 ? 0.82f : 1.f;
    const float Power = ProfessionPower + 0.06f * Progress.Strength + (Weapon ? Weapon->Power : 0.f);
    const float Incoming = FMath::Max(0.35f, ProfessionDamage - (0.04f * Progress.Defense + (Armor ? Armor->Defense : 0.f)));
    const float DesiredMax = 100.f + 12.f * Progress.Vitality;
    const float PreviousMax = Combat.GetMaxHealth();
    const float PreviousHealth = Combat.GetHealth();
    Combat.SetEquipmentModifiers(Power, Incoming);
    if (!FMath::IsNearlyEqual(DesiredMax, PreviousMax))
    {
        Combat.SetMaximumHealth(DesiredMax);
        Combat.RestoreVitals(FMath::Clamp(PreviousHealth + DesiredMax - PreviousMax, 0.f, DesiredMax),
            Combat.GetMana(), Combat.GetStamina());
    }
}

void AVaultPlayerState::RestoreProgress(const FVaultProgress& Saved)
{
    if (!HasAuthority())
    {
        return;
    }
    Progress = Saved;
    if (Progress.Profession > 2) Progress.Profession = 0;
    Progress.Gold = FMath::Clamp(Progress.Gold, 0, 99999);
    Progress.Level = FMath::Clamp(Progress.Level, 1, 20);
    Progress.Experience = FMath::Clamp(Progress.Experience, 0, 20000);
    Progress.AttributePoints = FMath::Clamp(Progress.AttributePoints, 0, 19);
    Progress.Vitality = FMath::Clamp(Progress.Vitality, 0, 19);
    Progress.Strength = FMath::Clamp(Progress.Strength, 0, 19);
    Progress.Defense = FMath::Clamp(Progress.Defense, 0, 19);

    TSet<FName> Unique;
    for (FVaultItemStack& Stack : Progress.Inventory)
    {
        Stack.Quantity = FMath::Clamp(Stack.Quantity, 0, 99);
    }
    Progress.Inventory.RemoveAll([this, &Unique](const FVaultItemStack& Stack)
    {
        if (Stack.Quantity == 0 || !FindItem(Stack.ItemId) || Unique.Contains(Stack.ItemId))
        {
            return true;
        }
        Unique.Add(Stack.ItemId);
        return false;
    });

    TSet<FGuid> Seen;
    for (FVaultItemStack& Stack : Progress.Inventory)
    {
        RefreshEquipmentIds(Stack, *FindItem(Stack.ItemId), Seen);
    }
    const FVaultItemRow* Weapon = FindItem(Progress.Weapon);
    if (!Unique.Contains(Progress.Weapon) || !Weapon || Weapon->Category != EVaultItemCategory::Weapon)
    {
        Progress.Weapon = NAME_None;
    }
    const FVaultItemRow* Armor = FindItem(Progress.Armor);
    if (!Unique.Contains(Progress.Armor) || !Armor || Armor->Category != EVaultItemCategory::Armor)
    {
        Progress.Armor = NAME_None;
    }
    Changed();
}

void AVaultPlayerState::Changed()
{
    ForceNetUpdate();
    OnProgressChanged.Broadcast();
}

void AVaultPlayerState::OnRep_Progress()
{
    OnProgressChanged.Broadcast();
}
