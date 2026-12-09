#include "VaultCombatTests.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "VaultAbilityAction.h"
#include "VaultAbilityAttributes.h"
#include "VaultCombatComponent.h"

namespace
{
    void RemoveVaultTestEffect(UVaultCombatComponent& Combat, FGameplayTag Tag)
    {
        FGameplayTagContainer Tags;
        Tags.AddTag(Tag);
        const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Tags);
        Combat.RemoveActiveEffects(Query);
    }
}

bool VaultCombatTests::RunImmediate(UVaultCombatComponent& Combat)
{
    AActor* Owner = Combat.GetOwner();
    UWorld* World = Combat.GetWorld();
    if (!World || !Owner || !Owner->HasAuthority())
    {
        return false;
    }

    bool bPassed = true;
    const auto Verify = [&bPassed](bool bCondition, const TCHAR* Description)
    {
        if (!bCondition)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCombatTest failed: %s"), Description);
            bPassed = false;
        }
    };

    FGameplayTagContainer RejectionTags;
    const FDelegateHandle FailureObserver = Combat.AbilityFailedCallbacks.AddLambda(
        [&RejectionTags](const UGameplayAbility*, const FGameplayTagContainer& Tags)
        {
            RejectionTags = Tags;
        });

    const float SavedHealth = Combat.GetHealth();
    const float SavedMana = Combat.GetMana();
    const float SavedStamina = Combat.GetStamina();
    Combat.RestoreVitals(Combat.GetMaxHealth(), Combat.GetMaxMana(), Combat.GetMaxStamina());

    const float StartingHealth = Combat.GetHealth();
    const float StartingStamina = Combat.GetStamina();
    Verify(Combat.UseAction(EVaultAction::Guard), TEXT("guard can activate"));
    Verify(Combat.IsGuarding(), TEXT("guard tags the owner"));
    Verify(Combat.GetStamina() < StartingStamina, TEXT("guard applies a stamina cost"));
    Verify(Combat.GetCooldownRemaining(EVaultAction::Guard) > 0.0f, TEXT("guard has a live cooldown effect"));
    Combat.ApplyDamage(20.0f);
    Verify(FMath::IsNearlyEqual(Combat.GetHealth(), StartingHealth), TEXT("perfect guard avoids damage"));
    Verify(!Combat.UseAction(EVaultAction::Guard), TEXT("guard cannot reactivate before its cooldown"));
    RemoveVaultTestEffect(Combat, VaultAbilityTags::Guarded);

    Combat.RestoreVitals(StartingHealth, 0.0f, StartingStamina);
    Verify(!Combat.UseAction(EVaultAction::Bolt), TEXT("insufficient mana blocks the bolt"));
    Verify(VaultAbilityTags::DecodeFailure(RejectionTags) == EVaultActionFailure::InsufficientMana,
        TEXT("GAS reports insufficient mana"));
    Combat.RestoreVitals(StartingHealth, Combat.GetMaxMana(), StartingStamina);
    const float FullMana = Combat.GetMana();
    Verify(Combat.UseAction(EVaultAction::Bolt), TEXT("a funded bolt activates"));
    Verify(Combat.GetMana() < FullMana, TEXT("bolt applies the mana cost effect"));
    Verify(!Combat.UseAction(EVaultAction::Bolt), TEXT("bolt cannot bypass its cooldown"));
    const float ManaAfterBolt = Combat.GetMana();
    Verify(Combat.GetCooldownRemaining(EVaultAction::Heal) > 0.0f &&
        Combat.GetCooldownDuration(EVaultAction::Heal) < Combat.GetCooldownDuration(EVaultAction::Bolt),
        TEXT("heal sees the shorter shared spell cooldown"));
    Verify(!Combat.UseAction(EVaultAction::Heal) && FMath::IsNearlyEqual(Combat.GetMana(), ManaAfterBolt) &&
        VaultAbilityTags::DecodeFailure(RejectionTags) == EVaultActionFailure::Cooldown,
        TEXT("shared cooldown rejects heal without charging mana"));
    const FGameplayAbilitySpec* Bolt = Combat.FindAbilitySpecFromClass(UVaultAbilityBolt::StaticClass());
    if (Bolt && Bolt->IsActive())
    {
        Combat.CancelAbilityHandle(Bolt->Handle);
    }
    RemoveVaultTestEffect(Combat, VaultAbilityTags::SharedSpellCooldown);

    Combat.RestoreVitals(StartingHealth * 0.5f, FullMana, StartingStamina);
    const float BeforeHeal = Combat.GetHealth();
    Verify(Combat.UseAction(EVaultAction::Heal), TEXT("heal activates"));
    Verify(Combat.GetHealth() > BeforeHeal && Combat.GetHealth() <= Combat.GetMaxHealth(),
        TEXT("heal raises HP and respects MaxHealth"));

    const auto* Pawn = Cast<APawn>(Owner);
    const FRotator Rotation(0.0, Pawn ? Pawn->GetControlRotation().Yaw : Owner->GetActorRotation().Yaw, 0.0);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ACharacter* Target = World->SpawnActor<ACharacter>(Owner->GetActorLocation() + Rotation.Vector() * 130.0,
        Rotation, Spawn);
    Verify(IsValid(Target), TEXT("combat test can spawn an opposing pawn"));
    if (IsValid(Target))
    {
        // Unpossessed base Characters otherwise stay in MOVE_None and reject LaunchCharacter.
        UCharacterMovementComponent* TargetMovement = Target->GetCharacterMovement();
        TargetMovement->bRunPhysicsWithNoController = true;
        TargetMovement->SetDefaultMovementMode();

        auto* TargetCombat = NewObject<UVaultCombatComponent>(Target);
        TargetCombat->TeamId = Combat.TeamId == 0 ? 1 : 0;
        Target->AddInstanceComponent(TargetCombat);
        TargetCombat->RegisterComponent();
        TargetCombat->Initialize();
        TargetCombat->SetMaximumHealth(2000.0f);
        TargetCombat->SetEquipmentModifiers(1.0f, 0.50f);

        // Establish ordinary Heavy behavior before triggering the combo path.
        const float BeforeHeavy = TargetCombat->GetHealth();
        Verify(Combat.UseAction(EVaultAction::Heavy), TEXT("ordinary heavy attack activates"));
        const float HeavyDamage = BeforeHeavy - TargetCombat->GetHealth();
        Verify(HeavyDamage > 0.0f && TargetMovement->PendingLaunchVelocity.IsZero(),
            TEXT("ordinary heavy attack damages without launching"));
        const float SourcePower = Combat.GetNumericAttribute(UVaultAbilityAttributes::GetDamagePowerAttribute());
        Verify(FMath::IsNearlyEqual(HeavyDamage, 48.0f * SourcePower * 0.50f, 0.01f),
            TEXT("damage MMC captures attack power and target protection"));
        RemoveVaultTestEffect(Combat, VaultAbilityTags::Cooldown(EVaultAction::Heavy));

        const float BeforeLight = TargetCombat->GetHealth();
        Verify(Combat.UseAction(EVaultAction::Melee), TEXT("melee activates against the opposing pawn"));
        Verify(TargetCombat->GetHealth() < BeforeLight, TEXT("melee collision applies a damage GameplayEffect"));
        Verify(Combat.GetComboStep() == 1, TEXT("first damaging strike starts the combo"));
        RemoveVaultTestEffect(Combat, VaultAbilityTags::Cooldown(EVaultAction::Melee));
        Verify(Combat.UseAction(EVaultAction::Melee) && Combat.GetComboStep() == 2,
            TEXT("second damaging strike opens a finisher"));

        const float BeforeFinisher = TargetCombat->GetHealth();
        const FGameplayAbilitySpec* TargetBolt = TargetCombat->FindAbilitySpecFromClass(UVaultAbilityBolt::StaticClass());
        Verify(TargetBolt && TargetCombat->UseAction(EVaultAction::Bolt) && TargetBolt->IsActive(),
            TEXT("bolt stays active while its AbilityTask waits"));
        Verify(Combat.UseAction(EVaultAction::Heavy), TEXT("heavy activates as a finisher"));
        Verify(BeforeFinisher - TargetCombat->GetHealth() > HeavyDamage && Combat.GetComboStep() == 0,
            TEXT("finisher adds damage and spends the combo"));
        Verify(TargetMovement->PendingLaunchVelocity.Z > 0.0,
            TEXT("finisher queues an upward launch"));
        Verify(TargetBolt && !TargetBolt->IsActive() && TargetCombat->IsStaggered() &&
            TargetCombat->GetStatusRemaining(VaultAbilityTags::Staggered) > 0.0f &&
            !TargetCombat->UseAction(EVaultAction::Melee),
            TEXT("finisher adds timed stagger, interrupts the pending bolt and blocks actions"));
        Verify(Combat.GetCooldownRemaining(EVaultAction::Heavy) > 0.0f, TEXT("finisher respects heavy cooldown"));
        Target->Destroy();
    }

    Combat.AbilityFailedCallbacks.Remove(FailureObserver);
    Combat.RestoreVitals(SavedHealth, SavedMana, SavedStamina);
    UE_LOG(LogTemp, Display, TEXT("VaultCombatTest %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"));
    return bPassed;
}

#endif
