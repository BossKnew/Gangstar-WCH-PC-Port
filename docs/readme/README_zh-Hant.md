<div align="center">

<img src="../icon.png" alt="Gangstar: West Coast Hustle 遊戲圖示" width="120" height="120">

# 孤膽車神：西海岸風雲 PC 版

**在 Windows 上用滑鼠和鍵盤重溫這款經典遊戲。**

[![PC 版本資訊](https://img.shields.io/badge/release-v2.1.1-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/tag/v2.1.1)
[![平台 – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![授權條款 – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | [Português](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | **[繁體中文](README_zh-Hant.md)**

<img src="../gwch-04.webp" alt="遊戲主選單" width="49%"> <img src="../gwch-03.webp" alt="主角站在沙灘上的汽車旁，身後是棧橋和摩天輪" width="49%">

</div>

> [!NOTE]
> **特別感謝** [@jessicanataliagta](https://github.com/jessicanataliagta) 和 [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) 的所有貢獻者。他們的成果為這次 PC 移植提供了寶貴的參考。

## ✨ 主要特色

- 最高支援 **4K 解析度和 60 FPS**，可調整繪製距離、車流量和行人密度。
- **全域光照（SSGI）** 模擬光線反彈，讓路面染上鄰近牆面的顏色。
- **增強陰影** 為建築、樹木、人物與車輛加入動態投影，並在腳底與輪胎下方呈現柔和的接觸陰影（GTAO）。
- **增強反射** 讓車漆與車窗上的倒影隨視角變化，水中倒影隨波紋搖曳。
- 在支援的硬體上，可選用 **XeSS** 進行超解析度算繪。
- 免安裝版已包含所需的圖形執行階段元件，無須安裝開發工具即可遊玩。

<a name="requirements"></a>

## 💻 系統需求

- Windows 10 或 11（x64）及支援 Direct3D 12 的顯示卡。
- 請自行準備合法取得的 Android 版 **Gangstar: West Coast Hustle HD 3.1.2**。ZIP 壓縮檔不含原版 APK 和遊戲資料檔。

## 📦 安裝

1. 從 [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) 下載 Windows x64 版 ZIP 壓縮檔，將所有檔案解壓縮到有寫入權限的資料夾。請將 `libxess.dll` 和 `GangstarWCH.exe` 放在同一個資料夾中。
2. 將包含原版 `lib/armeabi/libsanangeles.so` 的 3.1.2 APK 放入 `GameFiles` 內任意位置（檔名、子資料夾及是否重新簽章或重新打包皆不限）。
3. 將遊戲資料檔解壓縮後放入 `GameFiles` 內任意位置。遊戲會自動尋找資料檔，支援任意層級的巢狀資料夾和非英文資料夾，例如 `GameFiles\gameloft\games\gangstar` 或 `GameFiles\資料包\Gangstar-OBB`。
4. 執行 `GangstarWCH.exe`。每次啟動遊戲都會讀取 APK 和解壓縮後的檔案，請勿移動這些檔案。

<details>
<summary>驗證遊戲檔案</summary>

在遊戲資料夾中執行 `.\GangstarWCH.exe --verify-files`，即可驗證 APK 中的核心程式庫，並建立選單和語言檔案的快取，無須啟動遊戲。

**適用 `lib/armeabi/libsanangeles.so` 的 SHA-256 雜湊值** `fc019e42640be08f54c8689bc7539011fd003db65a29ab37b46c24ed679384a2`

</details>

## 🌐 遊戲語言

**從原始碼自行建置時**，預設支援原作的七種語言，分別為英文、法文、德文、西班牙文、義大利文、日文和巴西葡萄牙文。

**從 Releases 下載的 Windows 版**還支援簡體中文、繁體中文、韓文（한국어）、俄文（Русский）和土耳其文（Türkçe），共 12 種語言。更新後會保留先前選擇的語言。

開啟 **Options → General**，選擇語言後點選 **OK** 儲存設定。若要從 **English** 切換到**繁體中文**，請先點選四次向左箭頭，再點選 **OK**。

## 💾 存檔與設定

更新遊戲前，請先備份 `userdata` 資料夾。這個資料夾和遊戲執行檔位於同一個目錄下。

| 檔案 | 內容 |
| --- | --- |
| `Gangstar2.sav` | 抵達檢查點時儲存的遊戲進度 |
| `Gangstar2.preferences` | 語言與遊戲偏好設定 |
| `pc-settings.ini` | 顯示與圖形設定 |

遊戲截圖和記錄檔（`run.log`、`run.csv`）都會儲存在遊戲資料夾中。如有需要，遊戲會自動重建 `cache` 資料夾。

## 🎮 操作方式

| 動作 | 操作方式 |
| --- | --- |
| 移動或駕駛 | WASD 或方向鍵 |
| 調整視角 / 瞄準 | 移動滑鼠 / 按住滑鼠右鍵 |
| 攻擊 | 滑鼠左鍵或空白鍵 |
| 切換武器 | 未使用瞄準鏡時轉動滑鼠滾輪 |
| 調整瞄準鏡倍率 | 轉動滑鼠滾輪 |
| 上下車 | F |
| 進入商店 | 走到黃色標記處，按 E 鍵 |
| 操作小地圖或電台 | 按住 Alt 並用滑鼠點選或拖曳 |
| 開啟地圖 / 跳過 / 確認 | Tab / Backspace / Enter |
| 切換無邊框全螢幕 / 儲存 BMP 格式截圖 | F11 / F12 |

按住滑鼠右鍵瞄準，放開即可解除鎖定。輔助瞄準會優先鎖定螢幕中央附近、距離較近且未受遮擋的目標。

步行時，使用滑鼠左鍵或空白鍵攻擊，也可能自動鎖定附近的敵人。即使停止攻擊或移動滑鼠，仍會鎖定該目標。若要解除鎖定，請按下滑鼠右鍵再放開。

關閉視窗即可離開遊戲。

## 🖥️ 顯示與圖形

| 選單 | 選項（預設值以粗體標示） |
| --- | --- |
| 顯示 | 720p、1080p、**1440p**、2160p · 30 或 **60 FPS** · **視窗模式** · **關閉垂直同步** |
| 圖形 | **SMAA 高** · **非等向性過濾 16×** · **繪製距離 6×** · **NPC 密度（車輛與行人）2×** |
| 進階 | XeSS **關閉** / 品質（1.5×）/ 平衡（1.7×）/ 效能（2×） · 三項畫面效果預設為**開啟** |

開啟超解析度後，便無法調整反鋸齒設定，遊戲介面仍會以輸出解析度顯示。

在 **選項 → 進階** 中可個別開關這三項效果，原生解析度與 XeSS 模式皆支援。

若舊版已開啟環境光遮蔽，更新後會自動開啟增強陰影，顯示卡負載可能增加。

<details>
<summary>僅適用於本次啟動的參數</summary>

`--fps 30`、`--draw-distance 1` 至 `12`、`--traffic 1` 至 `4`、`--pedestrians 1` 至 `4`、`--haze off|light|medium|strong`、`--af off|2|4|8|16`、`--no-smaa`、`--skip-intro`、`--mute`、`--trace`。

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
<summary>XeSS SDK 與建置選項</summary>

遊戲預設以原生解析度算繪。若要啟用超解析度，請將 Intel XeSS 官方 SDK 及其授權聲明放入下列資料夾，再執行 `.\Build.ps1 -SdkRoot .\sdk`。

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python` 可指定直譯器。
- 如果上次完整建置後只修改了 C++ 主程式，可以使用 `-HostOnly`。若修改了轉譯器，則須重新建置整個專案。
- `-RebuildLanguages` 會讀取 `localization/` 下的五份非公開翻譯表（`strings`、`strings-TW`、`strings-KO`、`strings-RU`、`strings-TR`），以及 SDK 根目錄下 `Fonts/` 中的 `SourceHanSans.ttc` 和 `Rubik-VariableFont_wght.ttf`。使用 `-RebuildChinese` 可單獨重建簡體與繁體中文語言套件。
- `-Release` 需要 XeSS SDK 和五個本機語言套件。指令碼會驗證語言套件，並在 `Release` 目錄中產生包含 12 種語言的 ZIP 壓縮檔。
- 若要測試轉譯器，請在虛擬環境中安裝 `unicorn==2.1.4`，再執行 `.\.venv\Scripts\python.exe tools\check_lift.py`。測試程式會分別執行原本的 ARM 和 Thumb 程式碼，以及轉譯後的 x64 程式碼，再比對兩者的執行結果。

如果 `../GangstarWCH-Android` 中已有 APK 和 `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` 資料夾，可沿用原有的目錄結構。

</details>

## 🧩 相容性

建置時，轉譯器會將 Android 版遊戲（3.1.2）程式庫中的 ARM 和 Thumb 指令轉譯為 x64 指令。Windows 主程式使用 Direct3D 12、XAudio2 和 Media Foundation。Android 版的商店、付款、統計分析及網路服務均已停用。測試尚未涵蓋全部劇情及所有顯示卡配置。

## ⚖️ 授權條款

**[MIT 授權條款](../../LICENSE) 僅適用於本專案原創的相容層程式碼**，包括 Windows 主程式、程式碼轉譯器及平台介接程式。

此授權不涵蓋 APK、遊戲資料檔、遊戲原始程式碼及其轉譯結果、圖示、美術素材、字型或在地化遊戲文字。[第三方元件](../../THIRD_PARTY_NOTICES.md) 沿用各自的授權條款。ZIP 壓縮檔內附 `LICENSE` 檔案和 `licenses/` 資料夾。

本專案為非官方移植，與 Gameloft 無隸屬關係。
