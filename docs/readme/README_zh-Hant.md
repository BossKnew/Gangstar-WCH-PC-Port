<div align="center">

<img src="../icon.png" alt="Gangstar: West Coast Hustle 遊戲圖示" width="120" height="120">

# 孤膽車神：西海岸行動 PC 版

**在 Windows 上用滑鼠和鍵盤重溫這款經典遊戲。**

[![PC 版版本號](https://img.shields.io/badge/release-v1.3.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![平台 – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![授權條款 – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | [Português (Brasil)](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | **[繁體中文](README_zh-Hant.md)**

<img src="../gwch-01.jpg" alt="遊戲主選單" width="49%"> <img src="../gwch-02.jpg" alt="海邊棧橋上的汽車與遠處的摩天輪" width="49%">

</div>

> [!NOTE]
> **特別感謝** [@jessicanataliagta](https://github.com/jessicanataliagta) 和 [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) 的所有貢獻者。他們的成果為這次 PC 移植提供了寶貴的參考。

## ✨ 主要特色

- 最高支援 **4K 解析度和 60 FPS**，可調整繪製距離、車流量和行人密度。
- 硬體支援時，可分別為超解析度和幀生成選用 **FSR 3 或 XeSS**。
- 免安裝版已附上所需的圖形執行階段程式庫，無須安裝開發工具即可遊玩。

<a name="requirements"></a>

## 💻 系統需求

- Windows 10 或 11（x64）及支援 Direct3D 12 的顯示卡。
- 請自行準備合法取得的 Android 版 **Gangstar: West Coast Hustle HD 3.1.2**。ZIP 壓縮檔不含原版 APK 和資料包。

## 📦 安裝

1. 從 [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) 下載 Windows x64 版 ZIP，將所有檔案解壓縮至有寫入權限的資料夾。請將 DLL 檔案保留在與 `GangstarWCH.exe` 相同的資料夾中。
2. 將一個未經修改的 APK 放入 `GameFiles`。檔名不限，請只放一個 APK。
3. 將資料包解壓縮至 `GameFiles\Data` 或其下的任一子資料夾。遊戲會自動尋找檔案，因此可以保留 `GameFiles\Data\gameloft\games\gangstar` 等原有的資料夾結構。
4. 執行 `GangstarWCH.exe`。每次啟動遊戲都需要讀取 APK 和解壓縮後的檔案，請將它們保留在原處。

<details>
<summary>驗證遊戲檔案</summary>

在遊戲資料夾中執行 `.\GangstarWCH.exe --verify-files`，即可驗證 APK 並建立選單和語言檔案的快取，無須啟動遊戲。

**適用 APK 的 SHA-256 雜湊值** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 遊戲語言

**以預設選項建置的原始碼版本**支援遊戲原有的七種語言，分別為英語、法語、德語、西班牙語、義大利語、日語和巴西葡萄牙語。

**Releases 中的 Windows 版 ZIP** 另支援簡體中文、繁體中文、韓語、俄語和土耳其語，共 12 種語言。更新後會保留先前選擇的語言。

在 **Options → General** 中選擇語言，再按一下 **OK** 儲存。

## 💾 存檔與設定

更新前，請先備份與執行檔位於同一目錄的 `userdata` 資料夾。

| 檔案 | 內容 |
| --- | --- |
| `Gangstar2.sav` | 抵達檢查點時儲存的遊戲進度 |
| `Gangstar2.preferences` | 語言與遊戲偏好設定 |
| `pc-settings.ini` | 顯示與圖形設定 |

螢幕擷取畫面和記錄檔（`run.log`、`run.csv`）都會儲存在遊戲資料夾中。遊戲可自動重建 `cache`。

## 🎮 操作方式

| 動作 | 操作方式 |
| --- | --- |
| 移動或駕駛 | WASD 或方向鍵 |
| 轉動視角 / 瞄準 | 移動滑鼠 / 按住滑鼠右鍵 |
| 攻擊 | 滑鼠左鍵或空白鍵 |
| 切換武器 | 未使用瞄準鏡時捲動滑鼠滾輪 |
| 調整瞄準鏡倍率 | 滑鼠滾輪 |
| 上下車 | F |
| 步行至商店標記處後進入商店 | E |
| 操作小地圖或電台 | 按住 Alt 並用滑鼠點選或拖曳 |
| 開啟地圖 / 跳過 / 確認 | Tab / Backspace / Enter |
| 切換無邊框全螢幕 / 擷取 BMP 畫面 | F11 / F12 |

按住滑鼠右鍵瞄準，放開即可解除鎖定。輔助瞄準會優先鎖定螢幕中央附近、距離較近且未受遮擋的目標。

步行時，按滑鼠左鍵或空白鍵攻擊也可能鎖定附近的敵人。停止攻擊或移動滑鼠後，目標仍會保持鎖定。按下再放開滑鼠右鍵即可解除鎖定。

關閉視窗即可退出遊戲。

## 🖥️ 顯示與圖形

| 選單 | 選項（預設值以粗體標示） |
| --- | --- |
| 顯示 | 720p、1080p、**1440p**、2160p · 30 或 **60 FPS** · **視窗模式** · **關閉垂直同步** |
| 圖形 | **SMAA 高** · **16× 非等向性過濾** · **6× 繪製距離** · **2× 車輛與行人密度** |
| 進階 | 超解析度和幀生成預設為**關閉** · **品質**模式 · 幀生成倍率 **2×** |

FPS 上限只適用於實際算繪的畫格。額外生成的畫格不會加快遊戲內的時間。啟用超解析度後，反鋸齒設定會鎖定，遊戲介面仍以輸出解析度顯示。

<details>
<summary>僅本次啟動有效的參數</summary>

`--fps 30`, `--draw-distance 1` 至 `12`, `--traffic 1` 至 `4`, `--pedestrians 1` 至 `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ 從原始碼建置

請準備支援 C++20 的 Visual Studio x64 建置工具、含 `fxc.exe` 和 `rc.exe` 的 Windows SDK，以及 Python 3.10 以上版本（已用 3.12 測試）。依照上述安裝步驟在儲存庫根目錄準備好 `GameFiles`，再於 PowerShell 中執行下列命令。

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>圖形 SDK 與建置選項</summary>

預設建置的版本會以原生解析度算繪。若要啟用超解析度和幀生成，請將兩套官方 SDK 及各自的授權聲明放入下列資料夾，再執行 `.\Build.ps1 -SdkRoot .\sdk`。

```text
sdk/
  FidelityFX-SDK-2.4.0/
  XeSS-SDK-3.0.2/
```

- `-Python` 可指定直譯器。
- 若自上次完整建置後只修改過 C++ 主程式，可使用 `-HostOnly`。修改轉譯器後須重新完整建置。
- `-RebuildLanguages` 會讀取 `localization/` 下的五份非公開翻譯表（`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`），以及 SDK 根目錄下 `Fonts/` 中的 `SourceHanSans.ttc` 和 `Rubik-VariableFont_wght.ttf`。使用 `-RebuildChinese` 可單獨重建簡體與繁體中文語言包。
- `-Release` 需要兩套 SDK 和五個本機語言包。指令碼會驗證語言包，並在 `Release` 目錄中產生包含 12 種語言的 ZIP 壓縮檔。
- 若要測試轉譯器，請在虛擬環境中安裝 `unicorn==2.1.4`，再執行 `.\.venv\Scripts\python.exe tools\check_lift.py`。測試會比對 ARM 和 Thumb 原始程式碼與轉譯後的 x64 程式碼的執行結果。

如果 `../GangstarWCH-Android` 中已有 APK 和 `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` 資料夾，可沿用原有的目錄結構。

</details>

## 🧩 相容性

建置時，轉譯器會將 Android 版遊戲（3.1.2）程式庫中的 ARM 和 Thumb 指令轉譯為 x64 指令。Windows 主程式使用 Direct3D 12、XAudio2 和 Media Foundation。Android 商店、付款、統計分析和網路服務均已停用。測試尚未涵蓋全部劇情及所有顯示卡組態。

## ⚖️ 授權條款

**[MIT 授權條款](../../LICENSE) 僅適用於本專案原創的相容層程式碼**，包括 Windows 主程式、程式碼轉譯器及平台介接程式。

此授權不涵蓋 APK、資料包、遊戲原始程式碼及其轉譯結果、圖示、美術素材、字型或在地化遊戲文字。[第三方元件](../../THIRD_PARTY_NOTICES.md) 沿用各自的授權條款。ZIP 壓縮檔內附 `LICENSE` 檔案和 `licenses/` 資料夾。

本專案為非官方移植，與 Gameloft 無隸屬關係。
