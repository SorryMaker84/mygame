#pragma once

#include "CoreMinimal.h"  // 引擎基础类型。
#include "GameFramework/GameModeBase.h"  // 关卡规则的基类。
#include "PickupGameMode.generated.h"  // 反射生成文件放在最后。

class APickupToken;
class APickupCharacter;

UCLASS()
class APickupGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    APickupGameMode();  // 指定默认角色和 HUD。
    virtual void StartPlay() override;  // 关卡启动后放置拾取物。
    void Collect(APickupToken& Token);  // 由有效的拾取事件调用。
    int32 GetScore() const { return Score; }  // 让 HUD 只读地查询分数。
    int32 GetGoal() const { return Goal; }  // 目标以实际生成数量为准。

private:
#if !UE_BUILD_SHIPPING
    void RunSmokeTest(APickupCharacter& Pawn);  // 验证重叠、重复拾取防护及最终分数。
#endif

    int32 Score = 0;  // 新开一局时从零计分。
    int32 Goal = 0;  // 未成功生成的物品不计入目标。
};
