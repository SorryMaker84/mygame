#include "VaultAbilityAttributes.h"

#include "Net/UnrealNetwork.h"

UVaultAbilityAttributes::UVaultAbilityAttributes()
{
    InitMaxHealth(100.0f);
    InitHealth(GetMaxHealth());
    InitMaxMana(100.0f);
    InitMana(GetMaxMana());
    InitMaxStamina(100.0f);
    InitStamina(GetMaxStamina());
    InitDamagePower(1.0f);
    InitDamageReceived(1.0f);
}

void UVaultAbilityAttributes::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION_NOTIFY(UVaultAbilityAttributes, Health, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UVaultAbilityAttributes, MaxHealth, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UVaultAbilityAttributes, Mana, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UVaultAbilityAttributes, MaxMana, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UVaultAbilityAttributes, Stamina, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UVaultAbilityAttributes, MaxStamina, COND_None, REPNOTIFY_Always);
}

void UVaultAbilityAttributes::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
    Super::PreAttributeChange(Attribute, NewValue);
    ClampVital(Attribute, NewValue);
}

void UVaultAbilityAttributes::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
    Super::PreAttributeBaseChange(Attribute, NewValue);
    ClampVital(Attribute, NewValue);
}

void UVaultAbilityAttributes::ClampVital(const FGameplayAttribute& Attribute, float& NewValue) const
{
    if (Attribute == GetHealthAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
    }
    else if (Attribute == GetManaAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxMana());
    }
    else if (Attribute == GetStaminaAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxStamina());
    }
    else if (Attribute == GetMaxHealthAttribute() || Attribute == GetMaxManaAttribute() ||
        Attribute == GetMaxStaminaAttribute())
    {
        NewValue = FMath::Max(1.0f, NewValue);
    }
}

void UVaultAbilityAttributes::OnRep_Health(const FGameplayAttributeData& Previous)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UVaultAbilityAttributes, Health, Previous);
}

void UVaultAbilityAttributes::OnRep_MaxHealth(const FGameplayAttributeData& Previous)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UVaultAbilityAttributes, MaxHealth, Previous);
}

void UVaultAbilityAttributes::OnRep_Mana(const FGameplayAttributeData& Previous)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UVaultAbilityAttributes, Mana, Previous);
}

void UVaultAbilityAttributes::OnRep_MaxMana(const FGameplayAttributeData& Previous)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UVaultAbilityAttributes, MaxMana, Previous);
}

void UVaultAbilityAttributes::OnRep_Stamina(const FGameplayAttributeData& Previous)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UVaultAbilityAttributes, Stamina, Previous);
}

void UVaultAbilityAttributes::OnRep_MaxStamina(const FGameplayAttributeData& Previous)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UVaultAbilityAttributes, MaxStamina, Previous);
}
