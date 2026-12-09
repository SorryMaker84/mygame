# 纯 C++ 背包练习

无需 UE。用 Visual Studio 打开 Developer PowerShell，在此目录执行以下命令。

```powershell
cl /nologo /std:c++17 /EHsc /utf-8 Inventory.cpp
& .\Inventory.exe
```

观察物品堆叠、删除物品和重量上限。随后按 [第 2 章综合案例](../../02-CPP%E5%9F%BA%E7%A1%80%E9%80%9F%E8%A7%88/07-%E7%AB%A0%E8%8A%82%E6%A1%88%E4%BE%8B.md) 的扩展练习修改排序和使用物品。

## 验证边界

✅ 现有四件、堆叠上限五件时，再加两件应整批拒绝。尝试删除负数也应失败，数量仍为四，看到 `Inventory boundary PASS` 后检查退出码为 0。

❌ 只检查是否存在一个空位会丢掉批次中的剩余物品。这里约定同名同规格物品占一堆，删除超过库存时移除整堆。

- [ ] 我能说明失败操作前后的数量，并在 Visual Studio 的“调试 → 窗口 → 局部变量”里核对。
