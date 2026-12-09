#include "VaultCombatComponent.h"
#include "VaultAbilityCue.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "VaultAbilityAction.h"
#include "VaultAbilityAttributes.h"
#include "VaultAbilityBolt.h"

namespace
{
    constexpr EVaultAction Actions[] = {
        EVaultAction::Melee, EVaultAction::Heavy, EVaultAction::Bolt,
        EVaultAction::Dash, EVaultAction::Heal, EVaultAction::Guard
    };

    FVector GetVaultAimDirection(const AActor& Actor)
    {
        const auto* Pawn = Cast<APawn>(&Actor);
        const double Yaw = Pawn && Pawn->GetController()
            ? Pawn->GetControlRotation().Yaw : Actor.GetActorRotation().Yaw;
        return FRotator(0.0, Yaw, 0.0).Vector();
    }

    bool HasVaultClearLine(const AActor& Source, const AActor& Target)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultSight), false, &Source);
        Query.AddIgnoredActor(&Target);
        return !Source.GetWorld()->LineTraceTestByChannel(Source.GetActorLocation(), Target.GetActorLocation(),
            ECC_Visibility, Query);
    }

    void ApplyTemporaryTag(UVaultCombatComponent& Combat, FGameplayTag Tag, float Seconds)
    {
        const FGameplayEffectSpecHandle Spec = Combat.MakeOutgoingSpec(
            UVaultAbilityTimedEffect::StaticClass(), 1.0f, Combat.MakeEffectContext());
        if (Spec.IsValid())
        {
            Spec.Data->DynamicGrantedTags.AddTag(Tag);
            Spec.Data->SetDuration(Seconds, true);
            Combat.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
        }
    }
}

UVaultCombatComponent::UVaultCombatComponent()
{
    SetIsReplicatedByDefault(true);
    SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
}

void UVaultCombatComponent::BeginPlay()
{
    Super::BeginPlay();
    Initialize();
}

void UVaultCombatComponent::Initialize()
{
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    InitAbilityActorInfo(Owner, Owner);
    if (bInitialized)
    {
        return;
    }
    bInitialized = true;
    UVaultAbilityCue::RegisterRuntimeCue();
    AbilityFailedCallbacks.AddUObject(this, &UVaultCombatComponent::HandleAbilityFailed);

    // UAttributeSet requires the Actor as its direct Outer. ASC creates and replicates it.
    if (Owner->HasAuthority())
    {
        AddSet<UVaultAbilityAttributes>();
    }
    const FGameplayAttribute Attributes[] = {
        UVaultAbilityAttributes::GetHealthAttribute(), UVaultAbilityAttributes::GetMaxHealthAttribute(),
        UVaultAbilityAttributes::GetManaAttribute(), UVaultAbilityAttributes::GetMaxManaAttribute(),
        UVaultAbilityAttributes::GetStaminaAttribute(), UVaultAbilityAttributes::GetMaxStaminaAttribute()
    };
    for (const FGameplayAttribute& Attribute : Attributes)
    {
        GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, &UVaultCombatComponent::HandleAttributeChanged);
    }

    if (Owner->HasAuthority())
    {
        for (const EVaultAction Action : Actions)
        {
            GiveAbility(FGameplayAbilitySpec(UVaultAbilityAction::ClassFor(Action), 1));
        }
        GetWorld()->GetTimerManager().SetTimer(RegenerationTimer, this, &UVaultCombatComponent::RegenerateResources, 0.5f, true);
    }
    OnVitalsChanged.Broadcast();
}

void UVaultCombatComponent::EndPlay(EEndPlayReason::Type Reason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RegenerationTimer);
        World->GetTimerManager().ClearTimer(ComboTimer);
    }
    Super::EndPlay(Reason);
}

void UVaultCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UVaultCombatComponent, TeamId);
    DOREPLIFETIME(UVaultCombatComponent, ComboStep);
}

UVaultCombatComponent* UVaultCombatComponent::FindOn(const AActor* Actor)
{
    return IsValid(Actor) ? Actor->FindComponentByClass<UVaultCombatComponent>() : nullptr;
}

