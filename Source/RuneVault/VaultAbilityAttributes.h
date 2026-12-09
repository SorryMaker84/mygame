#pragma once

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "VaultAbilityAttributes.generated.h"

#define VAULT_ATTRIBUTE_ACCESSORS(Property) \
    GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UVaultAbilityAttributes, Property) \
    GAMEPLAYATTRIBUTE_VALUE_GETTER(Property) \
    GAMEPLAYATTRIBUTE_VALUE_INITTER(Property)

UCLASS()
class RUNEVAULT_API UVaultAbilityAttributes : public UAttributeSet
{
    GENERATED_BODY()

public:
    UVaultAbilityAttributes();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
    virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

    UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Health, Category="Vault|Attributes")
    FGameplayAttributeData Health;
    VAULT_ATTRIBUTE_ACCESSORS(Health)

    UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MaxHealth, Category="Vault|Attributes")
    FGameplayAttributeData MaxHealth;
    VAULT_ATTRIBUTE_ACCESSORS(MaxHealth)

    UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Mana, Category="Vault|Attributes")
    FGameplayAttributeData Mana;
    VAULT_ATTRIBUTE_ACCESSORS(Mana)

    UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MaxMana, Category="Vault|Attributes")
    FGameplayAttributeData MaxMana;
    VAULT_ATTRIBUTE_ACCESSORS(MaxMana)

    UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Stamina, Category="Vault|Attributes")
    FGameplayAttributeData Stamina;
    VAULT_ATTRIBUTE_ACCESSORS(Stamina)

    UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MaxStamina, Category="Vault|Attributes")
    FGameplayAttributeData MaxStamina;
    VAULT_ATTRIBUTE_ACCESSORS(MaxStamina)

    UPROPERTY(BlueprintReadOnly, Category="Vault|Attributes")
    FGameplayAttributeData DamagePower;
    VAULT_ATTRIBUTE_ACCESSORS(DamagePower)

    UPROPERTY(BlueprintReadOnly, Category="Vault|Attributes")
    FGameplayAttributeData DamageReceived;
    VAULT_ATTRIBUTE_ACCESSORS(DamageReceived)

private:
    void ClampVital(const FGameplayAttribute& Attribute, float& NewValue) const;

    UFUNCTION()
    void OnRep_Health(const FGameplayAttributeData& Previous);
    UFUNCTION()
    void OnRep_MaxHealth(const FGameplayAttributeData& Previous);
    UFUNCTION()
    void OnRep_Mana(const FGameplayAttributeData& Previous);
    UFUNCTION()
    void OnRep_MaxMana(const FGameplayAttributeData& Previous);
    UFUNCTION()
    void OnRep_Stamina(const FGameplayAttributeData& Previous);
    UFUNCTION()
    void OnRep_MaxStamina(const FGameplayAttributeData& Previous);
};

#undef VAULT_ATTRIBUTE_ACCESSORS
