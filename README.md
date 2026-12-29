# FixBlockActorMagic

**[下载 1.0.1 / Download 1.0.1](https://github.com/FeixiangTMC/FixBlockActorMagic/releases/download/v1.0.1/FixBlockActorMagic-1.0.1-MC1.26.51.1-win-x64.zip)** · Minecraft Bedrock **1.26.51.1** · Windows x64 · LeviLamina **26.51.9** (client)

本模组修复了方块实体魔法相关的游戏特性，总共改动了以下逻辑：
1. 移除了活塞推双格方块的方块类型检查
2. 移除了方块实体tick前的方块类型检查
3. 移除了紫颂果，末地小岛，末地折跃门自然生成的区块状态检查
4. 把加载区块时修复损坏方块实体的坐标范围回退至chunkX<=chunkZ。

## 1.0.1 更新

保留 1.0.0 的五个函数、八处修改。模组通过 LeviLamina 的 MCAPI 符号获取函数入口，再匹配函数内的指令和分支关系。入口落在主模块代码段外时，改用只读映像搜索。匹配不唯一或检测到冲突时会停止启用。固定地址仅用于离线测试。

## 安装和验证

1. 退出游戏并备份世界。将 ZIP 中的 `FixBlockActorMagic` 文件夹放入实例的 `mods` 目录，或将 ZIP 拖入 LeviLauncher 导入。升级时同时替换 DLL 和 `manifest.json`。
2. 启动后检查 LeviLamina 日志中的 `Enabled 8 patches across 5 functions.`。先在世界副本中测试方块实体魔法特性。卸载模组不会撤销已保存的世界变化。

## English

Version 1.0.1 targets Minecraft Bedrock **1.26.51.1** on Windows x64 with **LeviLamina 26.51.9** (client). The same eight changes to piston behavior, block entity ticking, chunk repair and End generation now use MCAPI symbols and instruction matching.

Close the game and back up your world. Extract the [mod ZIP](https://github.com/FeixiangTMC/FixBlockActorMagic/releases/download/v1.0.1/FixBlockActorMagic-1.0.1-MC1.26.51.1-win-x64.zip) into the instance’s `mods` directory. Check that `mods/FixBlockActorMagic/` contains both `FixBlockActorMagic.dll` and `manifest.json`. Look for `Enabled 8 patches across 5 functions.` in the log and test on a copy of your world.

## 从源码构建

使用 xmake、LLVM clang-cl、Visual Studio 2022 C++ 工具与 Windows SDK。在项目根目录运行以下 PowerShell 命令。

```powershell
xmake f -y -p windows -a x64 -m release --target_type=client
xmake -y FixBlockActorMagic
```

## 离线测试

将最后一行参数替换为本地客户端文件路径。测试只读映射原文件，在独立内存副本中检查目标跳转、修改范围、页面权限、冲突处理及重复启停。

```powershell
xmake -y PatchTest
& '.\build\windows\x64\release\PatchTest.exe' 'D:\Minecraft\Minecraft.Windows.exe'
```
