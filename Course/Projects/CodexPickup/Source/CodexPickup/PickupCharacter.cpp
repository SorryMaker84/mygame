#include "PickupCharacter.h"  // 本文件实现的角色。
#include "Camera/CameraComponent.h"  // 摄像机组件。
#include "Components/CapsuleComponent.h"  // 根胶囊组件。
#include "Components/StaticMeshComponent.h"  // 占位模型组件。
#include "EnhancedInputComponent.h"  // 将动作绑定到成员函数。
#include "EnhancedInputSubsystems.h"  // 将映射安装到本地玩家。
#include "Engine/LocalPlayer.h"  // 访问本地玩家的子系统。
#include "GameFramework/CharacterMovementComponent.h"  // 控制角色转向与速度。
#include "GameFramework/PlayerController.h"  // 获取控制器和本地玩家。
#include "GameFramework/SpringArmComponent.h"  // 第三人称弹簧臂。
#include "InputAction.h"  // 定义输入动作。
#include "InputCoreTypes.h"  // 键盘和鼠标按键。
#include "InputMappingContext.h"  // 定义按键至动作的映射。
#include "InputModifiers.h"  // 把后退和左移的输入反向。
#include "InputActionValue.h"  // 读取输入值。
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"  // 加载引擎自带模型。

APickupCharacter::APickupCharacter()
{
    bUseControllerRotationYaw = false;  // 角色外形跟随移动方向。
    GetCharacterMovement()->bOrientRotationToMovement = true;  // 移动组件处理朝向。
    GetCharacterMovement()->MaxWalkSpeed = 420.0f;  // 给初学者留出转向时间。

    auto* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));  // 用立方体占位。
    Body->SetupAttachment(GetCapsuleComponent());  // 随角色一起移动。
    Body->SetRelativeScale3D(FVector(0.45, 0.45, 0.95));  // 适配胶囊体大小。
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);  // 由根胶囊体处理角色碰撞。
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));  // 读取内置模型。
    if (BodyAsset.Succeeded())
    {
        Body->SetStaticMesh(BodyAsset.Object);  // 显示占位模型。
    }

    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));  // 设置跟随距离。
    SpringArm->SetupAttachment(GetCapsuleComponent());  // 弹簧臂从角色出发。
    SpringArm->TargetArmLength = 350.0f;  // 让角色和前方区域同时可见。
    SpringArm->SocketOffset = FVector(0.0, 0.0, 70.0);  // 镜头稍微抬高。
    SpringArm->bUsePawnControlRotation = true;  // 镜头跟随鼠标。

    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));  // 创建主镜头。
    FollowCamera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);  // 挂到臂的端点。
}

void APickupCharacter::CreateInput()
{
    if (MoveContext)
    {
        return;  // 玩家重新接管时沿用已有对象。
    }

    MoveContext = NewObject<UInputMappingContext>(this);  // 创建本角色的映射集合。
    ForwardAction = NewObject<UInputAction>(this);  // 创建前后动作。
    RightAction = NewObject<UInputAction>(this);  // 创建左右动作。
    LookAction = NewObject<UInputAction>(this);  // 创建镜头动作。
    ForwardAction->ValueType = EInputActionValueType::Axis1D;  // 前后是一个轴。
    RightAction->ValueType = EInputActionValueType::Axis1D;  // 左右是一个轴。
    LookAction->ValueType = EInputActionValueType::Axis2D;  // 鼠标有横纵两个轴。

    MoveContext->MapKey(ForwardAction, EKeys::W);  // 前进是正方向。
    MoveContext->MapKey(ForwardAction, EKeys::S).Modifiers.Add(NewObject<UInputModifierNegate>(MoveContext));  // 后退取负。
    MoveContext->MapKey(RightAction, EKeys::D);  // 向右是正方向。
    MoveContext->MapKey(RightAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(MoveContext));  // 向左取负。
    MoveContext->MapKey(LookAction, EKeys::Mouse2D);  // 将鼠标横纵位移交给 Look。
}

void APickupCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();  // 保留引擎的输入组件与接管流程。
    CreateInput();  // 确保映射已经创建。
    const auto* PC = Cast<APlayerController>(GetController());  // 只有本地玩家有映射子系统。
    ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;  // 排除无本地玩家的控制器。
    auto* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;  // 查找本地输入。
    if (auto* PreviousSubsystem = MappedSubsystem.Get())
    {
        PreviousSubsystem->RemoveMappingContext(MoveContext);  // 只清理本角色安装的映射。
    }
    MappedSubsystem = Subsystem;  // 记录接管后的映射归属。
    if (Subsystem)
    {
        Subsystem->AddMappingContext(MoveContext, 0);  // 单个游戏输入上下文优先级设为 0。
    }
}

void APickupCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);  // 保留基类的输入初始化。
    CreateInput();  // 绑定必须使用映射中保存的同一组动作。
    if (auto* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
        Input->BindAction(ForwardAction, ETriggerEvent::Triggered, this, &APickupCharacter::MoveForward);  // 按住前后键时更新移动。
        Input->BindAction(RightAction, ETriggerEvent::Triggered, this, &APickupCharacter::MoveRight);  // 按住左右键时更新移动。
        Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &APickupCharacter::Look);  // 鼠标移动时转动镜头。
    }
}

void APickupCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (auto* Subsystem = MappedSubsystem.Get())
    {
        Subsystem->RemoveMappingContext(MoveContext);  // 切关卡或销毁时移除自己的映射。
    }
    Super::EndPlay(EndPlayReason);  // 交由基类清理其余状态。
}

void APickupCharacter::MoveForward(const FInputActionValue& Value)
{
    const FRotator Yaw(0.0, GetControlRotation().Yaw, 0.0);  // 只使用水平朝向。
    AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value.Get<float>());  // 沿局部前轴移动。
}

void APickupCharacter::MoveRight(const FInputActionValue& Value)
{
    const FRotator Yaw(0.0, GetControlRotation().Yaw, 0.0);  // 俯仰不影响地面移动。
    AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value.Get<float>());  // 沿局部右轴移动。
}

void APickupCharacter::Look(const FInputActionValue& Value)
{
    const FVector2D Delta = Value.Get<FVector2D>();  // 读取鼠标横纵位移。
    AddControllerYawInput(Delta.X);  // 横向转动。
    AddControllerPitchInput(Delta.Y);  // 默认 Mouse2D 向上为正，保持与主工程一致。
}
