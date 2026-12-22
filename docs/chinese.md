# Chinese localization

The portable ZIP includes Simplified Chinese and Traditional Chinese. Open **Options → General**, move left once from English for 繁體中文 or twice for 简体中文, then click **OK**. To go from Simplified to Traditional Chinese, move right once. The next launch reads the selection from `userdata/Gangstar2.preferences`.

Both packs cover menus, tutorial text, subtitles and chapter text. The original audio, videos and lettering baked into artwork stay unchanged. Each language has 11 sheets and 1,798 entries. The PC-specific settings labels are in [pc-settings.tsv](../localization/pc-settings.tsv).

## How the packs work

The source checkout works with the original seven languages. A full build with both local packs enables IDs 7 and 8. When a seven-language build encounters an unavailable saved language, it falls back to English. The user can change the language at any time.

The build keeps identical text rows in the user's original data. At startup the host combines the local input with the changes for each region. Its font cache is refreshed when switching languages, including switches between the two regions. No system font installation is necessary.

## Maintainer checks

Private translation sources, the glossary and generated packs are excluded from Git. With authorization to use the translations, keep the numbered UTF-8 TSV files in `localization/strings` and `localization/strings-TW`. A literal `\LF` produces a line break. Keep emphasis pairs `\0` and `\1`, `\n` controls and `%v` placeholders intact. If present, `localization/glossary.json` supplies regional name checks.

Put the Source Han Sans collection at `Fonts/SourceHanSans.ttc` under the SDK root. The checked collection uses SC Medium at index 27 and TC Medium at index 28. The [font license](../third_party/SourceHanSans-OFL.txt) applies to the Adobe font material.

```powershell
.\Build.ps1 -SdkRoot .\sdk -RebuildChinese
.\Test-Chinese.ps1
.\Test-Chinese.ps1 -Fps 30
```

[localize.py](../tools/localize.py) checks line IDs, placeholders, matching glyphs and layout. [check_chinese_layout.py](../tools/check_chinese_layout.py) uses the actual SWF field dimensions and rendered advances. The tests verify string loading, switching, restarts, driving and sampled pixel bounds. They do not cover every possible line in live gameplay.
