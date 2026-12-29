# FixBlockActorMagic 1.0.0

适用于 Minecraft 基岩版 Windows x64 客户端 1.26.51.1，使用 LeviLamina 26.51.9 客户端 SDK 编译。

本模组调整活塞移动、方块实体更新、区块修复和末地生成，共涉及五个函数、八处修改。

## 安装和验证

1. 关闭游戏，备份世界。如果旧清单为 `manifest.json.close`，先在启动器里启用模组，确认旧清单已恢复为 `manifest.json`，避免同时存在两份清单。
2. 将安装包内的 `FixBlockActorMagic` 文件夹放入目标实例的 `mods` 目录。自行编译时复制 `bin/FixBlockActorMagic`。升级时同时替换 DLL 和清单。
3. 确认 `mods/FixBlockActorMagic/` 下直接包含 `manifest.json` 和 `FixBlockActorMagic.dll`。
4. 启动游戏，查看 LeviLamina 日志中的 `Enabled 8 patches`。在世界副本中测试活塞、方块实体更新、末地新区块生成，并重新加载含方块实体的区块。
5. 卸载时关闭游戏并移走该文件夹。模组禁用时会尝试恢复原指令，退出游戏也会清除进程内修改。恢复指令不会撤销已经写入世界的数据。

## 行为

八处修改一起启用。表中的 RVA 相对于客户端模块基址。

| 函数 | 修改位置 RVA | 行为 |
| --- | --- | --- |
| `PistonBlockActor::_spawnMovingBlocks` | `0x04AE3697` | 跳过对两处方块类型是否相同的限制，继续原有处理 |
| `LevelChunk::tickBlockEntities` | `0x032CBA76` | 允许类型比较不相等的方块实体继续调用 tick |
| `EndDecorationBlockSource::setBlock` | `0x0C567064` | 跳过区块查询及大于 10 时返回失败的判断，进入原有参数准备分支，调用 `BlockSource::setBlock` |
| `LevelChunk::_fixupCorruptedBlockActors` | `0x032CFE77` | 将 `v9` 对应的 32 位读取从 `a1 + 108` 改为 `a1 + 116`，保留 `v10` 原有读取 |
| `TheEndGenerator::decorationPostProcessChunk` | `0x0C5C60C0`、`0x0C5C6118`、`0x0C5C6170`、`0x0C5C61C8` | 移除 `v68` 至 `v71` 对应的四条条件跳转。保留 `v66 > 0`、区块查询、空指针检查和内部生成调用 |

模组只修改本地游戏进程，不改写客户端文件，也不影响远程服务器的判定。末地修改作用于该虚函数的所有调用，实际放置仍取决于 `BlockSource::setBlock`。区块修复时两个边界值将读取同一字段，可能改变扫描范围。请先备份世界，留意方块实体异常或崩溃。

启用前检查客户端 PE 时间戳、可执行代码段布局、映像边界、八个指令窗口和末地函数中的比较及调用指令。若构建不匹配或其他模组已修改任一受检位置，启用会失败。请在进入世界之前启用，退出世界后再禁用。如日志报告恢复失败，请重启游戏。

## 源码结构

`src/patches/` 下每个文件对应一个游戏函数，保存该函数的原始字节、替换内容和专用校验。

| 文件 | 对应函数 | 修改位置数 |
| --- | --- | ---: |
| [PistonBlockActor_SpawnMovingBlocks.h](src/patches/PistonBlockActor_SpawnMovingBlocks.h) | `PistonBlockActor::_spawnMovingBlocks` | 1 |
| [LevelChunk_TickBlockEntities.h](src/patches/LevelChunk_TickBlockEntities.h) | `LevelChunk::tickBlockEntities` | 1 |
| [EndDecorationBlockSource_SetBlock.h](src/patches/EndDecorationBlockSource_SetBlock.h) | `EndDecorationBlockSource::setBlock` | 1 |
| [LevelChunk_FixupCorruptedBlockActors.h](src/patches/LevelChunk_FixupCorruptedBlockActors.h) | `LevelChunk::_fixupCorruptedBlockActors` | 1 |
| [TheEndGenerator_DecorationPostProcessChunk.h](src/patches/TheEndGenerator_DecorationPostProcessChunk.h) | `TheEndGenerator::decorationPostProcessChunk` | 4 |

共用代码放在 `src/`。`PatchSite.h` 定义单个修改位置，`Patches.h` 汇总八处修改并负责客户端识别、启用和回滚。`Mod.cpp` 管理模组生命周期，`MemoryOperators.cpp` 接入 LeviLamina 内存分配。离线测试在 `tests/PatchTest.cpp`。

## 从源码构建

使用 xmake、LLVM clang-cl、Visual Studio 2022 C++ 工具与 Windows SDK。在项目根目录运行以下 PowerShell 命令。

```powershell
xmake f -y -p windows -a x64 -m release --target_type=client
xmake -y FixBlockActorMagic
```

## 离线测试

将最后一行参数替换为本地 1.26.51.1 客户端文件路径。测试只读映射原文件，在独立内存副本中检查目标跳转、修改范围、页面权限、冲突处理及重复启停。

```powershell
xmake -y PatchTest
& '.\build\windows\x64\release\PatchTest.exe' 'D:\Minecraft\Minecraft.Windows.exe'
```
