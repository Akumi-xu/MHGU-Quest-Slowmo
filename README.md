# 任务完成慢镜头 / Quest Finish Slow Motion · v0.1.6-Relink

[下载通用包 / Download ZIP](https://github.com/Akumi-xu/MHGU-Quest-Slowmo/releases/download/v0.1.6-Relink/QuestFinishSlowMotion_v0.1.6-Relink.zip) · [发布页 / Release](https://github.com/Akumi-xu/MHGU-Quest-Slowmo/releases/tag/v0.1.6-Relink) · [构建说明 / Build](https://github.com/Akumi-xu/MHGU-Quest-Slowmo/blob/v0.1.6-Relink/relink/BUILD.md)

`quest-slowmo` · MHGU 1.4.0 · MHGUXX-Relink

本版改用 Relink 运行时接口，不需要 Forge。修正存档配置目录的处理。Windows x64 在 Linux Wine 下与其他模块正反序混装并进入任务，未覆盖所有玩法分支。Android ARM64 仅交叉编译。

This build uses Relink runtime services without Forge and resolves settings in the game save slot. Windows x64 entered quests in both load orders under Wine. Not every gameplay path was exercised. Android ARM64 was cross-compiled only.

退出游戏并备份存档和配置，停用同功能旧版。将 ZIP 合并到当前 Relink 数据根目录，保留个人设置和启用顺序。启用 `quest-slowmo` 后重启。卸载时停用并移出该模块和随附的专用资源。

Exit the game and back up saves and settings. Disable older equivalents. Merge the ZIP into the active Relink data root, preserving personal settings and load order. Enable `quest-slowmo` and restart. To uninstall, disable the module and remove its folder and dedicated resources.

[操作、设置与限制 / Controls, settings and limitations](docs/guide-v0.1.6-Relink.txt)

---

## 旧版资料 / Previous versions

# 任务完成慢镜头 / Quest Slow Motion · v0.1.6-Recomp

[下载 / Download](https://github.com/Akumi-xu/MHGU-Quest-Slowmo/releases/download/v0.1.6-Recomp/MHGU-Quest-Slowmo_v0.1.6-Recomp.zip) · [发布页 / Release](https://github.com/Akumi-xu/MHGU-Quest-Slowmo/releases/tag/v0.1.6-Recomp)

修复结算时自制血条残留。通过可选标志通知[血条兼容版](https://github.com/Akumi-xu/MHGU-HP-Overlay-Compat)，不再清空共享绘制列表。可独立使用，支持菜单设置。

Fixes lingering HP bars at quest clear. An optional flag signals [HP Overlay Compat](https://github.com/Akumi-xu/MHGU-HP-Overlay-Compat) without clearing shared draw lists. Works independently and supports menu settings.

## 安装与使用 / Installation and use

退出游戏，将 romfs 放入 mods/QuestSlowmo/，升级前备份原 INI，只保留一份。单人击杀或捕获直接完成主要目标时，默认以 35% 速度播放 1.5 秒，再用 0.4 秒恢复。通过 romfs/nativeNX/plugins/quest_slowmo.ini 或兼容菜单调整。与血条兼容版共用时先加载慢镜头，后加载血条。hide_ui = 0 可保留界面。卸载时移出 QuestSlowmo。

Close the game and place romfs in mods/QuestSlowmo/. Back up your INI and keep one copy. A solo slay or capture that completes the main objective slows play to 35% for 1.5 s, then fades back over 0.4 s. Adjust romfs/nativeNX/plugins/quest_slowmo.ini or use a compatible menu. Load this before HP Overlay Compat. Set hide_ui = 0 to keep the UI visible. Remove QuestSlowmo to uninstall.

## 验证 / Testing

Windows Recomp 0.23.4 · Forge 2.0.0 · MHGU 1.4.0 · 60 fps

本版混装进村并进入训练场。同逻辑候选版在任务 206 验证减速、恢复、隐藏血条直到报酬页。

The release build loaded in town and training. A candidate with the same logic verified slowdown, recovery and HP bar suppression until rewards in quest 206.

仅单人验证，未测试本版联机或 Android。

Single-player only. Multiplayer and Android were not tested for this release.

默认配置 / Defaults

```ini
[QuestSlowmo]
; 1 = on, 0 = off
enabled = 1
; Hide UI after a slay or capture clear until the rewards screen (1 = on, 0 = off)
hide_ui = 1
; Simulation speed from 0.05 to 1.0
factor = 0.35
; Time at full slow motion, in real seconds (0.1 to 10.0)
duration_sec = 1.5
; Return to normal over this many frames at 60 FPS (0 to 180)
fade_frames = 24

```

菜单保存的参数优先于默认 INI。 / Saved menu preferences override INI defaults.

## 构建 / Build

在 ASCII 路径中安装 Rust nightly、rust-src、ARM GNU Toolchain 和 cargo-mhgu-forge 1.5.0，在仓库根目录运行下方命令。生成的 NRO 放到插件目录。

Use an ASCII path, nightly Rust with rust-src, ARM GNU Toolchain and cargo-mhgu-forge 1.5.0. Run in the repository root and place the generated NRO in the plugins directory.

```sh
cargo forge build --release
```
