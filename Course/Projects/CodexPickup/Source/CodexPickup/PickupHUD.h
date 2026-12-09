#pragma once

#include "CoreMinimal.h"  // 引擎基础类型。
#include "GameFramework/HUD.h"  // 提供最小的画布 HUD 接口。
#include "PickupHUD.generated.h"  // 反射生成文件放在最后。

UCLASS()
class APickupHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;  // 每帧读取并绘制当前分数。
};
