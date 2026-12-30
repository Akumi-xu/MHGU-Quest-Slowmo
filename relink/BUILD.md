# quest-slowmo 0.1.6 · Relink

[逻辑入口 / Gameplay source](../src/lib.rs) · [运行入口 / Runtime adapter](01_plugins/_shared/runtime_batch/runtime.c) · [双端构建 / Windows and Android build](RUNTIME.md)

运行逻辑采用本仓库根目录的 [v0.1.6 源码](../src/lib.rs)，依赖和锁文件也在根目录。使用根工程的 `cargo forge build --release` 生成中间逻辑，再按下方桥接说明构建。保留原有 `quest_slowmo.ini`。

Use the [v0.1.6 code](../src/lib.rs) and lockfile at the repository root. Run `cargo forge build --release` there for the local intermediate, then follow the adapter guide. Preserve `quest_slowmo.ini`.

本目录对应当前交付的运行模块。使用随附构建脚本前先准备 [外部依赖及专用暂存目录](RUNTIME.md)。本次仅同步源码，未发布安装包，也未重新验证游戏内行为。

This directory tracks the shipped runtime module. Prepare the [required inputs and isolated build directory](RUNTIME.md) before building. This source update publishes no package and adds no new in-game verification.
