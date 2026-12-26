# Silver Sheep 银色绵羊

**v0.1.2-r2** · 新实例的过采样默认 **Off**。需要减少混叠时，可手动选择 4× 或 8×。加载已有工程会恢复原有设置，切换档位不改变插件延迟。

Windows x64 · VST3 / Standalone · 0.1.2

受 Big Muff 系列启发的吉他 Fuzz。使用原创数字模型，未用实体单块做逐台测量匹配。支持单声道和立体声，左右声道独立处理。面板使用[原创绵羊插画](Assets/Sheep.png)，[生成提示词](Assets/Art.md)随源码保存。

## 试用

将完整的 `Silver Sheep.vst3` 文件夹复制到 `C:\Program Files\Common Files\VST3\`，在 FL Studio 重新扫描，插入吉他 DI 所在的混音器轨道。在后面接 Afterglow 的清音箱头和箱体。独立版可直接运行 `Silver Sheep.exe`，选择声卡与乐器输入后再解除输入静音。单块自身不含箱体、混响或噪声门。

从重拨峰值约 −12 dBFS 的输入开始。先用 Volume 配平效果与旁通的听感音量。点击脚钉可旁通，灯亮时效果开启。拖动旋钮微调，悬停查看百分比，双击恢复默认。窗口支持等比例缩放。

Velvet 闭眼微笑，Wool 半睁眼，Riot 长出红色小角。按下旁通后，绵羊戴上睡帽蜷起来。Sustain 会增大绵羊，Cloud 让两侧独立羊毛向外展开。羊毛和星星跟随输入力度起伏，调低 Volume 不会减弱动画。新增的[表情与羊毛素材](Assets/Poses.png)和原图均已嵌入插件。

**Tone Bypass** 位于 Voice 下方，三个模式均可用。开启时开关变为玫红色，Tone 旋钮变灰，信号绕过高低通混合网络。此时失真、Mids、Cloud 和 Volume 仍有效。中频会更突出，输出可能更响。关闭后恢复当前 Tone 值。脚钉仍负责整机旁通。

0.1.2 将 Tone Bypass 追加在已有八个参数之后，新建或载入旧工程时默认关闭。此次修订仅调整过采样的初始值，原有参数的 ID、顺序和归一化映射保持不变。[质量检查记录](Quality.md)列出了测试条件和限制。

| 声音 | Voice | Tone | Sustain | Mids | Cloud |
| --- | --- | --- | --- | --- | --- |
| 柔和长音（默认） | Velvet | 45% | 72% | 50% | 0% |
| 低频音墙 | Wool | 38% | 76% | 55% | 60% |
| 粗颗粒节奏 | Riot | 58% | 64% | 65% | 10% |
| 前置长混响 | Velvet | 42% | 54% | 58% | 85% |

这些是手动调节建议。Velvet 和 Wool 各用两级反馈二极管削波，Wool 在削波前保留更多低频。Riot 使用运放风格的限幅和反馈削波，拨片的边缘更明显。

- Volume 默认 50%，控制输出电平。Sustain 增大时失真更密，弱音衰减得更慢。
- Tone 顺时针从低通支路转到高通支路。Mids 在 50% 保留原始中频凹陷，向左加深凹陷，向右突出约 880 Hz 的中频。
- Cloud 为 0 时保留基础音色。向右增加进入削波的低频，调整各级增益分配，随力度压缩并柔化高频。使用前置混响时，可以同时回收 Sustain 来保持清晰度。
- Oversampling 可以选择 Off（默认）、4x、8x。Off 在宿主采样率下运算，CPU 开销较低，高频混叠更明显。各档与旁通保持相同延迟，当前版本为 65 个采样点，48 kHz 下约为 1.35 ms。
- 九个宿主参数的 ID、顺序、范围和选项见 [parameters.json](parameters.json)。模式与过采样三档对应归一化值 0、0.5、1。Tone Bypass 的 0 为关闭，1 为开启。

## 构建与检查

在工作区根目录的同一 PowerShell 会话中运行以下命令。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DSILVER_SHEEP_TESTS=ON
cmake --build build --config Release --target SilverSheep_VST3 SilverSheep_Standalone SilverSheepChecks SilverSheepHost --parallel 1 -- /nr:false
& ./build/effect_plugins/SilverSheep/Release/SilverSheepChecks.exe effect_plugins/SilverSheep
& ./build/effect_plugins/SilverSheep/SilverSheepHost_artefacts/Release/SilverSheepHost.exe 'build/effect_plugins/SilverSheep/SilverSheep_artefacts/Release/VST3/Silver Sheep.vst3'
```

产物位于 `build/effect_plugins/SilverSheep/SilverSheep_artefacts/Release/`。Checks 覆盖参数清单、状态往返、双实例隔离、界面重新打开、分块一致性、滤波响应、过采样混叠和旁通延迟。Host 用 JUCE 加载编译好的 VST3，测试参数枚举、状态恢复、自动化和不同采样率、声道数。尚未在 FL Studio 中实测。

可将旧版 `Silver Sheep.vst3` 文件夹路径作为 Host 的第二个参数，额外检查旧版状态恢复和固定参数下的音频差异。界面预览和 Cloud 对比图由 Checks 生成。

`build/effect_plugins/SilverSheep/Release/checks/` 中的 WAV 依次播放合成拨弦干声、Velvet、Wool、Riot、Riot 开启 Tone Bypass、Velvet 加 100% Cloud。每段三秒，没有加音箱或箱体。第 9 至 15 秒两段 Riot 采用相同输出增益，保留开关前后的音量差。
