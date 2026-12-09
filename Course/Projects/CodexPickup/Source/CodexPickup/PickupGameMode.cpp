#include "PickupGameMode.h"  // 本文件实现的规则。
#include "Engine/World.h"  // 在当前世界生成物品。
#include "GameFramework/PlayerController.h"  // 获取单人游戏的角色。
#include "PickupCharacter.h"  // 设置默认角色类。
#include "PickupHUD.h"  // 设置默认 HUD 类。
#include "PickupToken.h"  // 生成和消耗道具。
#include "TimerManager.h"  // 在下一帧布置拾取物。
#include "EngineUtils.h"  // 枚举本关卡的测试物品。
#include "HAL/PlatformMisc.h"  // 向测试进程返回状态。
#include "Misc/CommandLine.h"  // 读取验收开关。
#include "Misc/Parse.h"  // 解析简单的命令行参数。

APickupGameMode::APickupGameMode()
{
    DefaultPawnClass = APickupCharacter::StaticClass();  // GameMode 决定生成哪个角色。
    HUDClass = APickupHUD::StaticClass();  // 让玩家启动时拥有计分界面。
}

void APickupGameMode::StartPlay()
{
    Super::StartPlay();  // 先让引擎完成场景与玩家的启动流程。
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        const auto* Controller = GetWorld()->GetFirstPlayerController();  // 练习使用第一个玩家。
        APickupCharacter* Pawn = Controller ? Controller->GetPawn<APickupCharacter>() : nullptr;  // 从实际的出生位置开始布置。
        if (!Pawn)
        {
            UE_LOG(LogTemp, Error, TEXT("Pickup practice: default player pawn was not spawned."));  // 提示检查 GameMode 和地图。
#if !UE_BUILD_SHIPPING
            if (FParse::Param(FCommandLine::Get(), TEXT("PickupSmokeTest")))
            {
                FPlatformMisc::RequestExitWithStatus(false, 1);  // 告知测试运行器失败。
            }
#endif
            return;
        }
        const FVector Start = Pawn->GetActorLocation();  // 以玩家脚下附近的平面为参考。
        const FRotator Yaw(0.0, Controller->GetControlRotation().Yaw, 0.0);  // 将物品放在玩家前方。
        const FVector Offsets[] = {FVector(260, 0, -35), FVector(390, -100, -35), FVector(390, 100, -35)};  // 三个验收点。
        for (const FVector& Offset : Offsets)
        {
            if (GetWorld()->SpawnActor<APickupToken>(Start + Yaw.RotateVector(Offset), FRotator::ZeroRotator))
            {
                ++Goal;  // 只统计生成成功的物品。
            }
        }
        UE_LOG(LogTemp, Display, TEXT("Pickup practice: spawned %d tokens."), Goal);  // 检查关卡已初始化。
#if !UE_BUILD_SHIPPING
        if (FParse::Param(FCommandLine::Get(), TEXT("PickupSmokeTest")))
        {
            RunSmokeTest(*Pawn);  // 仅在显式测试时自动拾取。
        }
#endif
    }));
}

void APickupGameMode::Collect(APickupToken& Token)
{
    if (Token.TryConsume())
    {
        ++Score;  // 只有第一次消费会得分。
        UE_LOG(LogTemp, Display, TEXT("Pickup practice: score %d/%d."), Score, Goal);  // 便于对照 HUD。
    }
}

#if !UE_BUILD_SHIPPING
void APickupGameMode::RunSmokeTest(APickupCharacter& Pawn)
{
    TArray<APickupToken*> Tokens;  // 先收集测试对象，避免边遍历边销毁 Actor。
    for (TActorIterator<APickupToken> It(GetWorld()); It; ++It)
    {
        Tokens.Add(*It);  // 保存本帧内要逐个触碰的物品。
    }
    int32 Expected = 3;  // 基础练习的独立预期，不能直接用生成结果代替。
    FParse::Value(FCommandLine::Get(), TEXT("PickupExpected="), Expected);  // 四球练习可以显式指定新目标。
    bool bPassed = Expected > 0 && Score == 0 && Goal == Expected && Tokens.Num() == Goal;  // 验证初始状态。
    for (APickupToken* Token : Tokens)
    {
        const int32 Before = Score;  // 记录这次拾取前的分数。
        Pawn.SetActorLocation(Token->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);  // 真实触发胶囊体重叠。
        bPassed = bPassed && Score == Before + 1 && Token->IsActorBeingDestroyed();  // 核对第一次接触。
        Collect(*Token);  // 模拟同一帧重复调用。
        bPassed = bPassed && Score == Before + 1;  // 第二次调用不应加分。
    }
    bPassed = bPassed && Score == Goal;  // 核对最终 HUD 所读取的状态。
    UE_LOG(LogTemp, Display, TEXT("PickupSmokeTest %s: %d/%d"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Score, Goal);  // 记录结果。
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);  // 把结果传回命令行。
}
#endif