bool UVaultCombatComponent::UseAction(EVaultAction Action)
{
    if (!bInitialized || !IsAlive())
    {
        ReportActionFailure(Action, bInitialized ? EVaultActionFailure::Defeated : EVaultActionFailure::Unavailable);
        return false;
    }
    const TSubclassOf<UGameplayAbility> Class = UVaultAbilityAction::ClassFor(Action);
    if (!Class)
    {
        ReportActionFailure(Action, EVaultActionFailure::Unavailable);
        return false;
    }
    const FGameplayAbilitySpec* Spec = FindAbilitySpecFromClass(Class);
    if (!Spec)
    {
        // A joining client can receive the pawn before its granted ability specs.
        ReportActionFailure(Action, EVaultActionFailure::Unavailable);
        return false;
    }
    return TryActivateAbility(Spec->Handle, true);
}

void UVaultCombatComponent::HandleAbilityFailed(const UGameplayAbility* Ability, const FGameplayTagContainer& Reasons)
{
    if (const auto* Action = Cast<UVaultAbilityAction>(Ability))
    {
        ReportActionFailure(Action->GetAction(), VaultAbilityTags::DecodeFailure(Reasons));
    }
}

void UVaultCombatComponent::ReportActionFailure(EVaultAction Action, EVaultActionFailure Reason)
{
    const auto* Pawn = Cast<APawn>(GetOwner());
    const auto* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    const bool bIsAuthority = GetOwner() && GetOwner()->HasAuthority();
    if (bIsAuthority && Controller && !Controller->IsLocalController())
    {
        ClientActionRejected(Action, Reason);
    }
    else if (bIsAuthority || (Controller && Controller->IsLocalController()))
    {
        OnActionRejected.Broadcast(Action, Reason);
    }
}

void UVaultCombatComponent::ClientActionRejected_Implementation(EVaultAction Action, EVaultActionFailure Reason)
{
    OnActionRejected.Broadcast(Action, Reason);
}

float UVaultCombatComponent::GetHealth() const
{
    const auto* Vitals = GetSet<UVaultAbilityAttributes>();
    return Vitals ? Vitals->GetHealth() : 0.0f;
}
float UVaultCombatComponent::GetMaxHealth() const
{
    const auto* Vitals = GetSet<UVaultAbilityAttributes>();
    return Vitals ? Vitals->GetMaxHealth() : 0.0f;
}
float UVaultCombatComponent::GetMana() const
{
    const auto* Vitals = GetSet<UVaultAbilityAttributes>();
    return Vitals ? Vitals->GetMana() : 0.0f;
}
float UVaultCombatComponent::GetMaxMana() const
{
    const auto* Vitals = GetSet<UVaultAbilityAttributes>();
    return Vitals ? Vitals->GetMaxMana() : 0.0f;
}
float UVaultCombatComponent::GetStamina() const
{
    const auto* Vitals = GetSet<UVaultAbilityAttributes>();
    return Vitals ? Vitals->GetStamina() : 0.0f;
}
float UVaultCombatComponent::GetMaxStamina() const
{
    const auto* Vitals = GetSet<UVaultAbilityAttributes>();
    return Vitals ? Vitals->GetMaxStamina() : 0.0f;
}

bool UVaultCombatComponent::IsGuarding() const { return HasMatchingGameplayTag(VaultAbilityTags::Guarded); }
bool UVaultCombatComponent::IsBurning() const { return HasMatchingGameplayTag(VaultAbilityTags::Burning); }
bool UVaultCombatComponent::IsStaggered() const { return HasMatchingGameplayTag(VaultAbilityTags::Staggered); }

TPair<float, float> UVaultCombatComponent::GetLongestEffectTiming(const FGameplayTagContainer& Tags) const
{
    const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Tags);
    TPair<float, float> Longest(0.0f, 0.0f);
    for (const TPair<float, float>& Timing : GetActiveEffectsTimeRemainingAndDuration(Query))
    {
        if (Timing.Key > Longest.Key)
        {
            Longest = Timing;
        }
    }
    return Longest;
}

float UVaultCombatComponent::GetStatusRemaining(FGameplayTag Status) const
{
    if (!Status.IsValid())
    {
        return 0.0f;
    }
    const FGameplayTagContainer Tags(Status);
    return GetLongestEffectTiming(Tags).Key;
}

float UVaultCombatComponent::GetCooldownRemaining(EVaultAction Action) const
{
    const auto Class = UVaultAbilityAction::ClassFor(Action);
    const auto* Default = Class ? Class->GetDefaultObject<UVaultAbilityAction>() : nullptr;
    return Default ? GetLongestEffectTiming(*Default->GetCooldownTags()).Key : 0.0f;
}

