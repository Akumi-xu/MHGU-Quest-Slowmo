# 任务完成慢镜头 · MHGU Quest Slow Motion

适用于《怪物猎人 GU》Windows Recomp。击杀或捕获怪物直接完成单人任务主要目标时，世界和角色动画降到原速的 **35%**，保持 **1.5 秒**，然后用 **0.4 秒**恢复。普通狩猎的结束镜头继续跟随猎人，右摇杆仍可转动视角。通关后默认隐藏界面，直到任务报酬页面出现才恢复。可在 INI 中单独关闭这项效果。

## 下载与安装

- [下载 v0.1.5-Recomp 安装包](https://github.com/Akumi-xu/MHGU-Quest-Slowmo/releases/download/v0.1.5-Recomp/MHGU-Quest-Slowmo_v0.1.5-Recomp.zip)
- [查看版本说明和所有下载](https://github.com/Akumi-xu/MHGU-Quest-Slowmo/releases)

关闭游戏，把包内的 `romfs` 解压到 `mods/QuestSlowmo/`，使插件位于 `mods/QuestSlowmo/romfs/nativeNX/plugins/quest_slowmo.nro`。升级时覆盖原 MOD 目录中的同名插件。如果曾装过开发探针，请把 `SLOWMO_PROBE` 移出 `mods`。卸载时将 `QuestSlowmo` 移出 `mods`。

直接编辑和插件同目录的 `romfs/nativeNX/plugins/quest_slowmo.ini`，重启游戏后生效。安装包已附默认配置。升级时，可将旧存档 INI 中的自定义值抄到新文件。

| 配置 | 默认值 | 作用 |
| --- | --- | --- |
| `enabled` | `1` | 设为 `0` 关闭插件效果 |
| `hide_ui` | `1` | 通关后隐藏界面直到报酬页。设为 `0` 则照常显示界面，慢镜头和猎人视角继续生效 |
| `factor` | `0.35` | 慢镜头速度，范围 0.05 到 1.0 |
| `duration_sec` | `1.5` | 慢镜头保持时间，单位为秒 |
| `fade_frames` | `24` | 以 60 FPS 为基准的恢复帧数 |

## 兼容性

在 Windows Recomp 0.17.5 验证跳狗龙王通关、隐藏界面至报酬页及报酬显示，并对照验证了隐藏界面开关的两种设置。采集、缴纳等任务以原速结算。特殊任务的脚本镜头沿用原版。HUD 动画会跟着变慢，音乐和音效按原速播放。联机、安卓、模拟器和 Switch 实机尚未测试。

## 从源码构建

需要 Rust nightly、`rust-src`、ARM GNU Toolchain（`arm-none-eabi-gcc`）和 cargo-mhgu-forge 1.5.0。建议将项目解压或克隆到只含 ASCII 字符的路径。

```powershell
rustup toolchain install nightly --component rust-src
cargo install cargo-mhgu-forge --version 1.5.0 --locked
# 确认 arm-none-eabi-gcc 在 PATH 中，再构建已锁定依赖的插件
cargo forge build --release
```

构建成功后，项目根目录生成 `quest_slowmo.nro`。将它放入上述安装位置即可测试。默认配置、Cargo 锁文件和链接配置均随源码提供。

基于 MHGU Recomp 与 MHGU Forge。开发和验证使用 OpenAI Codex 辅助。
