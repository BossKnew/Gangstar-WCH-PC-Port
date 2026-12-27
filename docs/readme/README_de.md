<div align="center">

<img src="../icon.png" alt="Symbol von Gangstar: West Coast Hustle" width="120" height="120">

# Gangstar: West Coast Hustle für PC

**Spiele den Klassiker unter Windows mit Maus und Tastatur.**

[![PC-Version](https://img.shields.io/badge/release-v1.3.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Plattform – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![Lizenz – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | **[Deutsch](README_de.md)** | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | [Português (Brasil)](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-01.jpg" alt="Hauptmenü" width="49%"> <img src="../gwch-02.jpg" alt="Auto auf der Seebrücke mit Riesenrad im Hintergrund" width="49%">

</div>

> [!NOTE]
> **Besonderer Dank** gilt [@jessicanataliagta](https://github.com/jessicanataliagta) und allen, die an [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) mitgewirkt haben. Ihre Arbeit war eine wertvolle Hilfe bei dieser Portierung.

## ✨ Highlights

- Spiele mit **bis zu 4K und 60 FPS**. Sichtweite, Verkehrsdichte und Fußgängerdichte lassen sich anpassen.
- Auf unterstützter Hardware kannst du für Upscaling und Frame-Generierung unabhängig voneinander **FSR 3 oder XeSS** wählen.
- Die portable Version enthält die Grafiklaufzeitbibliotheken. Du brauchst keine Entwicklungswerkzeuge.

<a name="requirements"></a>

## 💻 Systemanforderungen

- Windows 10 oder 11 (x64) und eine Grafikkarte mit Direct3D-12-Unterstützung.
- Eine eigene, rechtmäßig erworbene Kopie von **Gangstar: West Coast Hustle HD 3.1.2** für Android. Die ZIP-Datei enthält weder die Original-APK noch das Datenpaket.

## 📦 Installation

1. Entpacke die Windows-x64-ZIP-Datei aus [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) in einen Ordner mit Schreibzugriff. Lass die DLLs im selben Ordner wie `GangstarWCH.exe`.
2. Lege genau eine unveränderte APK in `GameFiles` ab. Der Dateiname ist beliebig.
3. Entpacke das Datenpaket nach `GameFiles\Data` oder in einen beliebigen Unterordner. Das Spiel findet die Dateien automatisch. Ordnerstrukturen wie `GameFiles\Data\gameloft\games\gangstar` können erhalten bleiben.
4. Starte `GangstarWCH.exe`. Die APK und die entpackten Dateien müssen bei jedem Start am selben Ort liegen.

<details>
<summary>Spieldateien prüfen</summary>

Führe im Spielordner `.\GangstarWCH.exe --verify-files` aus, um die APK zu prüfen und die Menü- und Sprachdateien zwischenzuspeichern, ohne das Spiel zu starten.

**SHA-256 der unterstützten APK** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Sprachen

Der **Standardbuild aus dem Quellcode** unterstützt die sieben Originalsprachen Englisch, Französisch, Deutsch, Spanisch, Italienisch, Japanisch und brasilianisches Portugiesisch.

Die **Windows-ZIP-Datei aus Releases** bietet zusätzlich vereinfachtes und traditionelles Chinesisch, Koreanisch, Russisch und Türkisch, insgesamt also 12 Sprachen. Deine Auswahl bleibt bei Updates erhalten.

Wähle unter **Options → General** eine Sprache und klicke auf **OK**.

## 💾 Spielstände und Einstellungen

Sichere vor einem Update den Ordner `userdata` neben der EXE-Datei.

| Datei | Inhalt |
| --- | --- |
| `Gangstar2.sav` | An Kontrollpunkten gespeicherter Fortschritt |
| `Gangstar2.preferences` | Sprache und Spieleinstellungen |
| `pc-settings.ini` | Anzeige- und Grafikeinstellungen |

Screenshots und Protokolle (`run.log`, `run.csv`) liegen im Spielordner. Das Spiel kann `cache` neu erstellen.

## 🎮 Steuerung

| Aktion | Eingabe |
| --- | --- |
| Bewegen oder fahren | WASD oder Pfeiltasten |
| Umsehen / zielen | Maus bewegen / rechte Maustaste gedrückt halten |
| Angreifen | Linke Maustaste oder Leertaste |
| Waffe wechseln | Mausrad ohne aktives Zielfernrohr |
| Mit dem Zielfernrohr zoomen | Mausrad |
| Ein- oder aussteigen | F |
| Zu Fuß an der Markierung einen Laden betreten | E |
| Minikarte oder Radio bedienen | Alt gedrückt halten und klicken oder ziehen |
| Karte / überspringen / bestätigen | Tab / Rücktaste / Eingabetaste |
| Randloses Vollbild / BMP-Screenshot | F11 / F12 |

Halte zum Zielen die rechte Maustaste gedrückt. Lass sie los, um die Zielerfassung aufzuheben. Die Zielhilfe bevorzugt nahe, sichtbare Ziele in der Bildschirmmitte.

Zu Fuß kannst du auch beim Angriff mit der linken Maustaste oder der Leertaste einen Gegner in der Nähe erfassen. Das Ziel bleibt erfasst, wenn du den Angriff beendest oder die Maus bewegst. Drücke kurz die rechte Maustaste, um die Erfassung aufzuheben.

Schließe das Fenster, um das Spiel zu beenden.

## 🖥️ Anzeige und Grafik

| Menü | Einstellungen (Standardwerte fett) |
| --- | --- |
| Anzeige | 720p, 1080p, **1440p**, 2160p · 30 oder **60 FPS** · **Fenstermodus** · **VSync aus** |
| Grafik | **SMAA hoch** · **16× AF** · **6× Sichtweite** · **2× Verkehrs- und Fußgängerdichte** |
| Erweitert | Upscaling und Frame-Generierung **aus** · Voreinstellung **Qualität** · Faktor **2×** |

Das FPS-Limit gilt für gerenderte Bilder. Generierte Zwischenbilder beeinflussen die Spielzeit nicht. Bei aktivem Upscaling ist die Kantenglättung fest eingestellt. Das HUD bleibt in der Ausgabeauflösung.

<details>
<summary>Startoptionen für eine Sitzung</summary>

`--fps 30`, `--draw-distance 1` bis `12`, `--traffic 1` bis `4`, `--pedestrians 1` bis `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Aus dem Quellcode kompilieren

Du benötigst die x64-Buildtools für C++20 aus Visual Studio, ein Windows SDK mit `fxc.exe` und `rc.exe` sowie Python ab 3.10 (getestet mit 3.12). Richte `GameFiles` wie oben beschrieben im Stammverzeichnis des Repositorys ein und führe diese Befehle in PowerShell aus.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>Grafik-SDKs und Buildoptionen</summary>

Standardmäßig rendert das Spiel in nativer Auflösung. Für Upscaling und Frame-Generierung lege die offiziellen SDKs samt Lizenzhinweisen in den folgenden Ordnern ab und führe `.\Build.ps1 -SdkRoot .\sdk` aus.

```text
sdk/
  FidelityFX-SDK-2.4.0/
  XeSS-SDK-3.0.2/
```

- `-Python` legt den Interpreter fest.
- Verwende `-HostOnly`, wenn sich seit dem letzten vollständigen Build nur der C++-Host geändert hat. Änderungen am Übersetzer erfordern einen vollständigen Build.
- `-RebuildLanguages` liest die privaten Tabellen in `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) sowie `SourceHanSans.ttc` und `Rubik-VariableFont_wght.ttf` aus `Fonts/` im SDK-Stammverzeichnis. `-RebuildChinese` erstellt nur die beiden chinesischen Sprachpakete neu.
- `-Release` benötigt beide SDKs und alle fünf lokalen Sprachpakete. Das Skript prüft die Pakete und erstellt die ZIP-Datei mit 12 Sprachen in `Release`.
- Zum Testen des Übersetzers installiere `unicorn==2.1.4` in der virtuellen Umgebung und führe `.\.venv\Scripts\python.exe tools\check_lift.py` aus. Der Test vergleicht die Ausführung von ARM- und Thumb-Code mit der jeweiligen x64-Übersetzung.

In bestehenden Arbeitsumgebungen kannst du auch `../GangstarWCH-Android` mit der APK und dem Datenordner `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` verwenden.

</details>

## 🧩 Kompatibilität

Beim Build übersetzt der Codeübersetzer ARM- und Thumb-Befehle aus der Android-Bibliothek des Spiels (Version 3.1.2) in x64-Befehle. Der Windows-Host verwendet Direct3D 12, XAudio2 und Media Foundation. Android-Store, Abrechnung, Analyse- und Webdienste sind deaktiviert. Die Tests decken bislang nur einen Teil der Handlung und der GPU-Konfigurationen ab.

## ⚖️ Lizenz

**Die [MIT-Lizenz](../../LICENSE) gilt nur für den in diesem Projekt selbst entwickelten Code der Kompatibilitätsschicht**, einschließlich Windows-Host, Codeübersetzer und Plattformadaptern.

Sie gewährt keine Rechte an der APK, dem Datenpaket, dem ursprünglichen oder übersetzten Spielcode, dem Symbol, den Grafiken, den Schriftarten oder den lokalisierten Spieltexten. Für [Drittanbieterkomponenten](../../THIRD_PARTY_NOTICES.md) gelten eigene Lizenzen. Die ZIP-Datei enthält `LICENSE` und `licenses/`.

Dieses inoffizielle Projekt ist unabhängig von Gameloft.