float UVaultCombatComponent::GetCooldownDuration(EVaultAction Action) const
{
    const auto Class = UVaultAbilityAction::ClassFor(Action);
    const auto* Default = Class ? Class->GetDefaultObject<UVaultAbilityAction>() : nullptr;
    if (!Default)
    {
        return 0.0f;
    }
    const float ActiveDuration = GetLongestEffectTiming(*Default->GetCooldownTags()).Value;
    return ActiveDuration > 0.0f ? ActiveDuration : Default->GetCooldownSeconds();
}

bool UVaultCombatComponent::IsHostileTo(const UVaultCombatComponent& Other) const
{
    return TeamId != Other.TeamId;
}

void UVaultCombatComponent::ApplyDamage(float Amount, AActor* Source)
{
    ApplyDamageInternal(Amount, Source, false);
}

void UVaultCombatComponent::ApplyDamageInternal(float Amount, AActor* Source, bool bUseSourcePower)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.0f ||
        HasMatchingGameplayTag(VaultAbilityTags::Evading))
    {
        return;
    }
    auto* SourceCombat = FindOn(Source);
    if (SourceCombat && !IsHostileTo(*SourceCombat))
    {
        return;
    }
    if (IsGuarding())
    {
        if (GetWorld()->GetTimeSeconds() <= PerfectGuardUntil)
        {
            return;
        }
        Amount *= 0.35f;
    }

    UVaultCombatComponent& EffectSource = SourceCombat ? *SourceCombat : *this;
    FGameplayEffectContextHandle Context = EffectSource.MakeEffectContext();
    if (Source && !SourceCombat)
    {
        // Preserve the ASC for captured magnitudes. Environmental actors only supply the causer.
        Context.AddInstigator(GetOwner(), Source);
    }
    const FGameplayEffectSpecHandle Spec = EffectSource.MakeOutgoingSpec(UVaultAbilityDamageEffect::StaticClass(), 1.0f, Context);
    if (Spec.IsValid())
    {
        Spec.Data->SetSetByCallerMagnitude(VaultAbilityTags::DamageBase, Amount);
        Spec.Data->SetSetByCallerMagnitude(VaultAbilityTags::UseSourcePower, bUseSourcePower && SourceCombat ? 1.0f : 0.0f);
        EffectSource.ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), this);
    }
}

void UVaultCombatComponent::ApplyHealthEffect(float Delta, AActor* Source)
{
    FGameplayEffectContextHandle Context = MakeEffectContext();
    if (IsValid(Source))
    {
        Context.AddInstigator(Source, Source);
    }
    const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(UVaultAbilityHealthEffect::StaticClass(), 1.0f, Context);
    if (Spec.IsValid())
    {
        Spec.Data->SetSetByCallerMagnitude(VaultAbilityTags::HealthDelta, Delta);
        ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
    }
}

void UVaultCombatComponent::RestoreVitals(float Health, float Mana, float Stamina)
{
    if (GetOwner() && GetOwner()->HasAuthority() && bInitialized &&
        FMath::IsFinite(Health) && FMath::IsFinite(Mana) && FMath::IsFinite(Stamina))
    {
        SetNumericAttributeBase(UVaultAbilityAttributes::GetHealthAttribute(), Health);
        SetNumericAttributeBase(UVaultAbilityAttributes::GetManaAttribute(), Mana);
        SetNumericAttributeBase(UVaultAbilityAttributes::GetStaminaAttribute(), Stamina);
    }
}

void UVaultCombatComponent::SetMaximumHealth(float Maximum)
{
    if (GetOwner() && GetOwner()->HasAuthority() && FMath::IsFinite(Maximum) && Maximum >= 1.0f)
    {
        const float HealthFraction = GetHealth() / FMath::Max(1.0f, GetMaxHealth());
        SetNumericAttributeBase(UVaultAbilityAttributes::GetMaxHealthAttribute(), Maximum);
        SetNumericAttributeBase(UVaultAbilityAttributes::GetHealthAttribute(), HealthFraction * Maximum);
    }
}

void UVaultCombatComponent::SetEquipmentModifiers(float Outgoing, float Incoming)
{
    if (GetOwner() && GetOwner()->HasAuthority() && FMath::IsFinite(Outgoing) && FMath::IsFinite(Incoming))
    {
        SetNumericAttributeBase(UVaultAbilityAttributes::GetDamagePowerAttribute(), FMath::Clamp(Outgoing, 0.1f, 8.0f));
        SetNumericAttributeBase(UVaultAbilityAttributes::GetDamageReceivedAttribute(), FMath::Clamp(Incoming, 0.1f, 8.0f));
    }
}

