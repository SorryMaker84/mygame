#pragma once

#include "CoreMinimal.h"  // 引擎基础类型。
#include "GameFramework/Actor.h"  // 可放入关卡的对象基类。
#include "PickupToken.generated.h"  // 反射生成文件放在最后。

class USphereComponent;

UCLASS()
class APickupToken : public AActor
{
    GENERATED_BODY()

public:
    APickupToken();  // 组装模型和触发器。
    bool TryConsume();  // 只允许计分一次。

protected:
    virtual void BeginPlay() override;  // 开始运行时绑定重叠事件。

private:
    UFUNCTION()
    void OnOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
        int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);  // 签名与组件事件一致。

    UPROPERTY()
    TObjectPtr<USphereComponent> Trigger;  // 通过重叠检测玩家。

    bool bConsumed = false;  // 防止销毁生效前的第二次重叠重复计分。
};
