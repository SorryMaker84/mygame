#pragma once

#include "CoreMinimal.h"  // 引擎的基础类型。
#include "GameFramework/Character.h"  // 角色自带胶囊体和移动组件。
#include "PickupCharacter.generated.h"  // 反射生成文件放在最后。

class UCameraComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
struct FInputActionValue;

UCLASS()  // 允许 GameMode 生成这个角色。
class APickupCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    APickupCharacter();  // 创建摄像机与可见的占位模型。
    virtual void PawnClientRestart() override;  // 本地客户端接管时安装映射。
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;  // 绑定动作。
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;  // 离开时清理映射。

private:
    void CreateInput();  // 创建并保存整个练习使用的输入对象。
    void MoveForward(const FInputActionValue& Value);  // 沿摄像机朝向的水平前方移动。
    void MoveRight(const FInputActionValue& Value);  // 沿摄像机朝向的水平右方移动。
    void Look(const FInputActionValue& Value);  // 用鼠标控制镜头。

    UPROPERTY()
    TObjectPtr<USpringArmComponent> SpringArm;  // 维持第三人称距离。

    UPROPERTY()
    TObjectPtr<UCameraComponent> FollowCamera;  // 摄像机挂在弹簧臂的端点。

    UPROPERTY()
    TObjectPtr<UInputMappingContext> MoveContext;  // 强引用保留映射对象。

    UPROPERTY()
    TObjectPtr<UInputAction> ForwardAction;  // W/S 的一维输入。

    UPROPERTY()
    TObjectPtr<UInputAction> RightAction;  // A/D 的一维输入。

    UPROPERTY()
    TObjectPtr<UInputAction> LookAction;  // 鼠标的二维输入。

    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> MappedSubsystem;  // 保存原映射所属的本地玩家。
};
