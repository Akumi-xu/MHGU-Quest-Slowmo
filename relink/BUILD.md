# quest-slowmo 0.1.6 · Relink

[逻辑入口 / Gameplay source](../src/lib.rs) · [运行入口 / Runtime adapter](01_plugins/_shared/runtime_batch/runtime.c) · [双端构建 / Windows and Android build](RUNTIME.md)

运行逻辑采用本仓库根目录的 [v0.1.6 源码](../src/lib.rs)，依赖和锁文件也在根目录。使用根工程的 `cargo forge build --release` 生成中间逻辑，再按下方桥接说明构建。保留原有 `quest_slowmo.ini`。

Use the [v0.1.6 code](../src/lib.rs) and lockfile at the repository root. Run `cargo forge build --release` there for the local intermediate, then follow the adapter guide. Preserve `quest_slowmo.ini`.

本目录对应当前交付的运行模块。使用随附构建脚本前先准备 [外部依赖及专用暂存目录](RUNTIME.md)。

This directory tracks the shipped runtime module. Prepare the [required inputs and isolated build directory](RUNTIME.md) before building.

## Runtime 服务 / Runtime services

使用 ABI 17 的 Runtime 回调和游戏原生接口。构建时仅映射明确支持的导入，运行时不再查询 Forge 服务。存档接口使用相对路径 save_0/。Linux 构建需将 MinGW-w64 放入 PATH，并用 MHGU_ANDROID_CLANG 指向 NDK Clang。ARM 输入、工具链与游戏资源由构建者在本地准备。

The ABI 17 adapter binds an explicit list of imports to Runtime callbacks and game functions. It no longer queries Forge at runtime. Save paths are relative to save_0. For Linux builds put MinGW-w64 on PATH and set MHGU_ANDROID_CLANG to the NDK Clang executable. Supply the ARM inputs, toolchains and game resources locally.

Windows x64 在 Linux Wine 下用 15 个模块正反序进任务并正常退出。覆盖设置回读、菜单关联、显隐和结算减速。未覆盖全部玩法分支。Android ARM64 仅交叉编译。

Windows x64 ran under Wine with 15 modules in both orders. Tests covered quest entry, normal exit, settings reload, menu discovery, visibility and quest slowdown. Some gameplay branches remain untested. Android ARM64 was cross-compiled only.