void UVaultCombatComponent::SetPowerMultiplier(float Multiplier)
{
    SetEquipmentModifiers(Multiplier, GetNumericAttribute(UVaultAbilityAttributes::GetDamageReceivedAttribute()));
}

void UVaultCombatComponent::HandleAttributeChanged(const FOnAttributeChangeData& Change)
{
    OnVitalsChanged.Broadcast();
    if (Change.Attribute != UVaultAbilityAttributes::GetHealthAttribute() || !GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    if (Change.NewValue > 0.0f)
    {
        bDefeatBroadcast = false;
    }
    else if (Change.OldValue > 0.0f && !bDefeatBroadcast)
    {
        bDefeatBroadcast = true;
        AActor* Source = Change.GEModData ? Change.GEModData->EffectSpec.GetContext().GetEffectCauser() : nullptr;
        ResetCombo();
        CancelAllAbilities();
        OnDefeated.Broadcast(Source != GetOwner() ? Source : nullptr);
    }
}

void UVaultCombatComponent::RegenerateResources()
{
    if (!IsAlive())
    {
        return;
    }
    if (GetMana() < GetMaxMana())
    {
        SetNumericAttributeBase(UVaultAbilityAttributes::GetManaAttribute(), GetMana() + 1.0f);
    }
    if (GetStamina() < GetMaxStamina())
    {
        SetNumericAttributeBase(UVaultAbilityAttributes::GetStaminaAttribute(), GetStamina() + 7.0f);
    }
}

void UVaultCombatComponent::ExecuteAction(EVaultAction Action)
{
    AActor* Owner = GetOwner();
    if (!Owner || !Owner->HasAuthority())
    {
        return;
    }

    switch (Action)
    {
    case EVaultAction::Melee:
    {
        const int32 NextStep = ComboStep >= 3 ? 1 : ComboStep + 1;
        if (PerformCloseAttack(NextStep == 3 ? 40.0f : 22.0f, 195.0f, 55.0f))
        {
            ComboStep = NextStep;
            GetWorld()->GetTimerManager().SetTimer(ComboTimer, this, &UVaultCombatComponent::ResetCombo, 1.2f, false);
        }
        break;
    }
    case EVaultAction::Heavy:
    {
        // Two consecutive damaging light hits open the launch finisher.
        const bool bFinisher = ComboStep >= 2;
        ResetCombo();
        PerformCloseAttack(bFinisher ? 68.0f : 48.0f, bFinisher ? 250.0f : 230.0f,
            bFinisher ? 82.0f : 72.0f, bFinisher ? 430.0f : 0.0f);
        break;
    }
    case EVaultAction::Bolt:
        LaunchBolt();
        break;
    case EVaultAction::Dash:
        if (auto* Character = Cast<ACharacter>(Owner))
        {
            Character->LaunchCharacter(GetVaultAimDirection(*Character) * 1200.0f + FVector(0.0, 0.0, 90.0), true, true);
        }
        ApplyTemporaryTag(*this, VaultAbilityTags::Evading, 0.32f);
        break;
    case EVaultAction::Heal:
        HealNearbyAllies();
        break;
    case EVaultAction::Guard:
        PerfectGuardUntil = GetWorld()->GetTimeSeconds() + 0.22;
        ApplyTemporaryTag(*this, VaultAbilityTags::Guarded, 0.95f);
        break;
    }
    MulticastAction(Action);
}

void UVaultCombatComponent::ResetCombo()
{
    ComboStep = 0;
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(ComboTimer);
    }
}

