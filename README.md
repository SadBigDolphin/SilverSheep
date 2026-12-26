# Silver Sheep

Melancholy Dolphin · v0.1.2-r2 · Windows x64 · VST3 / Standalone

Silver Sheep is a Big Muff-inspired guitar fuzz with three voices, adjustable mids, Tone Bypass and a Cloud control for shoegaze guitar textures.

**[下载 Windows x64 发行包](https://github.com/SadBigDolphin/SilverSheep/releases/download/v0.1.2-r2/SilverSheep-0.1.2-r2-Windows-x64.zip)** · [18 秒合成拨弦试听](docs/SilverSheep.wav) · [使用说明](effect_plugins/SilverSheep/README.md) · [参数清单](effect_plugins/SilverSheep/parameters.json) · [测试记录](effect_plugins/SilverSheep/Quality.md)

![Silver Sheep 银色绵羊吉他 Fuzz 面板](docs/SilverSheep.png)

## 开始演奏

解压发行包，把完整的 `Silver Sheep.vst3` 文件夹放到宿主的 VST3 扫描目录，重新扫描插件。也可以直接运行 `Silver Sheep.exe`。建议接在吉他 DI 和音箱模拟之间。

| Voice | 音色 | 试试这样弹 |
| --- | --- | --- |
| Velvet | 平滑、绵密的双级削波 | 拉长单音，或扫一组开放和弦 |
| Wool | 保留更多低频 | 将 Cloud 调到 60%，让低音铺开 |
| Riot | 颗粒鲜明的运放风格失真 | 打开 Tone Bypass，比较强力和弦的中频 |

[Tone Bypass](docs/ToneBypass.png) 绕过 Tone 滤波网络，Mids、Cloud 和 Volume 仍然有效。开启后音量可能增大。[Cloud](docs/Cloud.png) 增加进入削波的低频并柔化高频。过采样可选 Off、4x 和 8x，新实例默认 Off，已有工程保留原设置。

试听每段三秒，依次为干声、Velvet、Wool、Riot、Riot 开启 Tone Bypass、Velvet 开满 Cloud。两段 Riot 使用相同输出增益，便于比较音色和音量。

![左上为 Velvet，右上为 Wool，左下为 Riot，右下为旁通](docs/Expressions.png)

## 从源码构建

本版本使用 JUCE 9.0.7、Visual Studio 2026 和 CMake 构建。将 [JUCE 源码](https://github.com/juce-framework/JUCE) 放在仓库根目录的 `JUCE/` 下，或在配置时传入 `-DJUCE_SOURCE_DIR=本机路径`。在仓库根目录的同一 PowerShell 会话中运行以下命令。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DSILVER_SHEEP_TESTS=ON
cmake --build build --config Release --target SilverSheep_VST3 SilverSheep_Standalone SilverSheepChecks SilverSheepHost --parallel 1 -- /nr:false
```

成品位于 `build/effect_plugins/SilverSheep/SilverSheep_artefacts/Release/`。运行检查及生成试听的命令见[构建与检查](effect_plugins/SilverSheep/README.md#构建与检查)。
