<div align="center">

<img src="docs/icon.png" alt="Gangstar: West Coast Hustle icon" width="120" height="120">

# Gangstar: West Coast Hustle for PC

**Play the classic game on Windows with a mouse and keyboard.**

[![PC version](https://img.shields.io/badge/release-v1.3.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Platform – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![License – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

**[English](README.md)** | [Deutsch](docs/readme/README_de.md) | [Español](docs/readme/README_es.md) | [Français](docs/readme/README_fr.md) | [日本語](docs/readme/README_ja.md) | [한국어](docs/readme/README_ko.md) | [Português (Brasil)](docs/readme/README_pt.md) | [Русский](docs/readme/README_ru.md) | [简体中文](docs/readme/README_zh-Hans.md) | [繁體中文](docs/readme/README_zh-Hant.md)

<img src="docs/gwch-01.jpg" alt="Main menu" width="49%"> <img src="docs/gwch-02.jpg" alt="Car on the pier with a Ferris wheel in the background" width="49%">

</div>

> [!NOTE]
> **Special thanks** to [@jessicanataliagta](https://github.com/jessicanataliagta) and the [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) contributors. Their work was a valuable reference for this port.

## ✨ Highlights

- Play at **up to 4K and 60 FPS** with adjustable draw distance, traffic and pedestrian density.
- Choose **FSR 3 or XeSS** independently for upscaling and frame generation on supported hardware.
- The portable build includes the graphics runtimes. No development tools required.

<a name="requirements"></a>

## 💻 System requirements

- Windows 10 or 11 (x64) and a GPU that supports Direct3D 12.
- Your own authorized copy of **Gangstar: West Coast Hustle HD 3.1.2** for Android. The ZIP excludes the original APK and data pack.

## 📦 Installation

1. Extract the Windows x64 ZIP from [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) into a writable folder. Keep the DLLs beside `GangstarWCH.exe`.
2. Put one unmodified APK in `GameFiles`. Any filename works.
3. Put the extracted data pack in `GameFiles\Data` or any subfolder. The game finds the files automatically, so you can keep folders such as `GameFiles\Data\gameloft\games\gangstar` intact.
4. Run `GangstarWCH.exe`. Keep the APK and extracted files in place for every launch.

<details>
<summary>Verify your game files</summary>

Run `.\GangstarWCH.exe --verify-files` in the game folder to check the APK and cache menu and language files without launching the game.

**Supported APK SHA-256** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Languages

The **default source build** supports the seven original languages — English, French, German, Spanish, Italian, Japanese and Brazilian Portuguese.

The **Windows ZIP from Releases** adds Simplified Chinese (简体中文), Traditional Chinese (繁體中文), Korean (한국어), Russian (Русский) and Turkish (Türkçe) for 12 languages in total. Your language selection carries over when you update.

Choose a language under **Options → General** and click **OK**.

## 💾 Saves and settings

Back up `userdata` beside the EXE before updating.

| File | Contents |
| --- | --- |
| `Gangstar2.sav` | Progress saved at checkpoints |
| `Gangstar2.preferences` | Language and in-game preferences |
| `pc-settings.ini` | Display and graphics settings |

Screenshots and logs (`run.log`, `run.csv`) stay in the game folder. The game can rebuild `cache`.

## 🎮 Controls

| Action | Control |
| --- | --- |
| Move or drive | WASD or arrow keys |
| Look / aim | Move the mouse / hold the right button |
| Attack | Left mouse button or Space |
| Switch weapons | Mouse wheel when not using the scope |
| Zoom with the scope | Mouse wheel |
| Enter or exit a vehicle | F |
| Enter a shop at its marker on foot | E |
| Use the minimap or radio | Hold Alt and click or drag |
| Map / skip / confirm | Tab / Backspace / Enter |
| Borderless fullscreen / BMP screenshot | F11 / F12 |

Hold the right mouse button to aim and release it to unlock. Aim assist favors nearby visible targets in the center of the screen.

On foot, attacking with the left mouse button or Space can also lock onto a nearby enemy. The lock stays on when you stop attacking or move the mouse. Press and release the right button to unlock.

Close the window to quit.

## 🖥️ Display and graphics

| Menu | Settings (defaults in bold) |
| --- | --- |
| Display | 720p, 1080p, **1440p**, 2160p · 30 or **60 FPS** · **Windowed** · **VSync off** |
| Graphics | **SMAA High** · **16× AF** · **6× draw distance** · **2× traffic and pedestrians** |
| Advanced | Upscaling and frame generation **off** · **Quality** preset · **2×** multiplier |

The FPS cap applies to rendered frames. Generated frames do not advance game time. Upscaling locks the anti-aliasing setting and keeps the HUD at output resolution.

<details>
<summary>Temporary launch options</summary>

`--fps 30`, `--draw-distance 1` to `12`, `--traffic 1` to `4`, `--pedestrians 1` to `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Build from source

Use Visual Studio x64 C++20 tools, a Windows SDK with `fxc.exe` and `rc.exe`, and Python 3.10+ (tested with 3.12). Set up `GameFiles` at the repository root as above, then run these commands in PowerShell.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>Graphics SDKs and build options</summary>

The default build renders at native resolution. To enable upscaling and frame generation, put the official SDKs and their notices in these folders and run `.\Build.ps1 -SdkRoot .\sdk`.

```text
sdk/
  FidelityFX-SDK-2.4.0/
  XeSS-SDK-3.0.2/
```

- `-Python` selects the interpreter.
- Use `-HostOnly` if only the C++ host changed since the last full build. Rebuild everything after translator changes.
- `-RebuildLanguages` reads the private sheets in `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) and the files `SourceHanSans.ttc` and `Rubik-VariableFont_wght.ttf` under `Fonts/` in the SDK root. Use `-RebuildChinese` to regenerate just the Chinese pair.
- `-Release` requires both SDKs and all five local packs. It validates the packs and writes the 12-language ZIP to `Release`.
- To test the translator, install `unicorn==2.1.4` in the virtual environment and run `.\.venv\Scripts\python.exe tools\check_lift.py`. The test compares ARM and Thumb code with its x64 translation.

Existing workspaces can also use `../GangstarWCH-Android` with the APK and the `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` data folder.

</details>

## 🧩 Compatibility

At build time, the translator converts ARM and Thumb instructions from the game's Android library (version 3.1.2) to x64. The Windows host uses Direct3D 12, XAudio2 and Media Foundation. Android store, billing, analytics and web services are offline. Testing has not covered the entire story or every GPU configuration.

## ⚖️ License

**The [MIT License](LICENSE) covers only this project's original compatibility layer code**, including the Windows host, code translator and platform adapters.

It grants no rights to the APK, data pack, original or translated game code, icon, artwork, fonts or localized game text. [Third-party components](THIRD_PARTY_NOTICES.md) retain their own licenses. The ZIP includes `LICENSE` and `licenses/`.

This unofficial project is independent of Gameloft.
