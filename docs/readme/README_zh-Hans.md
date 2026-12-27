<div align="center">

<img src="../icon.png" alt="Gangstar: West Coast Hustle 游戏图标" width="120" height="120">

# 孤胆车神：西海岸行动 for PC

**在 Windows 上用键盘和鼠标重温这款经典游戏。**

[![PC 版版本号](https://img.shields.io/badge/release-v1.3.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Platform – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![License – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | [Português (Brasil)](README_pt.md) | [Русский](README_ru.md) | **[简体中文](README_zh-Hans.md)** | [繁體中文](README_zh-Hant.md)

<img src="../gwch-01.jpg" alt="游戏主菜单" width="49%"> <img src="../gwch-02.jpg" alt="海边栈桥上的汽车和远处的摩天轮" width="49%">

</div>

> [!NOTE]
> **特别鸣谢** [@jessicanataliagta](https://github.com/jessicanataliagta) 和 [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) 的所有贡献者。他们的工作为本次 PC 移植提供了宝贵参考。

## ✨ 主要特色

- 最高支持 **4K 分辨率和 60 FPS**，可调节绘制距离、车流量和行人密度。
- 硬件支持时，可为超分辨率和帧生成分别选择 **FSR 3 或 XeSS**。
- 便携版已附带图形运行库，游玩时无需安装开发工具。

<a name="requirements"></a>

## 💻 运行要求

- Windows 10 或 11（x64），显卡须支持 Direct3D 12。
- 请自行准备合法获取的安卓原版 **Gangstar: West Coast Hustle HD 3.1.2**。发布包不含 APK 和数据包。

## 📦 安装

1. 从 [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) 下载 Windows x64 版 ZIP，完整解压到可写目录。保留 `GangstarWCH.exe` 同目录下的 DLL。
2. 将未经修改的 APK 放入 `GameFiles`。文件名不限，目录内只放一个 APK。
3. 将配套数据包解压到 `GameFiles\Data` 或其任意层级的子目录。游戏会自动查找数据文件，可以保留 `GameFiles\Data\gameloft\games\gangstar` 或 `GameFiles\Data\Gangstar-OBB` 等原有目录结构。
4. 双击 `GangstarWCH.exe` 启动游戏。每次启动都要读取 APK 和解压后的数据，请勿移动这些文件。

<details>
<summary>校验游戏文件</summary>

在游戏目录下运行 `.\GangstarWCH.exe --verify-files`，即可校验 APK 并生成菜单和语言缓存，无需进入游戏。

**适用 APK 的 SHA-256** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 游戏语言

**源码版**默认支持游戏原有的七种语言，分别是英语、法语、德语、西班牙语、意大利语、日语和巴西葡萄牙语。

**Releases 中的 Windows 压缩包**还支持简体中文、繁体中文、韩语（한국어）、俄语（Русский）和土耳其语（Türkçe），共 12 种语言。更新后会保留之前的语言选择。

在 **Options → General** 中选择语言，点击 **OK** 保存。

## 💾 存档与设置

更新前请备份与 EXE 同目录的 `userdata` 文件夹。

| 文件 | 内容 |
| --- | --- |
| `Gangstar2.sav` | 到达检查点时保存的游戏进度 |
| `Gangstar2.preferences` | 语言和游戏偏好 |
| `pc-settings.ini` | 显示与图形设置 |

截图和日志（`run.log`、`run.csv`）均保存在游戏目录内。删除 `cache` 后，游戏会在下次启动时重建缓存。

## 🎮 操作说明

| 操作 | 按键 |
| --- | --- |
| 移动或驾驶 | WASD 或方向键 |
| 转动视角 / 瞄准 | 移动鼠标 / 按住鼠标右键 |
| 攻击 | 鼠标左键或空格键 |
| 切换武器 | 未开镜时滚动鼠标滚轮 |
| 调节瞄准镜倍率 | 鼠标滚轮 |
| 上下车 | F |
| 步行至商店标记后进入商店 | E |
| 操作小地图或电台 | 按住 Alt 并点击或拖动鼠标 |
| 打开地图 / 跳过 / 确认 | Tab / 退格键 / Enter |
| 切换无边框全屏 / 保存 BMP 截图 | F11 / F12 |

按住鼠标右键瞄准，优先锁定屏幕中央附近、距离较近且未被遮挡的目标。松开右键即可解除锁定。

步行时，左键或空格键攻击也可能自动锁定近处的敌人。松开攻击键或移动鼠标后，锁定仍会保留。要解锁，按下再松开右键即可。

关闭窗口即可退出游戏。

## 🖥️ 显示与图形

| 菜单 | 选项（默认值以粗体标出） |
| --- | --- |
| 显示 | 720p、1080p、**1440p**、2160p · 30 或 **60 FPS** · **窗口模式** · **垂直同步关闭** |
| 图形 | **SMAA 高** · **16× 各向异性过滤** · **6× 绘制距离** · **2× 车辆和行人密度** |
| 高级 | 超分辨率和帧生成默认**关闭** · **质量**模式 · **2×** 帧生成倍率 |

帧率上限只限制实际渲染的帧数。生成的额外帧不会加快游戏进程。启用超分辨率后，抗锯齿选项会锁定，游戏界面仍按输出分辨率显示。

<details>
<summary>仅本次启动生效的参数</summary>

`--fps 30`、`--draw-distance 1` 至 `12`、`--traffic 1` 至 `4`、`--pedestrians 1` 至 `4`、`--haze off|light|medium|strong`、`--af off|2|4|8|16`、`--no-smaa`、`--skip-intro`、`--mute`、`--trace`。

</details>

## 🛠️ 从源码构建

需要支持 C++20 的 Visual Studio x64 构建工具、包含 `fxc.exe` 和 `rc.exe` 的 Windows SDK，以及 Python 3.10 或更高版本（已用 3.12 验证）。按安装步骤在仓库根目录准备好 `GameFiles`，然后在 PowerShell 中运行以下命令。

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>图形 SDK 与构建选项</summary>

默认构建使用原生分辨率渲染。要启用超分辨率和帧生成，请按以下目录结构放置两个官方 SDK，保留各自的许可声明，然后运行 `.\Build.ps1 -SdkRoot .\sdk`。

```text
sdk/
  FidelityFX-SDK-2.4.0/
  XeSS-SDK-3.0.2/
```

- `-Python` 用于指定解释器。
- `-HostOnly` 适用于完整构建后仅修改了 C++ 宿主程序的情况。修改转译器后需要重新完整构建。
- `-RebuildLanguages` 会读取 `localization/` 下的五套非公开翻译表（`strings`、`strings-TW`、`strings-KO`、`strings-RU`、`strings-TR`），以及 SDK 根目录 `Fonts/` 下的 `SourceHanSans.ttc` 和 `Rubik-VariableFont_wght.ttf`。`-RebuildChinese` 可单独重建简繁中文。
- `-Release` 需要两个 SDK 和五套本地语言包。脚本会校验语言包，并在 `Release` 目录生成 12 语版 ZIP。
- 如需验证转译结果，可在虚拟环境中安装 `unicorn==2.1.4`，然后运行 `.\.venv\Scripts\python.exe tools\check_lift.py`。脚本会对比 ARM、Thumb 原始代码与转译后 x64 代码的执行结果。

如果 `../GangstarWCH-Android` 下已有 APK 和 `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` 数据目录，可沿用该目录结构。

</details>

## 🧩 兼容性

构建时，转译器会将安卓版游戏（3.1.2）中的 ARM 和 Thumb 指令转译为 x64 指令。Windows 宿主程序使用 Direct3D 12、XAudio2 和 Media Foundation。安卓商店、支付、统计分析和网络服务均已停用。测试尚未覆盖全部剧情和所有显卡配置。

## ⚖️ 许可协议

**[MIT 许可证](../../LICENSE) 仅适用于本项目贡献者原创的兼容层代码**，包括 Windows 宿主程序、代码转译工具和平台适配代码。

该许可不涵盖 APK、数据包、游戏原始代码及其转译结果、图标、美术资源、字体和本地化文本。[第三方组件](../../THIRD_PARTY_NOTICES.md) 沿用各自的许可证。发布包内附 `LICENSE` 文件和 `licenses/` 目录。

本项目为非官方移植，与 Gameloft 无隶属关系。
