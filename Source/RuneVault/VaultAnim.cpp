#include "VaultAnim.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPtr.h"
#include "VaultCombatComponent.h"

namespace
{
struct FVaultCueStyle
{
    float PlayRate;
    float NotifyRatio;
    float Pitch;
    FLinearColor Color;
};

FVaultCueStyle GetCueStyle(EVaultAnimAction Action)
{
    switch (Action)
    {
        case EVaultAnimAction::Melee: return { 1.40f, 0.28f, 0.82f, FLinearColor(1.0f, 0.67f, 0.24f) };
        case EVaultAnimAction::Heavy: return { 1.45f, 0.41f, 0.55f, FLinearColor(1.0f, 0.38f, 0.14f) };
        case EVaultAnimAction::Bolt: return { 1.55f, 0.28f, 1.22f, FLinearColor(0.28f, 0.52f, 1.0f) };
        case EVaultAnimAction::Dash: return { 1.85f, 0.14f, 1.45f, FLinearColor(0.38f, 0.94f, 1.0f) };
        case EVaultAnimAction::Heal: return { 3.00f, 0.24f, 1.60f, FLinearColor(0.28f, 1.0f, 0.65f) };
        case EVaultAnimAction::Guard: return { 3.00f, 0.16f, 0.60f, FLinearColor(0.45f, 0.74f, 1.0f) };
        case EVaultAnimAction::Hit: return { 1.60f, 0.12f, 0.73f, FLinearColor(1.0f, 0.23f, 0.24f) };
        case EVaultAnimAction::Death: return { 1.00f, 0.24f, 0.43f, FLinearColor(0.85f, 0.16f, 0.30f) };
        case EVaultAnimAction::Footstep: return { 1.00f, 0.00f, 0.40f, FLinearColor::White };
        case EVaultAnimAction::None: return { 1.00f, 0.00f, 1.00f, FLinearColor::White };
    }
    return { 1.0f, 0.3f, 1.0f, FLinearColor::White };
}
}

void UVaultAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
    GroundSpeed = Character ? Character->GetVelocity().Size2D() : 0.0f;
    bInAir = Character && Character->GetCharacterMovement()->IsFalling();
}

void UVaultCourseAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
    GroundSpeed = Character ? Character->GetVelocity().Size2D() : 0.0f;
    bInAir = Character && Character->GetCharacterMovement()->IsFalling();
    const UVaultCombatComponent* Combat = Character ? Character->FindComponentByClass<UVaultCombatComponent>() : nullptr;
    bIsDefeated = Combat && !Combat->IsAlive();
}

void UVaultAnimNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
    const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (UVaultAnimMotionComponent* Motion = Owner ? Owner->FindComponentByClass<UVaultAnimMotionComponent>() : nullptr)
    {
        Motion->EmitNotify(Action);
    }
}

