# Gangstar WCH for Windows x64

An unofficial compatibility layer for **Gangstar West Coast Hustle HD 3.1.2**. The Windows host uses Direct3D 12, XAudio2 and Media Foundation. Supply your own authorized Android APK and extracted data pack. Keep both in place after installation.

## Play the portable build

1. Extract the whole Windows x64 release ZIP into a writable folder. Leave the DLLs beside `GangstarWCH.exe`.
2. Put **one unmodified 3.1.2 APK** in `GameFiles`. Its name does not matter.
3. Copy the contents of the matching data pack into `GameFiles\Data`. You should see `newmenu_mahesh123.swf` and `intro.mp4` directly inside it.
4. Run `GangstarWCH.exe`. The first launch prepares the PC menu and language resources locally.

```text
GangstarWCH.exe
GameFiles/
  your-copy.apk
  Data/
    newmenu_mahesh123.swf
    intro.mp4
    ...all remaining data files...
```

The release targets Windows 10/11 x64 and a Direct3D 12 GPU. It includes the Windows runtimes for DLSS, FSR 3 and XeSS. You can play without installing a compiler or Python. The APK SHA-256 for this release is `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`. An unopened OBB archive will not work. Keep the extracted files together.

**Languages.** The full release includes Simplified and Traditional Chinese alongside the original seven languages. In **Options → General**, move left once from English for Traditional Chinese or twice for Simplified Chinese. Click **OK** to save.

**Save data.** Back up `userdata` next to the EXE before upgrading. `Gangstar2.sav` contains progress, `Gangstar2.preferences` holds in-game preferences and `pc-settings.ini` holds display and graphics settings. The game saves at checkpoints. The `cache` directory can be rebuilt. Screenshots and `run.log`, `run.csv` and diagnostic files stay in the game folder. Use `--verify-files` to check the APK and prepare resources without launching the renderer.

## Controls

| Action | Control |
| --- | --- |
| Move and drive | WASD or arrow keys |
| Look, aim, attack | Move mouse, hold right mouse, left mouse or Space |
| Switch weapon / adjust scope | Wheel, or Q outside the scope |
| Enter or leave a vehicle | F |
| Interact with HUD or radio | Hold Alt and click or drag |
| Open map, skip, confirm | Tab, Backspace, Enter |
| Toggle borderless fullscreen, save BMP | F11, F12 |

Right-click aiming prioritizes nearby visible targets in the center of the screen. Hold Alt to use the radio's power, station and volume controls or click the minimap. Close the window to exit.

## Display and graphics

| Menu | Choices and defaults |
| --- | --- |
| Display | 720p, 1080p, **1440p**, 2160p. Windowed by default, VSync off, **60 FPS** or 30 FPS. |
| Graphics | **SMAA High**, **16× AF**, **6× draw distance**, **2× traffic and pedestrians**. Each can be reduced to stock behavior. |
| Advanced | Super resolution and frame generation start off. Select a supported backend independently for each. Quality defaults to Quality, multiplier to 2×. |

The FPS cap controls the base render rate. Interpolated frames do not advance the game clock. Available features depend on the GPU, driver and Windows configuration. The HUD stays at output resolution. Selecting an upscaler locks the AA setting until you turn upscaling off.

Temporary overrides include `--fps 30`, `--draw-distance 1` through `12`, `--traffic 1` through `4`, `--pedestrians 1` through `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute` and `--trace`.

## Build from source

Use x64 Visual Studio C++ tools with C++20 and a Windows SDK containing `fxc.exe` and `rc.exe`. Python 3.12 is tested. Put your APK and extracted data under `GameFiles` at the repository root using the same layout as above. For existing developer workspaces, the sibling `GangstarWCH-Android` directory and `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` data folder are also recognized.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

The default source build works with native rendering and the original seven languages. Supply the three graphics SDKs in a single directory and pass `-SdkRoot` to enable their providers. Use each SDK's official distribution and retain its notices.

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

## Compatibility

The translator targets the original 3.1.2 ARM library. At startup the Windows host checks the APK and reconstructs the game image in memory. Android store, billing, analytics and web integrations are offline. Full story progression and all GPU combinations remain unverified.

## License

**The [MIT License](LICENSE) applies only to the original compatibility layer code written by this project's contributors.** This includes our Windows host, translation tools and platform adapters.

The game remains the property of its respective rights holders. The MIT license grants no rights to the APK, data pack, original game code, translated x64 game instructions, game icon, artwork, fonts or localized game text. Players must supply their own authorized APK and data pack.

Third-party libraries, graphics SDKs and runtime binaries retain their own licenses. See [Third-party notices](THIRD_PARTY_NOTICES.md) for component-specific terms. The portable ZIP includes the project license in `LICENSE` and third-party notices in `licenses/`.

This independent project has no affiliation with Gameloft.
