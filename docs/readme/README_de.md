<div align="center">

<img src="../icon.png" alt="Symbol von Gangstar: West Coast Hustle" width="120" height="120">

# Gangstar: West Coast Hustle für PC

**Spiele den Klassiker unter Windows mit Maus und Tastatur.**

[![PC-Version](https://img.shields.io/badge/release-v2.0.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Plattform – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![Lizenz – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | **[Deutsch](README_de.md)** | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | [Português](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-04.webp" alt="Hauptmenü" width="49%"> <img src="../gwch-03.webp" alt="Spielfigur neben einem Auto am Strand, dahinter die Seebrücke mit Riesenrad" width="49%">

</div>

> [!NOTE]
> **Besonderer Dank** gilt [@jessicanataliagta](https://github.com/jessicanataliagta) und allen, die an [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp) mitgewirkt haben. Ihre Arbeit war eine wertvolle Hilfe bei dieser Portierung.

## ✨ Highlights

- Spiele in **bis zu 4K bei 60 FPS**. Du kannst die Sichtweite, die Verkehrsdichte und die Anzahl der Fußgänger anpassen.
- Unter **Optionen → Erweitert** kannst du bessere Schatten, globale Beleuchtung und bessere Reflexionen einzeln einschalten.
- Mit kompatibler Hardware kannst du für Upscaling **XeSS** auswählen.
- Die portable Version enthält alle nötigen Grafikbibliotheken. Zum Spielen brauchst du keine Entwicklungswerkzeuge.

<a name="requirements"></a>

## 💻 Systemanforderungen

- Windows 10 oder 11 (x64) und eine Grafikkarte mit Direct3D-12-Unterstützung.
- Eine eigene, rechtmäßig erworbene Kopie von **Gangstar: West Coast Hustle HD 3.1.2** für Android. Die ZIP-Datei enthält weder die Original-APK noch das Datenpaket.

## 📦 Installation

1. Lade unter [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) die ZIP-Datei für Windows x64 herunter und entpacke sie in einen Ordner, in dem du Schreibrechte hast. Lass `libxess.dll` im selben Ordner wie `GangstarWCH.exe`.
2. Lege genau eine unveränderte APK in `GameFiles` ab. Der Dateiname ist beliebig.
3. Entpacke das Datenpaket in den Ordner `GameFiles\Data` oder in einen seiner Unterordner. Das Spiel findet die Dateien automatisch. Deshalb kannst du die ursprüngliche Ordnerstruktur wie etwa `GameFiles\Data\gameloft\games\gangstar` beibehalten.
4. Starte `GangstarWCH.exe`. Lass die APK und die entpackten Dateien an ihrem Platz. Das Spiel braucht sie bei jedem Start.

<details>
<summary>Spieldateien prüfen</summary>

Mit `.\GangstarWCH.exe --verify-files` kannst du im Spielordner die APK prüfen und die Menü- und Sprachdateien zwischenspeichern, ohne das Spiel zu starten.

**SHA-256 der unterstützten APK** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Sprachen

Wenn du **das Spiel mit den Standardeinstellungen kompilierst**, stehen dir die sieben Originalsprachen Englisch, Französisch, Deutsch, Spanisch, Italienisch, Japanisch und brasilianisches Portugiesisch zur Verfügung.

Die **Windows-Version unter Releases** unterstützt zusätzlich vereinfachtes und traditionelles Chinesisch, Koreanisch, Russisch und Türkisch. Damit stehen insgesamt 12 Sprachen zur Auswahl. Deine Spracheinstellung bleibt bei Updates erhalten.

Wähle unter **Options → General** eine Sprache und klicke auf **OK**.

## 💾 Spielstände und Einstellungen

Sichere vor dem Update den Ordner `userdata`. Du findest ihn im selben Verzeichnis wie die EXE-Datei.

| Datei | Inhalt |
| --- | --- |
| `Gangstar2.sav` | An Kontrollpunkten gespeicherter Fortschritt |
| `Gangstar2.preferences` | Sprache und Spieleinstellungen |
| `pc-settings.ini` | Anzeige- und Grafikeinstellungen |

Screenshots und Protokolldateien (`run.log` und `run.csv`) werden im Spielordner gespeichert. Das Spiel kann den Ordner `cache` bei Bedarf neu erstellen.

## 🎮 Steuerung

| Aktion | Eingabe |
| --- | --- |
| Bewegen oder fahren | WASD oder Pfeiltasten |
| Umsehen / zielen | Maus bewegen / rechte Maustaste gedrückt halten |
| Angreifen | Linke Maustaste oder Leertaste |
| Waffe wechseln | Mausrad drehen, solange du nicht durchs Zielfernrohr schaust |
| Zoom des Zielfernrohrs einstellen | Mausrad drehen |
| Ein- oder aussteigen | F |
| Einen Laden betreten | Zu Fuß zur gelben Markierung gehen und E drücken |
| Minikarte oder Radio bedienen | Alt gedrückt halten und klicken oder ziehen |
| Karte / überspringen / bestätigen | Tab / Rücktaste / Eingabetaste |
| Randloses Vollbild ein- oder ausschalten / Screenshot als BMP speichern | F11 / F12 |

Halte zum Zielen die rechte Maustaste gedrückt. Die Zielhilfe bevorzugt Ziele in deiner Nähe, die in der Bildschirmmitte zu sehen sind. Lass die Taste los, um die Zielerfassung aufzuheben.

Wenn du zu Fuß mit der linken Maustaste oder der Leertaste angreifst, kann die Zielhilfe automatisch einen Gegner in der Nähe erfassen. Das Ziel bleibt auch dann erfasst, wenn du nicht mehr angreifst oder die Maus bewegst. Drücke die rechte Maustaste und lass sie wieder los, um die Zielerfassung aufzuheben.

Schließe das Fenster, um das Spiel zu beenden.

## 🖥️ Anzeige und Grafik

| Menü | Einstellungen (Standardwerte fett) |
| --- | --- |
| Anzeige | 720p, 1080p, **1440p**, 2160p · 30 oder **60 FPS** · **Fenstermodus** · **VSync aus** |
| Grafik | **SMAA hoch** · **16× anisotrope Filterung** · **6-fache Sichtweite** · **doppelte Verkehrs- und Fußgängerdichte** |
| Erweitert | XeSS **Aus** / Qualität (1,5×) / Ausgewogen (1,7×) / Leistung (2×) · Alle drei Effekte **aus** |

Bei aktiviertem Upscaling lässt sich die Kantenglättung nicht ändern. Das HUD wird weiterhin in der Ausgabeauflösung angezeigt.

Alle drei Effekte funktionieren sowohl bei nativer Auflösung als auch mit XeSS.

- **Globale Beleuchtung (SSGI)** simuliert, wie Licht von einer Oberfläche auf eine andere fällt. Eine helle Wand kann den Gehweg daneben einfärben. Schwenkt die Wand aus dem Bild, verblasst der Farbton. Mit „Bessere Schatten“ reflektieren schattige Flächen weniger Licht, und das kühle Licht des Himmels kommt dort stärker zur Geltung.
- **Bessere Schatten** kombiniert dynamische Schatten von Gebäuden, Bäumen, Figuren und Fahrzeugen mit Kontaktschatten (GTAO) an Füßen, Reifen und in Ecken. War die Umgebungsverdeckung aktiviert, sind jetzt beide Effekte aktiv. Das kann die Grafikkarte stärker belasten.
- **Bessere Reflexionen** — Im Autolack und in den Scheiben spiegelt sich die Umgebung je nach Blickwinkel. Auf nahen Wasserflächen spiegeln sich Objekte, die gerade im Bild sind. Kleine Wellen verzerren das Spiegelbild.

<details>
<summary>Startoptionen für eine Sitzung</summary>

`--fps 30`, `--draw-distance 1` bis `12`, `--traffic 1` bis `4`, `--pedestrians 1` bis `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Aus dem Quellcode kompilieren

Du benötigst die Visual Studio-Buildtools für x64 mit C++20-Unterstützung, ein Windows SDK mit `fxc.exe` und `rc.exe` sowie Python ab 3.10 (getestet mit 3.12). Richte `GameFiles` wie oben beschrieben im Stammverzeichnis des Repositorys ein und führe diese Befehle in PowerShell aus.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>XeSS-SDK und Buildoptionen</summary>

Standardmäßig rendert das Spiel in nativer Auflösung. Um Upscaling zu aktivieren, lege das offizielle Intel XeSS-SDK samt Lizenzhinweisen im folgenden Ordner ab und führe `.\Build.ps1 -SdkRoot .\sdk` aus.

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python` legt den Interpreter fest.
- Verwende `-HostOnly`, wenn sich seit dem letzten vollständigen Build nur der C++-Host geändert hat. Änderungen am Codeübersetzer erfordern einen vollständigen Build.
- `-RebuildLanguages` liest die nicht öffentlichen Übersetzungstabellen in `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) sowie `SourceHanSans.ttc` und `Rubik-VariableFont_wght.ttf` aus `Fonts/` im SDK-Stammverzeichnis. `-RebuildChinese` erstellt nur die beiden chinesischen Sprachpakete neu.
- `-Release` benötigt das XeSS-SDK und alle fünf lokalen Sprachpakete. Das Skript prüft die Pakete und erstellt die ZIP-Datei mit 12 Sprachen in `Release`.
- Um den Codeübersetzer zu testen, installiere `unicorn==2.1.4` in der virtuellen Umgebung und führe `.\.venv\Scripts\python.exe tools\check_lift.py` aus. Der Test vergleicht die Ergebnisse des ursprünglichen ARM- und Thumb-Codes mit denen des übersetzten x64-Codes.

In bestehenden Arbeitsumgebungen kannst du auch `../GangstarWCH-Android` mit der APK und dem Datenordner `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` verwenden.

</details>

## 🧩 Kompatibilität

Beim Kompilieren wandelt der Codeübersetzer ARM- und Thumb-Befehle aus der Android-Bibliothek des Spiels (Version 3.1.2) in x64-Befehle um. Der Windows-Host verwendet Direct3D 12, XAudio2 und Media Foundation. Der Android-Store, die Zahlungsabwicklung sowie die Analyse- und Webdienste des Spiels sind deaktiviert. Die Tests decken bislang nur einen Teil der Handlung und der GPU-Konfigurationen ab.

## ⚖️ Lizenz

**Die [MIT-Lizenz](../../LICENSE) gilt nur für den Code der Kompatibilitätsschicht, den die Mitwirkenden dieses Projekts selbst entwickelt haben.** Dazu gehören der Windows-Host, der Codeübersetzer und die Plattformadapter.

Sie gewährt keine Rechte an der APK, dem Datenpaket, dem ursprünglichen oder übersetzten Spielcode, dem Symbol, den Grafiken, den Schriftarten oder den lokalisierten Spieltexten. Für [Drittanbieterkomponenten](../../THIRD_PARTY_NOTICES.md) gelten eigene Lizenzen. Die ZIP-Datei enthält `LICENSE` und `licenses/`.

Dieses inoffizielle Projekt ist unabhängig von Gameloft.
