#include "PickupHUD.h"  // 本文件实现的 HUD。
#include "Engine/World.h"  // 获取当前世界。
#include "PickupGameMode.h"  // 读取单人关卡的分数和目标。

void APickupHUD::DrawHUD()
{
    Super::DrawHUD();  // 保留父类的绘制流程。
    const auto* Rules = GetWorld()->GetAuthGameMode<APickupGameMode>();  // 这个练习仅用于单人游戏。
    if (!Rules)
    {
        return;  // 规则尚不可用时跳过绘制。
    }

    const FString ScoreText = FString::Printf(TEXT("Pickups: %d / %d"), Rules->GetScore(), Rules->GetGoal());  // 格式化得分。
    DrawText(ScoreText, FLinearColor::White, 36.0f, 36.0f, nullptr, 1.8f);  // 使用引擎默认字体。
    if (Rules->GetGoal() > 0 && Rules->GetScore() == Rules->GetGoal())
    {
        DrawText(TEXT("All pickups collected!"), FLinearColor::Green, 36.0f, 78.0f, nullptr, 1.5f);  // 达标反馈。
    }
}
