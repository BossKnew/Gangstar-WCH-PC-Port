<div align="center">

<img src="docs/icon.png" alt="Gangstar: West Coast Hustle icon" width="120" height="120">

# Gangstar: West Coast Hustle for PC

**Play the Android classic on Windows with a mouse and keyboard.**

[![Release – View all](https://img.shields.io/badge/release-View%20all-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases)
[![Platform – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![License – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

</div>

> [!NOTE]
> **Special thanks** to [@jessicanataliagta](https://github.com/jessicanataliagta) and everyone who contributed to [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp). Their work was a valuable reference for bringing *Gangstar: West Coast Hustle* to PC.

## ✨ Highlights

This unofficial compatibility layer supports the Android version of **Gangstar: West Coast Hustle HD 3.1.2**.

- Play at **up to 4K and 60 FPS** with adjustable draw distance, traffic and pedestrian density.
- Choose **DLSS, FSR 3 or XeSS** for upscaling and frame generation on supported hardware.
- Keep your **saves and settings** in the game folder.

<a name="requirements"></a>

## 💻 System requirements

- Windows 10 or 11 (x64) and a Direct3D 12 capable GPU.
- Your own authorized, unmodified **3.1.2 APK** and the matching **extracted data pack**. An unopened OBB archive will not work.

The portable ZIP includes the graphics runtimes. No Python, compiler or SDK installation is required to play.

## 📦 Installation

1. Extract the entire Windows x64 ZIP from [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) into a writable folder. Leave the DLLs beside `GangstarWCH.exe`.
2. Place a single APK in `GameFiles`. Its filename does not matter.
3. Copy all extracted data files directly into `GameFiles\Data`.
4. Run `GangstarWCH.exe`. The first launch prepares the PC menu and language resources locally. Keep the APK and data files in place for future launches.

```text
GangstarWCH.exe
GameFiles/
  your-copy.apk
  Data/
    newmenu_mahesh123.swf
    intro.mp4
    ...all remaining data files...
```

The supported APK has the SHA-256 digest `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`. Run `GangstarWCH.exe --verify-files` to check the APK and prepare resources without launching the renderer.

## 🌐 Languages

The **default source build** supports the game's seven original languages — English, French, German, Spanish, Italian, Japanese and Brazilian Portuguese.

The **Release build** adds **Simplified Chinese (简体中文)** and **Traditional Chinese (繁體中文)**, bringing the total to nine.

Select your language under **Options → General** and click **OK** to save.

## 💾 Saves and settings

The game saves at checkpoints. Back up the `userdata` folder beside the EXE before upgrading.

| File | Contents |
| --- | --- |
| `Gangstar2.sav` | Game progress |
| `Gangstar2.preferences` | Language and in-game preferences |
| `pc-settings.ini` | Display and graphics settings |

The game can rebuild `cache`. Screenshots, `run.log`, `run.csv` and other diagnostics stay in the game folder.

## 🎮 Controls

| Action | Control |
| --- | --- |
| Move and drive | WASD or arrow keys |
| Look, aim, attack | Move mouse, hold right mouse, left mouse or Space |
| Switch weapon / adjust scope | Wheel, or Q outside the scope |
| Enter or leave a vehicle | F |
| Use the minimap or adjust the radio's power, station and volume | Hold Alt and click or drag |
| Open map, skip, confirm | Tab, Backspace, Enter |
| Toggle borderless fullscreen, save BMP | F11, F12 |

Right-click aiming prioritizes nearby visible targets in the center of the screen. Close the window to exit.

## 🖥️ Display and graphics

| Menu | Choices and defaults |
| --- | --- |
| Display | 720p, 1080p, **1440p**, 2160p. Windowed by default, VSync off, **60 FPS** or 30 FPS. |
| Graphics | **SMAA High**, **16× AF**, **6× draw distance**, **2× traffic and pedestrians**. Each can be reduced to stock behavior. |
| Advanced | Super resolution and frame generation start off. Choose a supported provider for each. The default preset is **Quality** with a **2×** frame multiplier. |

The FPS cap controls the base render rate. Interpolated frames do not advance the game clock. Available features depend on the GPU, driver and Windows configuration. The HUD stays at output resolution. Selecting an upscaler locks the AA setting until you turn upscaling off.

Temporary overrides include `--fps 30`, `--draw-distance 1` through `12`, `--traffic 1` through `4`, `--pedestrians 1` through `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute` and `--trace`.

## 🛠️ Build from source

Use x64 Visual Studio C++ tools with C++20 and a Windows SDK containing `fxc.exe` and `rc.exe`. Python 3.12 is tested. Put your APK and extracted data under `GameFiles` at the repository root using the same layout as above. For existing developer workspaces, the sibling `GangstarWCH-Android` directory and `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` data folder are also recognized.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

The default build uses native rendering. To enable the optional graphics providers, place the three official SDKs in one directory, retain their notices and pass `-SdkRoot` to the build script.

```text
sdk/
  Streamline-SDK-v2.14.16/
  FidelityFX-SDK-2.4.0/
  XeSS-SDK-3.0.2/
```

```powershell
.\Build.ps1 -SdkRoot .\sdk
.\Build.ps1 -SdkRoot .\sdk -HostOnly
```

Use `-Python` to select a specific interpreter. Use `-HostOnly` after a full build when only the C++ host changed. A full rebuild is required after changing the translator. For maintainers with both private language packs, `.\Build.ps1 -SdkRoot .\sdk -Release` validates the packs and writes a single portable ZIP under `Release`.

To rebuild the optional Chinese packs, maintainers need the private translation sheets in `localization/strings` and `localization/strings-TW` and the font collection at `sdk/Fonts/SourceHanSans.ttc`. Run `.\Build.ps1 -SdkRoot .\sdk -RebuildChinese`. These inputs stay outside Git.

## 🧩 Compatibility

The translator targets the original 3.1.2 ARM library. The Windows host uses Direct3D 12, XAudio2 and Media Foundation. At startup it checks the APK and reconstructs the game image in memory. Android store, billing, analytics and web integrations are offline. Full story progression and all GPU combinations remain unverified.

## ⚖️ License

**The [MIT License](LICENSE) applies only to the original compatibility layer code written by this project's contributors.** This includes our Windows host, translation tools and platform adapters.

The game remains the property of its respective rights holders. The MIT license grants no rights to the APK, data pack, original game code, translated x64 game instructions, game icon, artwork, fonts or localized game text.

Third-party libraries, graphics SDKs and runtime binaries retain their own licenses. See [Third-party notices](THIRD_PARTY_NOTICES.md) for component-specific terms. The portable ZIP includes the project license in `LICENSE` and third-party notices in `licenses/`.

This independent project has no affiliation with Gameloft.
