# Relink 原生桥接 / Native adapter

`quest-slowmo` · `0.1.6` · GU 1.4.0 · Relink native ABI 17 / 992 bytes

从本目录执行。使用 Python 3.11+、Windows x64 MinGW Clang、Android NDK r27c 和匹配的 Relink SDK。设置 `RELINK_CC` 为 Clang 的实际路径，`RELINK_SDK` 指向包含 `runtime/mod_native.h` 的目录。将 NDK 放在 `.tools/android-ndk-r27c`。ARM 逻辑只作本地构建输入。安装时只用生成的 Runtime 模块及必要资源。

Run from this directory with Python 3.11+, Windows x64 MinGW Clang, NDK r27c in `.tools/android-ndk-r27c` and matching Relink headers. Set `RELINK_CC` to the compiler path and `RELINK_SDK` to the directory containing `runtime/mod_native.h`. ARM logic is a local intermediate. Only the Runtime module and required resources are used at runtime.

按本项目构建说明准备对应的本地 ARM 中间产物和所需资源。将 `sources.json` 放在 `02_build/制作资料/Runtime批量移植/inputs/`，内容为 `{"quest_slowmo": {"version": "0.1.6"}}`。把该模块自己的 `romfs` 放在 `02_build/制作资料/Runtime批量移植/inputs/quest_slowmo/`，`romfs/nativeNX/plugins/` 下应只有一个匹配的 ARM 中间产物（.nro）。不附已编译输入、游戏素材或 SDK。

Prepare the matching local ARM intermediate and any required assets per the project guide. Create `02_build/制作资料/Runtime批量移植/inputs/sources.json` containing `{"quest_slowmo": {"version": "0.1.6"}}`. Put the module’s `romfs` under `02_build/制作资料/Runtime批量移植/inputs/quest_slowmo/`. Keep exactly one matching .nro intermediate under `romfs/nativeNX/plugins/`. Compiled inputs, game assets and SDK files are excluded.

```powershell
$sdk = $env:RELINK_SDK
$run = Join-Path $PWD ("02_build/latest/runs/build-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $run -ErrorAction Stop | Out-Null
New-Item -ItemType File -Path (Join-Path $run ".mhgu-task") -ErrorAction Stop | Out-Null
python -B 01_plugins/_shared/runtime_batch/build.py $run $sdk Windows Android quest_slowmo
```

输出位于 `$run/Windows/runtime_mods` 和 `$run/Android/runtime_mods`。桥接使用宿主导出与 ARM 回调。最终游戏效果需在匹配的宿主上另行验证。

Outputs are in `$run/Windows/runtime_mods` and `$run/Android/runtime_mods`. The adapter needs matching host exports and ARM callbacks. Verify behavior in the intended host.
