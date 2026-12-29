<div align="center">

<img src="docs/icon.png" alt="Gangstar: West Coast Hustle icon" width="120" height="120">

# Gangstar: West Coast Hustle for PC

**Play this classic on Windows with a mouse and keyboard.**

[![PC version](https://img.shields.io/badge/release-v2.0.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Platform – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![License – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

**[English](README.md)** | [Deutsch](docs/readme/README_de.md) | [Español](docs/readme/README_es.md) | [Français](docs/readme/README_fr.md) | [日本語](docs/readme/README_ja.md) | [한국어](docs/readme/README_ko.md) | [Português](docs/readme/README_pt.md) | [Русский](docs/readme/README_ru.md) | [简体中文](docs/readme/README_zh-Hans.md) | [繁體中文](docs/readme/README_zh-Hant.md)

<img src="docs/gwch-04.webp" alt="Main menu" width="49%"> <img src="docs/gwch-03.webp" alt="Player standing beside a car on the beach, with the pier and Ferris wheel behind him" width="49%">

</div>

> [!NOTE]
> **Special thanks** to [@jessicanataliagta](https://github.com/jessicanataliagta) and the [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) contributors. Their work was a valuable reference for this port.

## ✨ Highlights

- Play at **up to 4K and 60 FPS**. Adjust the draw distance, traffic density, and number of pedestrians.
- In **Options → Advanced**, you can switch enhanced shadows, global illumination and enhanced reflections on or off independently.
- On supported hardware, choose **XeSS** for upscaling.
- The portable version includes the graphics libraries you need to play. No development tools are required.

<a name="requirements"></a>

## 💻 System requirements

- Windows 10 or 11 (x64) and a GPU that supports Direct3D 12.
- Your own authorized copy of **Gangstar: West Coast Hustle HD 3.1.2** for Android. The ZIP file doesn’t include the original APK or the game data.

## 📦 Installation

1. Download the Windows x64 ZIP file from [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) and extract it to a folder you can write to. Keep `libxess.dll` in the same folder as `GangstarWCH.exe`.
2. Place exactly one unmodified APK in `GameFiles`. The filename doesn’t matter.
3. Extract the game data to `GameFiles\Data` or any of its subfolders. The game finds the files automatically, so you can keep the original folder structure, such as `GameFiles\Data\gameloft\games\gangstar`.
4. Run `GangstarWCH.exe`. Leave the APK and extracted files in place. The game needs them each time it starts.

<details>
<summary>Verify your game files</summary>

In the game folder, run `.\GangstarWCH.exe --verify-files` to verify the APK and cache the menu and language files without starting the game.

**Supported APK SHA-256** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Languages

A **default build from source** supports the game’s seven original languages — English, French, German, Spanish, Italian, Japanese, and Brazilian Portuguese.

The **Windows version on the Releases page** also includes Simplified Chinese (简体中文), Traditional Chinese (繁體中文), Korean (한국어), Russian (Русский), and Turkish (Türkçe), bringing the total to 12. Updates preserve your language preference.

Choose a language under **Options → General** and click **OK**.

## 💾 Saves and settings

Before updating, back up the `userdata` folder in the same directory as the executable.

| File | Contents |
| --- | --- |
| `Gangstar2.sav` | Progress saved at checkpoints |
| `Gangstar2.preferences` | Language and in-game preferences |
| `pc-settings.ini` | Display and graphics settings |

The game saves screenshots and logs (`run.log` and `run.csv`) in the game folder. It can recreate the `cache` folder if needed.

## 🎮 Controls

| Action | Control |
| --- | --- |
| Move or drive | WASD or arrow keys |
| Look around / aim | Move the mouse / hold the right mouse button |
| Attack | Left mouse button or Space |
| Switch weapons | Scroll the mouse wheel when the scope is off |
| Zoom in or out with the scope | Scroll the mouse wheel |
| Enter or exit a vehicle | F |
| Enter a shop | Walk to the yellow marker and press E |
| Use the minimap or radio | Hold Alt while clicking or dragging |
| Map / skip / confirm | Tab / Backspace / Enter |
| Toggle borderless fullscreen / save a BMP screenshot | F11 / F12 |

Hold the right mouse button to aim. Aim assist favors nearby targets that are visible in the center of the screen. Release the button to break the lock.

When you’re on foot, your aim can also lock onto a nearby enemy when you attack with the left mouse button or Space. The lock stays active even if you stop attacking or move the mouse. To break the lock, press and release the right mouse button.

Close the window to quit.

## 🖥️ Display and graphics

| Menu | Settings (defaults in bold) |
| --- | --- |
| Display | 720p, 1080p, **1440p**, 2160p · 30 or **60 FPS** · **Windowed** · **VSync off** |
| Graphics | **SMAA High** · **16× AF** · **6× draw distance** · **2× traffic and pedestrian density** |
| Advanced | XeSS **OFF** / Quality (1.5×) / Balanced (1.7×) / Performance (2×) · All three effects **off** |

When upscaling is on, the anti-aliasing setting is locked and the HUD stays at the output resolution.

All three effects work at native resolution and with XeSS.

- **Global Illumination (SSGI)** simulates light bouncing between nearby surfaces. A bright wall can tint the pavement beside it. The tint fades as the wall leaves the screen. With Enhanced Shadows on, shaded surfaces reflect less light and the soft, cool light from the sky becomes more noticeable.
- **Enhanced Shadows** combines dynamic shadows from buildings, trees, people and cars with contact shading (GTAO) at feet, tires and corners. If you previously enabled Ambient Occlusion, both effects are now on and may increase GPU load.
- **Enhanced Reflections** — Car paint and windows reflect the surroundings as the camera moves. Nearby water reflects objects visible on screen, and ripples distort their reflections.

<details>
<summary>Launch options for a single session</summary>

`--fps 30`, `--draw-distance 1` to `12`, `--traffic 1` to `4`, `--pedestrians 1` to `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Build from source

You’ll need the Visual Studio C++ build tools for x64 with C++20 support, a Windows SDK that includes `fxc.exe` and `rc.exe`, and Python 3.10 or later (tested with 3.12). Follow the installation steps above to set up `GameFiles` in the repository root, then run these commands in PowerShell.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>XeSS SDK and build options</summary>

By default, the game renders at native resolution. To enable upscaling, put the official Intel XeSS SDK and its license notices in the folder below and run `.\Build.ps1 -SdkRoot .\sdk`.

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python` selects the interpreter.
- Use `-HostOnly` if you’ve changed only the C++ host since the last full build. If you’ve changed the code translator, rebuild the entire project.
- `-RebuildLanguages` reads the private translation spreadsheets in `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) and the files `SourceHanSans.ttc` and `Rubik-VariableFont_wght.ttf` under `Fonts/` in the SDK root. Use `-RebuildChinese` to rebuild only the Simplified and Traditional Chinese language packs.
- `-Release` requires the XeSS SDK and all five local language packs. It validates the packs and saves the ZIP with all 12 languages to `Release`.
- To test the translator, install `unicorn==2.1.4` in the virtual environment and run `.\.venv\Scripts\python.exe tools\check_lift.py`. The test runs the original ARM and Thumb code and its x64 translation, then compares the results.

If you already keep the APK and the `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` data folder in `../GangstarWCH-Android`, you can continue using that layout.

</details>

## 🧩 Compatibility

At build time, the translator converts ARM and Thumb instructions from the game's Android library (version 3.1.2) to x64. The Windows host uses Direct3D 12, XAudio2 and Media Foundation. The game’s Android store, billing, analytics, and web services are disabled. We haven’t tested the entire story or every GPU configuration.

## ⚖️ License

**The [MIT License](LICENSE) covers only this project's original compatibility layer code**, including the Windows host, code translator and platform adapters.

It grants no rights to the APK, data pack, original or translated game code, icon, artwork, fonts or localized game text. [Third-party components](THIRD_PARTY_NOTICES.md) retain their own licenses. The ZIP includes `LICENSE` and `licenses/`.

This unofficial project is independent of Gameloft.
