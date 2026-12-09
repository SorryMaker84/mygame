#include "PickupToken.h"  // 本文件实现的道具。
#include "Components/SphereComponent.h"  // 球形触发器。
#include "Components/StaticMeshComponent.h"  // 可见模型组件。
#include "Engine/World.h"  // 从世界查询 GameMode。
#include "PickupCharacter.h"  // 区分玩家和其他对象。
#include "PickupGameMode.h"  // 把计分交给关卡规则。
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"  // 读取基础球体资产。

APickupToken::APickupToken()
{
    Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));  // 创建球形触发器。
    SetRootComponent(Trigger);  // 触发器决定物品位置。
    Trigger->InitSphereRadius(62.0f);  // 角色走近即可拾取。
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);  // 触发器不会产生物理阻挡。
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);  // 先忽略场景中的其他物体。
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);  // 只关注 Pawn。
    Trigger->SetGenerateOverlapEvents(true);  // 启用重叠事件。

    auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));  // 显示球形道具。
    Mesh->SetupAttachment(Trigger);  // 模型随触发器移动。
    Mesh->SetRelativeScale3D(FVector(0.55));  // 让玩家能够看清拾取目标。
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);  // 模型本身不干预检测。
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));  // 复用引擎资产。
    if (Sphere.Succeeded())
    {
        Mesh->SetStaticMesh(Sphere.Object);  // 显示球体。
    }
}

void APickupToken::BeginPlay()
{
    Super::BeginPlay();  // 保留 Actor 的初始化。
    Trigger->OnComponentBeginOverlap.AddDynamic(this, &APickupToken::OnOverlap);  // 绑定反射回调。
}

bool APickupToken::TryConsume()
{
    if (bConsumed)
    {
        return false;  // 上次调用已经处理了这枚道具。
    }
    bConsumed = true;  // 在销毁之前先标记以阻止重复计分。
    SetActorEnableCollision(false);  // 立即停止新的重叠。
    Destroy();  // 移除可见物品。
    return true;  // 告诉 GameMode 本次拾取有效。
}

void APickupToken::OnOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
    int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (Cast<APickupCharacter>(OtherActor))
    {
        if (auto* Rules = GetWorld()->GetAuthGameMode<APickupGameMode>())
        {
            Rules->Collect(*this);  // 规则验证这枚道具并更新分数。
        }
    }
}
