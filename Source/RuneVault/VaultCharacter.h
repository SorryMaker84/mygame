#pragma once

#include "AbilitySystemInterface.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "VaultCombatComponent.h"
#include "InputTriggers.h"
#include "VaultCharacter.generated.h"

UCLASS(meta=(DisplayName="Vault | 首次按下"))
class RUNEVAULT_API UVaultPressTrigger : public UInputTrigger
{
    GENERATED_BODY()
protected:
    virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput,
        FInputActionValue ModifiedValue, float DeltaTime) override
    {
        return IsActuated(ModifiedValue) && !IsActuated(LastValue) ? ETriggerState::Triggered : ETriggerState::None;
    }
};

class AVaultPlayerState;
class UCameraComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
class UStaticMeshComponent;
class UVaultAnimMotionComponent;
struct FInputActionValue;

UENUM()
enum class EVaultControl : uint8
{
    Forward, Right, Look, GamepadLook, Zoom, Jump, Sprint, Melee, Heavy, Bolt, Dash, Heal, Guard,
    Inventory, Character, Map, Settings, UseFirst, UseSecond, UseThird, UseFourth, Crouch, Interact, QuickSave, NextSlot, QuickLoad
};

UCLASS()
class AVaultCharacter : public ACharacter, public IAbilitySystemInterface
{
    GENERATED_BODY()

public:
    explicit AVaultCharacter(const FObjectInitializer& Initializer);
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual void PawnClientRestart() override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void OnRep_PlayerState() override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInput) override;

    UFUNCTION(BlueprintPure, Category = "Vault")
    UVaultCombatComponent* GetCombat() const { return Combat; }

    AVaultPlayerState* GetVaultPlayerState() const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UFUNCTION(BlueprintNativeEvent, Category = "Vault")
    void BP_OnVaultVitalsChanged();

    UFUNCTION(BlueprintImplementableEvent, Category = "Vault")
    void BP_OnLowHealth(float Fraction);

private:
    UFUNCTION(Server, Reliable)
    void ServerInteract();

    void BuildInput();
    void RemoveInput();
    void InputTriggered(const FInputActionValue& Value, EVaultControl Control);
    void InputCompleted(const FInputActionValue& Value, EVaultControl Control);
    void InitializeCombat();

    UFUNCTION()
    void OnVitalsChanged();

    UFUNCTION()
    void OnActionPerformed(EVaultAction Action);

    UFUNCTION()
    void OnDefeated(AActor* Source);

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UVaultCombatComponent> Combat;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UVaultAnimMotionComponent> Motion;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpringArmComponent> Arm;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Fallback;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> Mapping;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> MenuMapping;

    UPROPERTY(Transient)
    TMap<EVaultControl, TObjectPtr<const UInputAction>> Actions;

    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> MappedSubsystem;
    bool bLowHealth = false;
    float LastObservedHealth = -1.f;
};
