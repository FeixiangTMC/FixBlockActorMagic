# FixBlockActorMagic


本模组修复了方块实体魔法相关的游戏特性，总共改动了以下逻辑：
1. 移除了活塞推双格方块的方块类型检查
2. 移除了方块实体tick前的方块类型检查
3. 移除了紫颂果，末地小岛，末地折跃门自然生成的区块状态检查
4. 把加载区块时修复损坏方块实体的坐标范围回退至chunkX<=chunkZ。


## 安装和验证

1. 退出游戏并备份世界。将 ZIP 中的 `FixBlockActorMagic` 文件夹放入实例的 `mods` 目录，或将 ZIP 拖入 LeviLauncher 导入。升级时同时替换 DLL 和 `manifest.json`。
2. 启动后检查 LeviLamina 日志中的 `Enabled 8 patches across 5 functions.`。先在世界副本中测试方块实体魔法特性。卸载模组不会撤销已保存的世界变化。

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
