<div align="center">

<img src="../icon.png" alt="Gangstar: West Coast Hustle のアイコン" width="120" height="120">

# ギャングスター：West Coast Hustle PC 版

**Windows でよみがえるあの名作を、マウスとキーボードで楽しもう。**

[![PC 版のバージョン](https://img.shields.io/badge/release-v2.0.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![対応環境 – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![ライセンス – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | [Français](README_fr.md) | **[日本語](README_ja.md)** | [한국어](README_ko.md) | [Português](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-04.webp" alt="メインメニュー" width="49%"> <img src="../gwch-03.webp" alt="桟橋と観覧車を背景に、砂浜に停めた車の横に立つ主人公" width="49%">

</div>

> [!NOTE]
> **謝辞**　PC への移植にあたり、[@jessicanataliagta](https://github.com/jessicanataliagta) さんと [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) の開発に携わった皆さんの成果を参考にしました。心より感謝します。

## ✨ 主な特徴

- **最大 4K・60 FPS** でプレイできます。描画距離や交通量、歩行者の密度も調整できます。
- **オプション → 上級設定** で、影の強調、間接光、映り込みの強調を個別にオンにできます。
- 対応環境では、アップスケーリングに **XeSS** を選べます。
- 配布版には必要なグラフィックスランタイムが含まれているので、開発ツールをインストールせずに遊べます。

<a name="requirements"></a>

## 💻 動作環境

- Windows 10 または 11（x64）と、Direct3D 12 に対応した GPU。
- 正規に入手した Android 版 **Gangstar: West Coast Hustle HD 3.1.2** が必要です。配布用の ZIP ファイルには、元の APK やゲームデータは含まれていません。

## 📦 インストール

1. [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) から Windows x64 用の ZIP をダウンロードし、書き込み可能なフォルダーに展開します。`libxess.dll` は `GangstarWCH.exe` と同じ場所に置いてください。
2. 改変していない APK ファイルを 1 つだけ `GameFiles` に入れます。ファイル名は自由に変更できます。
3. 同じバージョンのデータパックを `GameFiles\Data` またはその配下のサブフォルダーに展開します。ゲームが自動的にファイルを検出するため、`GameFiles\Data\gameloft\games\gangstar` などのフォルダー構成をそのまま使えます。
4. `GangstarWCH.exe` を実行します。起動するたびに APK と展開したデータを読み込むので、どちらも移動させないでください。

<details>
<summary>ゲームファイルの確認方法</summary>

ゲームのフォルダーで `.\GangstarWCH.exe --verify-files` を実行すると、ゲームを起動せずに APK を検証し、メニューファイルと言語ファイルをキャッシュできます。

**対応 APK の SHA-256** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 対応言語

**ソースコードから既定の設定でビルドした場合**は、原作と同じ 7 言語（英語、フランス語、ドイツ語、スペイン語、イタリア語、日本語、ポルトガル語〈ブラジル〉）に対応しています。

**Releases で配布している Windows 版**では、中国語（簡体字・繁体字）、韓国語（한국어）、ロシア語（Русский）、トルコ語（Türkçe）も選べます。対応言語は全 12 言語です。言語設定はアップデート後も引き継がれます。

**Options → General** を開き、言語を選んで **OK** をクリックします。

## 💾 セーブデータと設定

アップデートの前に、実行ファイルと同じ場所にある `userdata` フォルダーを丸ごとバックアップしてください。

| ファイル | 内容 |
| --- | --- |
| `Gangstar2.sav` | チェックポイントで保存された進行状況 |
| `Gangstar2.preferences` | 言語とゲーム内の設定 |
| `pc-settings.ini` | 画面とグラフィックスの設定 |

スクリーンショットとログ（`run.log`、`run.csv`）はゲームのフォルダーに保存されます。`cache` フォルダーは削除しても、次回起動時に再作成されます。

## 🎮 操作方法

| 操作 | キー・マウス操作 |
| --- | --- |
| 移動・運転 | WASD または方向キー |
| 視点を動かす / 照準を合わせる | マウスを動かす / マウスの右ボタンを押し続ける |
| 攻撃 | マウスの左ボタンまたはスペースキー |
| 武器を切り替える | スコープをのぞいていないときにマウスホイールを回す |
| スコープの倍率を調整する | マウスホイールを回す |
| 車に乗る / 降りる | F |
| 店に入る | 徒歩で黄色いマーカーまで移動し、E キーを押す |
| ミニマップやラジオを操作する | Alt を押しながらクリックまたはドラッグ |
| マップを開く / スキップ / 決定 | Tab / Backspace / Enter |
| ボーダーレス全画面表示の切り替え / BMP 形式でスクリーンショットを保存 | F11 / F12 |

マウスの右ボタンを押し続けて照準を合わせます。ボタンを離すとロックオンが解除されます。エイムアシストは、画面中央付近に見えているターゲットのうち、プレイヤーに近いものを優先します。

車に乗っていないときに、マウスの左ボタンやスペースキーで攻撃すると、近くの敵に自動でロックオンすることがあります。攻撃をやめたりマウスを動かしたりしても、ロックオンは解除されません。解除するにはマウスの右ボタンを一度押して離してください。

ゲームを終了するにはウィンドウを閉じてください。

## 🖥️ 画面とグラフィックス

| メニュー | 設定項目（太字は初期設定） |
| --- | --- |
| 画面 | 720p、1080p、**1440p**、2160p · 30 または **60 FPS** · **ウィンドウ表示** · **垂直同期オフ** |
| グラフィック | **SMAA 高** · **異方性フィルタリング 16 倍** · **描画距離 6 倍** · **車両と歩行者の密度 2 倍** |
| 上級設定 | XeSS **オフ** / 画質優先（1.5×） / バランス（1.7×） / 速度優先（2×） · 3 つの効果はすべて **オフ** |

アップスケーリングを有効にすると、アンチエイリアスの設定は変更できなくなります。HUD は引き続き出力解像度で表示されます。

次の 3 つの効果は、ネイティブ解像度でも XeSS 使用時でも利用できます。

- **間接光（SSGI）**は、近くの物体からの反射光と、空から差す青みがかった柔らかな光を再現します。明るい壁の色が足元の路面に映り、壁が画面の外に出るとその色が薄れます。「影の強調」もオンにすると、日陰では物体からの反射光が弱まり、空からの光がより目立ちます。
- **影の強調** は、建物や木、人物、車が落とす動的な影と、足元やタイヤの下、壁の隅などにできる接触影（GTAO）をまとめて切り替えます。以前「環境光の陰影（AO）」をオンにしていた場合は両方が有効になり、GPU の負荷が増えることがあります。
- **映り込みの強調** をオンにすると、車体や窓ガラスに映る景色が視点に合わせて変化します。近くの水面には画面内の景色が映り、波紋に合わせて揺らぎます。

<details>
<summary>今回の起動にのみ適用するオプション</summary>

`--fps 30`、`--draw-distance 1` ～ `12`、`--traffic 1` ～ `4`、`--pedestrians 1` ～ `4`、`--haze off|light|medium|strong`、`--af off|2|4|8|16`、`--no-smaa`、`--skip-intro`、`--mute`、`--trace`。

</details>

## 🛠️ ソースコードからのビルド

Visual Studio の x64 用 C++20 ビルドツール、`fxc.exe` と `rc.exe` を含む Windows SDK、Python 3.10 以降（3.12 で動作確認済み）が必要です。インストール手順に従ってリポジトリのルートに `GameFiles` を用意し、PowerShell で次のコマンドを実行します。

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>XeSS SDK とビルドオプション</summary>

既定の設定ではネイティブ解像度で描画します。アップスケーリングを有効にするには、Intel XeSS 公式 SDK とそのライセンス文書を次の構成で配置し、`.\Build.ps1 -SdkRoot .\sdk` を実行してください。

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python` で使用する Python インタープリターを指定します。
- `-HostOnly` は、前回のフルビルド以降に C++ 製の Windows ホストだけを変更した場合に使用します。コード変換ツールを変更した場合は、プロジェクト全体をビルドし直してください。
- `-RebuildLanguages` は `localization/` 内の非公開の翻訳データ（`strings`、`strings-TW`、`strings-KO`、`strings-RU`、`strings-TR`）と、SDK ルートの `Fonts/` にある `SourceHanSans.ttc`、`Rubik-VariableFont_wght.ttf` を読み込みます。中国語の簡体字版と繁体字版だけを再生成するには `-RebuildChinese` を使います。
- `-Release` には XeSS SDK と 5 つの追加言語パックが必要です。スクリプトが各パックを検証し、12 言語対応の ZIP を `Release` に出力します。
- 変換結果を検証するには、仮想環境に `unicorn==2.1.4` をインストールし、`.\.venv\Scripts\python.exe tools\check_lift.py` を実行します。ARM・Thumb のコードと変換後の x64 コードの実行結果を比較できます。

すでに `../GangstarWCH-Android` に APK とデータフォルダー `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` がある場合は、その構成を引き続き利用できます。

</details>

## 🧩 互換性

ビルド時に、Android 版 3.1.2 のライブラリに含まれる ARM 命令と Thumb 命令を x64 命令に変換します。Windows ホストは Direct3D 12、XAudio2、Media Foundation を使用します。Android のストア、課金、利用状況の分析、ウェブサービスは無効です。ストーリー全編を通しての動作や、すべての GPU 構成での動作はまだ確認できていません。

## ⚖️ ライセンス

**[MIT ライセンス](../../LICENSE) の適用対象は、このプロジェクトで独自に開発した互換レイヤーのコードに限られます。** Windows ホスト、コード変換ツール、各プラットフォーム向けのアダプターが対象です。

このライセンスは、APK、ゲームデータ、ゲームの元のコードと変換後のコード、アイコン、アートワーク、フォント、ゲーム内の翻訳テキストに関する権利を付与するものではありません。[サードパーティ製コンポーネント](../../THIRD_PARTY_NOTICES.md) にはそれぞれのライセンスが適用されます。配布用 ZIP には `LICENSE` ファイルと `licenses/` フォルダーが含まれています。

この移植版は、Gameloft とは無関係の非公式プロジェクトです。
