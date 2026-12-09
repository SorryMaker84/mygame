#include "VaultAbilityCue.h"

#include "AbilitySystemGlobals.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "GameplayCueManager.h"
#include "GameplayCueSet.h"
#include "Misc/App.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_VaultHealthCue, "GameplayCue.Vault.HealthChanged");

UVaultAbilityCue::UVaultAbilityCue(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    GameplayCueTag = GetHealthCueTag();
    GameplayCueName = GameplayCueTag.GetTagName();
}

FGameplayTag UVaultAbilityCue::GetHealthCueTag()
{
    return TAG_VaultHealthCue;
}

void UVaultAbilityCue::RegisterRuntimeCue()
{
    UGameplayCueManager* Manager = UAbilitySystemGlobals::Get().GetGameplayCueManager();
    UGameplayCueSet* CueSet = Manager ? Manager->GetRuntimeCueSet() : nullptr;
    if (Manager && !CueSet)
    {
        Manager->InitializeRuntimeObjectLibrary();
        CueSet = Manager->GetRuntimeCueSet();
    }
    if (!CueSet)
    {
        return;
    }

    const FGameplayTag Tag = GetHealthCueTag();
    const int32* Index = CueSet->GameplayCueDataMap.Find(Tag);
    if (Index && CueSet->GameplayCueData.IsValidIndex(*Index) &&
        CueSet->GameplayCueData[*Index].GameplayCueTag == Tag)
    {
        return;
    }

    TArray<FGameplayCueReferencePair> Cues;
    Cues.Emplace(Tag, FSoftObjectPath(GetDefault<UVaultAbilityCue>()->GetClass()));
    CueSet->AddCues(Cues);
}

bool UVaultAbilityCue::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
    UWorld* World = IsValid(Target) ? Target->GetWorld() : nullptr;
    if (!World || World->GetNetMode() == NM_DedicatedServer)
    {
        return false;
    }

    // The authoritative Gameplay Effect has already changed the attribute.
    // This static cue owns no state and never writes gameplay data.
    UE_LOG(LogTemp, Display, TEXT("VaultHealthCue executed: target=%s delta=%.1f"),
        *Target->GetName(), Parameters.RawMagnitude);
    if (!FApp::CanEverRender())
    {
        return true;
    }

    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    APointLight* Flash = World->SpawnActor<APointLight>(
        Target->GetActorLocation() + FVector(0.0, 0.0, 65.0), FRotator::ZeroRotator, Spawn);
    if (!Flash)
    {
        return true;
    }
    Flash->SetLifeSpan(0.22f);
    if (Flash->PointLightComponent)
    {
        UPointLightComponent* Light = Flash->PointLightComponent;
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetAttenuationRadius(245.0f);
        Light->SetIntensity(1100.0f);
        Light->SetLightColor(Parameters.RawMagnitude < 0.0f
            ? FLinearColor(1.0f, 0.18f, 0.09f)
            : FLinearColor(0.24f, 1.0f, 0.55f));
    }
    return true;
}
