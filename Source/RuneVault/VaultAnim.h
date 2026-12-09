#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/ActorComponent.h"
#include "VaultAnim.generated.h"

class UAnimMontage;
class UAnimSequence;
class UPointLightComponent;
class USkeletalMeshComponent;
class USkeletalMesh;
class USoundBase;
class USoundAttenuation;
class USceneComponent;

UENUM(BlueprintType)
enum class EVaultAnimAction : uint8
{
    None,
    Melee,
    Heavy,
    Bolt,
    Dash,
    Heal,
    Guard,
    Hit,
    Death,
    Footstep
};

UENUM(BlueprintType)
enum class EVaultLocomotion : uint8
{
    Idle,
    Walk,
    Run,
    InAir
};

USTRUCT()
struct FVaultAnimCue
{
    GENERATED_BODY()

    UPROPERTY()
    EVaultAnimAction Action = EVaultAnimAction::None;

    UPROPERTY()
    uint16 Sequence = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVaultAnimNotify, EVaultAnimAction, Action);

// 使用引擎的 Single Node Proxy 计算姿势，在 C++ 中驱动动画状态。
UCLASS(Transient)
class RUNEVAULT_API UVaultAnimInstance : public UAnimSingleNodeInstance
{
    GENERATED_BODY()

public:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

    UPROPERTY(BlueprintReadOnly, Category="Rune Vault|Animation")
    float GroundSpeed = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Rune Vault|Animation")
    bool bInAir = false;
};

// 生成的 ABP_VaultExplorer 继承此类，状态判断和混合节点在动画蓝图中可查看。
UCLASS(Transient, Blueprintable)
class RUNEVAULT_API UVaultCourseAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

    UPROPERTY(BlueprintReadOnly, Category="Rune Vault|Animation")
    float GroundSpeed = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="Rune Vault|Animation")
    bool bInAir = false;

    UPROPERTY(BlueprintReadOnly, Category="Rune Vault|Animation")
    bool bIsDefeated = false;
};

UCLASS()
class RUNEVAULT_API UVaultAnimNotify : public UAnimNotify
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Rune Vault|Animation")
    EVaultAnimAction Action = EVaultAnimAction::None;
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
        const FAnimNotifyEventReference& EventReference) override;
};

UCLASS(ClassGroup=(RuneVault), meta=(BlueprintSpawnableComponent))
class RUNEVAULT_API UVaultAnimMotionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UVaultAnimMotionComponent();

    // 连接备用模型。骨骼资产可用时使用 ACharacter 自带 Mesh。
    UFUNCTION(BlueprintCallable, Category="Rune Vault|Animation")
    void AttachVisual(USceneComponent* Fallback = nullptr);

    // 权威端调用。序列号允许复制同一种连续动作。
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Rune Vault|Animation")
    void PlayAction(EVaultAnimAction Action);

    UPROPERTY(BlueprintAssignable, Category="Rune Vault|Animation")
    FOnVaultAnimNotify OnActionNotify;

    UFUNCTION(BlueprintPure, Category="Rune Vault|Animation")
    EVaultLocomotion GetLocomotion() const { return Locomotion; }

    void EmitNotify(EVaultAnimAction Action);

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    UFUNCTION()
    void OnRep_AnimationCue();

    void StartLocalAction(EVaultAnimAction Action);
    void UpdateLocomotion();
    UAnimInstance* GetAnimInstance() const;
    UAnimMontage* GetOrCreateMontage(EVaultAnimAction Action);

    UPROPERTY(ReplicatedUsing=OnRep_AnimationCue)
    FVaultAnimCue Cue;

    UPROPERTY()
    TObjectPtr<USkeletalMesh> DefaultMesh;
    UPROPERTY()
    TObjectPtr<UAnimSequence> IdleClip;
    UPROPERTY()
    TObjectPtr<UAnimSequence> WalkClip;
    UPROPERTY()
    TObjectPtr<UAnimSequence> RunClip;
    UPROPERTY()
    TObjectPtr<UAnimSequence> AirClip;
    UPROPERTY()
    TMap<EVaultAnimAction, TObjectPtr<UAnimSequence>> ActionClips;
    UPROPERTY()
    TObjectPtr<USoundBase> CueSound;
    UPROPERTY(Transient)
    TMap<EVaultAnimAction, TObjectPtr<UAnimMontage>> Montages;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> CueLight;
    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> CueAttenuation;

    TWeakObjectPtr<USkeletalMeshComponent> Skeletal;
    TWeakObjectPtr<USceneComponent> FallbackMesh;
    FTransform RestTransform;
    EVaultLocomotion Locomotion = EVaultLocomotion::Idle;
    EVaultAnimAction PlayingAction = EVaultAnimAction::None;
    float ActionDuration = 0.0f;
    float ActionRemaining = 0.0f;
    float CueLightRemaining = 0.0f;
    float FootstepRemaining = 0.0f;

    bool bReady = false;
    bool bFallbackCueSent = false;
    bool bUsingMontage = false;
    float FallbackWalkPhase = 0.0f;
};