bool UVaultCombatComponent::PerformCloseAttack(float BaseDamage, float Range, float Radius, float LiftSpeed)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(VaultCombat_CloseSweep);
    AActor* Owner = GetOwner();
    const FVector Start = Owner->GetActorLocation();
    const FVector End = Start + GetVaultAimDirection(*Owner) * Range;
    TArray<FHitResult> Hits;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultCloseAttack), false, Owner);
    const FCollisionObjectQueryParams Pawns(ECC_Pawn);
    GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Pawns,
        FCollisionShape::MakeSphere(Radius), Query);

    bool bDamagedTarget = false;
    TSet<const AActor*> Seen;
    for (const FHitResult& Hit : Hits)
    {
        AActor* Other = Hit.GetActor();
        UVaultCombatComponent* Target = FindOn(Other);
        if (!Target || !Target->IsAlive() || !IsHostileTo(*Target) || Seen.Contains(Other) || !HasVaultClearLine(*Owner, *Other))
        {
            continue;
        }

        Seen.Add(Other);
        const float BeforeHit = Target->GetHealth();
        Target->ApplyDamageInternal(BaseDamage, Owner, true);
        if (Target->GetHealth() >= BeforeHit)
        {
            continue;
        }

        bDamagedTarget = true;
        if (LiftSpeed > 0.0f && Target->IsAlive())
        {
            Target->ApplyStagger();
            if (auto* Victim = Cast<ACharacter>(Other))
            {
                Victim->LaunchCharacter(GetVaultAimDirection(*Owner) * 140.0f + FVector(0.0, 0.0, LiftSpeed),
                    true, true);
            }
        }
    }
    return bDamagedTarget;
}

void UVaultCombatComponent::ApplyStagger()
{
    ApplyTemporaryTag(*this, VaultAbilityTags::Staggered, 0.55f);
    const FGameplayTagContainer BoltTags(VaultAbilityTags::Ability(EVaultAction::Bolt));
    CancelAbilities(&BoltTags);
}

void UVaultCombatComponent::LaunchBolt()
{
    AActor* Owner = GetOwner();
    const FVector Direction = GetVaultAimDirection(*Owner);
    const FVector Start = Owner->GetActorLocation();
    const FVector Origin = Start + Direction * 65.0;
    UWorld* World = GetWorld();
    FHitResult Obstruction;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultBoltMuzzle), false, Owner);
    Query.bIgnoreTouches = true;
    if (World->SweepSingleByProfile(Obstruction, Start, Origin, FQuat::Identity,
        AVaultBoltProjectile::CollisionProfile, FCollisionShape::MakeSphere(AVaultBoltProjectile::CollisionRadius), Query))
    {
        return; // A muzzle offset must not place the projectile beyond a wall.
    }

    FActorSpawnParameters Parameters;
    Parameters.Owner = Owner;
    Parameters.Instigator = Cast<APawn>(Owner);
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    World->SpawnActor<AVaultBoltProjectile>(Origin, Direction.Rotation(), Parameters);
}

void UVaultCombatComponent::HealNearbyAllies()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(VaultCombat_HealOverlap);
    AActor* Owner = GetOwner();
    ApplyHealthEffect(34.0f, Owner);

    TArray<FOverlapResult> Overlaps;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultHeal), false, Owner);
    const FCollisionObjectQueryParams Pawns(ECC_Pawn);
    GetWorld()->OverlapMultiByObjectType(Overlaps, Owner->GetActorLocation(), FQuat::Identity, Pawns,
        FCollisionShape::MakeSphere(400.0f), Query);

    TSet<const AActor*> Healed;
    for (const FOverlapResult& Overlap : Overlaps)
    {
        AActor* Other = Overlap.GetActor();
        UVaultCombatComponent* Target = FindOn(Other);
        if (!Target || Target == this || !Target->IsAlive() || IsHostileTo(*Target) ||
            Healed.Contains(Other) || !HasVaultClearLine(*Owner, *Other))
        {
            continue;
        }

        Healed.Add(Other);
        Target->ApplyHealthEffect(24.0f, Owner);
    }
}

void UVaultCombatComponent::ApplyBurn(UVaultCombatComponent& Target)
{
    if (!Target.IsAlive() || !IsHostileTo(Target) ||
        Target.HasMatchingGameplayTag(VaultAbilityTags::Evading) || Target.IsGuarding())
    {
        return;
    }

    const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(
        UVaultAbilityBurnEffect::StaticClass(), 1.0f, MakeEffectContext());
    if (Spec.IsValid())
    {
        Spec.Data->DynamicGrantedTags.AddTag(VaultAbilityTags::Burning);
        Spec.Data->SetSetByCallerMagnitude(VaultAbilityTags::DamageBase, 4.0f);
        Spec.Data->SetSetByCallerMagnitude(VaultAbilityTags::UseSourcePower, 1.0f);
        ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), &Target);
    }
}

void UVaultCombatComponent::MulticastAction_Implementation(EVaultAction Action)
{
    OnActionPerformed.Broadcast(Action);
}