UVaultAnimMotionComponent::UVaultAnimMotionComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    SetIsReplicatedByDefault(true);

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(
        TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Run(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Air(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Attack(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> HeavyAttack(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Cast(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Dash(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Death(
        TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Ping(TEXT("/Engine/EngineSounds/1kSineTonePing.1kSineTonePing"));

    DefaultMesh = Body.Object;
    IdleClip = Idle.Object;
    WalkClip = Walk.Object;
    RunClip = Run.Object;
    AirClip = Air.Object;
    ActionClips.Add(EVaultAnimAction::Melee, Attack.Object);
    ActionClips.Add(EVaultAnimAction::Heavy, HeavyAttack.Object);
    ActionClips.Add(EVaultAnimAction::Bolt, Cast.Object);
    ActionClips.Add(EVaultAnimAction::Dash, Dash.Object);
    ActionClips.Add(EVaultAnimAction::Heal, Idle.Object);
    ActionClips.Add(EVaultAnimAction::Guard, Idle.Object);
    ActionClips.Add(EVaultAnimAction::Death, Death.Object);
    CueSound = Ping.Object;
}

void UVaultAnimMotionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UVaultAnimMotionComponent, Cue);
}

void UVaultAnimMotionComponent::AttachVisual(USceneComponent* Fallback)
{
    if (bReady || !GetOwner() || GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }

    FallbackMesh = Fallback;
    if (Fallback)
    {
        RestTransform = Fallback->GetRelativeTransform();
    }

    if (ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && DefaultMesh && IdleClip)
    {
        USkeletalMeshComponent* Mesh = Character->GetMesh();
        Mesh->SetRelativeLocationAndRotation(
            FVector(0.0, 0.0, -Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()),
            FRotator(0.0, -90.0, 0.0));
        Mesh->SetSkeletalMesh(DefaultMesh);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        const TSoftClassPtr<UVaultCourseAnimInstance> CourseClass(
            FSoftObjectPath(TEXT("/Game/Course/Animation/ABP_VaultExplorer.ABP_VaultExplorer_C")));
        UClass* AnimClass = CourseClass.LoadSynchronous();
        Mesh->SetAnimInstanceClass(AnimClass ? AnimClass : UVaultAnimInstance::StaticClass());
        Mesh->SetHiddenInGame(false);
        Mesh->SetVisibility(true);
        Skeletal = Mesh;
        if (UAnimInstance* Instance = GetAnimInstance())
        {
            Instance->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
            if (Fallback && Fallback != Mesh)
            {
                Fallback->SetHiddenInGame(true);
            }
        }
        else
        {
            Mesh->SetHiddenInGame(true);
            Skeletal.Reset();
        }
    }

    CueAttenuation = NewObject<USoundAttenuation>(this);
    CueAttenuation->Attenuation.bAttenuate = true;
    CueAttenuation->Attenuation.AttenuationShapeExtents = FVector(90.0, 0.0, 0.0);
    CueAttenuation->Attenuation.FalloffDistance = 750.0f;

    CueLight = NewObject<UPointLightComponent>(GetOwner());
    CueLight->SetupAttachment(GetOwner()->GetRootComponent());
    CueLight->SetRelativeLocation(FVector(60.0, 0.0, 30.0));
    CueLight->SetAttenuationRadius(220.0f);
    CueLight->SetIntensity(2600.0f);
    CueLight->SetCastShadows(false);
    CueLight->SetVisibility(false);
    CueLight->RegisterComponent();

    bReady = true;
    SetComponentTickEnabled(true);
    UpdateLocomotion();
    if (Cue.Action != EVaultAnimAction::None)
    {
        StartLocalAction(Cue.Action);
    }
}

UAnimInstance* UVaultAnimMotionComponent::GetAnimInstance() const
{
    const USkeletalMeshComponent* Mesh = Skeletal.Get();
    return Mesh ? Mesh->GetAnimInstance() : nullptr;
}

void UVaultAnimMotionComponent::PlayAction(EVaultAnimAction Action)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    Cue.Action = Action;
    ++Cue.Sequence;
    GetOwner()->ForceNetUpdate();
    OnRep_AnimationCue();
}

void UVaultAnimMotionComponent::OnRep_AnimationCue()
{
    if (bReady)
    {
        StartLocalAction(Cue.Action);
    }
}

UAnimMontage* UVaultAnimMotionComponent::GetOrCreateMontage(EVaultAnimAction Action)
{
    if (const TObjectPtr<UAnimMontage>* Cached = Montages.Find(Action))
    {
        return Cached->Get();
    }

    if (Action == EVaultAnimAction::Melee)
    {
        const TSoftObjectPtr<UAnimMontage> CourseMontage(
            FSoftObjectPath(TEXT("/Game/Course/Animation/AM_VaultMelee.AM_VaultMelee")));
        if (UAnimMontage* Montage = CourseMontage.LoadSynchronous())
        {
            Montages.Add(Action, Montage);
            return Montage;
        }
    }

    const TObjectPtr<UAnimSequence>* Clip = ActionClips.Find(Action);
    if (!Clip || !Clip->Get())
    {
        return nullptr;
    }

    const FName Slot(TEXT("DefaultSlot"));
    UAnimMontage* Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Clip->Get(), Slot, 0.06f, 0.09f);
    if (Montage)
    {
        UVaultAnimNotify* Feedback = NewObject<UVaultAnimNotify>(Montage);
        Feedback->Action = Action;
        FAnimNotifyEvent& Event = Montage->Notifies.AddDefaulted_GetRef();
        Event.NotifyName = FName(TEXT("VaultFeedback"));
        Event.Notify = Feedback;
        Event.bTriggerOnDedicatedServer = false;
        Event.Link(Montage, Montage->GetPlayLength() * GetCueStyle(Action).NotifyRatio);
        Montage->SortNotifies();
        Montages.Add(Action, Montage);
    }
    return Montage;
}

void UVaultAnimMotionComponent::StartLocalAction(EVaultAnimAction Action)
{
    if (Action == EVaultAnimAction::Hit)
    {
        // Damage feedback can play immediately while the current pose keeps running.
        EmitNotify(Action);
        return;
    }

    PlayingAction = Action;
    if (Action == EVaultAnimAction::None)
    {
        ActionRemaining = 0.0f;
        UpdateLocomotion();
        return;
    }

    const FVaultCueStyle Style = GetCueStyle(Action);
    ActionDuration = 0.46f;
    bFallbackCueSent = false;
    bUsingMontage = false;
    if (UAnimInstance* Instance = GetAnimInstance())
    {
        UVaultAnimInstance* SingleNode = Cast<UVaultAnimInstance>(Instance);
        // The animation blueprint holds its own non-looping defeat state.
        if (UAnimMontage* Montage = (SingleNode || Action != EVaultAnimAction::Death) ? GetOrCreateMontage(Action) : nullptr)
        {
            if (SingleNode)
            {
                SingleNode->SetAnimationAsset(Montage, false, Style.PlayRate);
                SingleNode->SetPlaying(true);
                ActionDuration = Montage->GetPlayLength() / Style.PlayRate;
            }
            else
            {
                ActionDuration = Instance->Montage_Play(Montage, Style.PlayRate, EMontagePlayReturnType::Duration);
            }
            bUsingMontage = ActionDuration > 0.0f;
            if (!bUsingMontage)
            {
                ActionDuration = 0.46f;
            }
        }
    }
    ActionRemaining = ActionDuration;
}

void UVaultAnimMotionComponent::UpdateLocomotion()
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    const float Speed = Character ? Character->GetVelocity().Size2D() : 0.0f;
    const bool bFalling = Character && Character->GetCharacterMovement()->IsFalling();
    Locomotion = bFalling ? EVaultLocomotion::InAir :
        (Speed > 340.0f ? EVaultLocomotion::Run : Speed > 10.0f ? EVaultLocomotion::Walk : EVaultLocomotion::Idle);

    UAnimSequence* Clip = IdleClip;
    switch (Locomotion)
    {
        case EVaultLocomotion::Idle: break;
        case EVaultLocomotion::Walk: Clip = WalkClip; break;
        case EVaultLocomotion::Run: Clip = RunClip; break;
        case EVaultLocomotion::InAir: Clip = AirClip; break;
    }

    if (UVaultAnimInstance* Instance = Cast<UVaultAnimInstance>(GetAnimInstance()); Instance && Clip)
    {
        if (Instance->GetAnimationAsset() != Clip)
        {
            Instance->SetAnimationAsset(Clip, true, 1.0f);
            Instance->SetPlaying(true);
        }
    }
}

void UVaultAnimMotionComponent::EmitNotify(EVaultAnimAction Action)
{
    if (!bReady || Action == EVaultAnimAction::None)
    {
        return;
    }

    const FVaultCueStyle Style = GetCueStyle(Action);
    if (CueLight && Action != EVaultAnimAction::Footstep && Action != EVaultAnimAction::Hit)
    {
        CueLight->SetLightColor(Style.Color);
        CueLight->SetVisibility(true);
        CueLightRemaining = 0.16f;
    }
    if (CueSound)
    {
        const float Volume = Action == EVaultAnimAction::Footstep ? 0.028f : 0.11f;
        UGameplayStatics::PlaySoundAtLocation(this, CueSound, GetOwner()->GetActorLocation(), Volume, Style.Pitch,
            0.0f, CueAttenuation);
    }
    OnActionNotify.Broadcast(Action);
}

void UVaultAnimMotionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (CueLightRemaining > 0.0f)
    {
        CueLightRemaining -= DeltaTime;
        if (CueLightRemaining <= 0.0f)
        {
            CueLight->SetVisibility(false);
        }
    }

    if (ActionRemaining > 0.0f)
    {
        ActionRemaining = FMath::Max(0.0f, ActionRemaining - DeltaTime);
        if (!bUsingMontage)
        {
            const float Phase = 1.0f - ActionRemaining / FMath::Max(ActionDuration, 0.01f);
            USceneComponent* Fallback = Skeletal.IsValid() ? nullptr : FallbackMesh.Get();
            if (Fallback)
            {
                FTransform Motion = RestTransform;
                Motion.ConcatenateRotation(FRotator(
                    PlayingAction == EVaultAnimAction::Death ? Phase * -85.0f : FMath::Sin(Phase * UE_PI) * -18.0f,
                    0.0f, 0.0f).Quaternion());
                Fallback->SetRelativeTransform(Motion);
            }
            if (!bFallbackCueSent && Phase >= GetCueStyle(PlayingAction).NotifyRatio)
            {
                bFallbackCueSent = true;
                EmitNotify(PlayingAction);
            }
        }
        return;
    }

    if (PlayingAction == EVaultAnimAction::Death)
    {
        return; // 死亡动画保留最终姿势，由新的 Pawn 接管复活流程。
    }

    PlayingAction = EVaultAnimAction::None;
    UpdateLocomotion();
    const bool bWalking = Locomotion == EVaultLocomotion::Walk || Locomotion == EVaultLocomotion::Run;
    if (!Skeletal.IsValid())
    {
        if (USceneComponent* Fallback = FallbackMesh.Get())
        {
            FallbackWalkPhase += DeltaTime * (Locomotion == EVaultLocomotion::Run ? 14.0f : 10.0f);
            FTransform Pose = RestTransform;
            if (bWalking)
            {
                Pose.AddToTranslation(FVector(0.0, 0.0, 6.0 * FMath::Abs(FMath::Sin(FallbackWalkPhase))));
            }
            Fallback->SetRelativeTransform(Pose);
        }
    }
    if (bWalking)
    {
        FootstepRemaining -= DeltaTime;
        if (FootstepRemaining <= 0.0f)
        {
            FootstepRemaining = Locomotion == EVaultLocomotion::Run ? 0.29f : 0.46f;
            EmitNotify(EVaultAnimAction::Footstep);
        }
    }
    else
    {
        FootstepRemaining = 0.1f;
    }
}
