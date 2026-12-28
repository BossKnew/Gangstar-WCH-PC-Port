"""Build and verify the private 3.1.2 translation sheets and font subsets."""
from collections import Counter, defaultdict
from pathlib import Path
from struct import pack, unpack_from
import argparse
import json
import os
import re
import string
import unicodedata
from io import BytesIO
from fontTools.ttLib import TTFont
from text_layout import verify_layout, visible
from local_fonts import add_selector_and_chinese, build_ui_font, han
from pc_menu import labels
from game_inputs import PACKS, ROOT as root, STOCK_LANGUAGES, data_pack

font_dir = Path(os.environ.get('WCH_SDK_ROOT') or root / 'sdk') / 'Fonts'
chinese_faces = {'zh-CN': (27, 'SC'), 'zh-TW': (28, 'TC')}
alphabets = {
    'ru-RU': 'Ёё' + ''.join(map(chr, range(0x410, 0x450))),
    'tr-TR': 'ÇçĞğIıİiÖöŞşÜüÂâÎîÛû',
}
# English and Japanese self-names, brands, model numbers and format samples.
verbatim = {'menu': {*range(2, 9), 17, 129}, 'global': {4, 51, 263}, 'init': {2, 3}}
# The bilingual editorial glossary is local to the translation project.
glossary_path = root / 'localization/glossary.json'
glossary = json.loads(glossary_path.read_text('utf-8')) if glossary_path.exists() else {}
terms = glossary.get('sc', {})
tw_terms = glossary.get('tc', {})
regional_names = glossary.get('names', {})


def check_names(cn, tw):
    """Check names on the same line ID, including informal forms."""
    for sheet, rows in cn.items():
        for i, (left, right) in enumerate(zip(rows, tw[sheet], strict=True)):
            for term, counterpart in regional_names.items():
                if (term in left) != (counterpart in right):
                    raise ValueError(f'{sheet}:{i} check {term} / {counterpart}')
    print('Regional names and forms of address verified.')


def check_row(sheet, i, en, line, region):
    label = f'{sheet}:{i}'
    if not line or re.search(r'[\x00\t�|]|\\(?![01n])', line):
        raise ValueError(f'{label} invalid character or escape')
    if not en.strip() or i in verbatim.get(sheet, ()):
        if line != en:
            raise ValueError(f'{label} expected {en!r}')
        return
    if sheet == 'about' and not en.startswith((r'\0', '- ')) and i not in (8, 10):
        if line != en:
            raise ValueError(f'{label} credit changed')
        return
    if not visible(line).strip() or not unicodedata.is_normalized('NFC', line):
        raise ValueError(f'{label} empty or unnormalized text')
    if re.findall(r'\\[01]', line) != [r'\0', r'\1'] * line.count(r'\0'):
        raise ValueError(f'{label} unbalanced emphasis')
    if sheet != 'menu' and en.count(r'\0') != line.count(r'\0'):
        raise ValueError(f'{label} missing or extra emphasis')
    if (en.count('%v') != line.count('%v') or en.count(r'\n') != line.count(r'\n')
            or len(line.encode()) + line.count('\\')*32 >= 1024):
        raise ValueError(f'{label} invalid placeholder or oversized text')
    if region not in chinese_faces:
        if sheet.startswith('ch') and en.strip()==line.strip() and len(en.split())>2:
            raise ValueError(f'{label} untranslated: {line}')
        return
    if not re.search('[一-龥]', line):
        raise ValueError(f'{label} untranslated: {line}')
    if sheet.startswith('ch'):
        if line.count('\n') > 2 or re.search(r'\n[。！？、，）”]', line):
            raise ValueError(f'{label} subtitle layout')
        if re.search(r'帕申|帕丝洛|帕絲洛|佩罗德|佩羅德|山口[组組]|洛杉[矶磯]黑[帮幫]',line):
            raise ValueError(f'{label} obsolete name')
        for word, target in (tw_terms if region=='zh-TW' else terms).items():
            if re.search(r'\b'+re.escape(word)+r'\b', en, re.I) and target not in line:
                raise ValueError(f'{label} check {word} -> {target}')


def read_sheet(path):
    raw = path.read_bytes()
    pos = 2
    result = []
    for _ in range(unpack_from('<H', raw)[0]):
        length = unpack_from('<H', raw, pos)[0]
        pos += 2
        result.append(raw[pos:pos+length].decode('utf-8'))
        pos += length
    if pos != len(raw):
        raise ValueError(path)
    return result


def encode_sheet(lines):
    result = bytearray(pack('<H', len(lines)))
    for line in lines:
        raw = line.encode('utf-8')
        result.extend(pack('<H', len(raw)))
        result.extend(raw)
    return result


def read_translation(language):
    source = root / 'localization' / language.directory
    texts = {}
    chars = set()
    count = 0
    data = data_pack().path
    sheets = sorted(data.glob('*.english'))
    if len(sheets) != 11:
        raise ValueError(f'Expected 11 source sheets at {data}')
    for english in sheets:
        sheet = english.stem
        original = read_sheet(english)
        rows = (source / (sheet + '.tsv')).read_text('utf-8-sig').splitlines()
        if len(rows) != len(original):
            raise ValueError(f'{sheet}: expected {len(original)} rows, got {len(rows)}')
        lines = []
        for i, (row, en) in enumerate(zip(rows, original)):
            key, line = row.split('\t', 1)
            line = line.replace(r'\LF', '\n')
            if key != str(i):
                raise ValueError(f'{sheet}:{i} wrong ID {key}')
            check_row(sheet, i, en, line, language.region)
            lines.append(line)
            chars.update(visible(line).replace('\n', ''))
        texts[sheet] = lines
        count += len(lines)
    print(f'{len(sheets)} sheets, {count} rows, {len(chars)} distinct characters')
    return texts, chars


def compile_text(texts, ext):
    files = {}
    for sheet, lines in texts.items():
        glyphs = defaultdict(Counter)
        styles = read_sheet(data_pack().path / (sheet + '.type'))
        for line, style in zip(lines, styles, strict=True):
            if style.strip():
                glyphs[style].update(visible(line).replace('\n', ''))
        files[sheet+'.'+ext] = encode_sheet(lines)
        for style, freq in glyphs.items():
            files[f'{sheet}.{ext}.{style}.glyph'] = ''.join(c for c, _ in freq.most_common()).encode()
    return files


def settings_for(extension):
    return {key: values[extension] for key, values in labels()}


def check_glyphs(font, required, label):
    mapping = font.getBestCmap()
    missing = {ch for ch in required if ord(ch) not in mapping or
               (not ch.isspace() and not font['glyf'][mapping[ord(ch)]].numberOfContours)}
    if missing:
        raise ValueError(f'{label} missing: {missing}')


def check_stock_settings():
    # The original Japanese font is a subset. Use only characters that also
    # display in a stock build without the optional language packs.
    data = data_pack().path
    fonts = {name: TTFont(data / name) for name in ('font01.ttf', 'font02.ttf')}
    for lang in STOCK_LANGUAGES:
        name = 'font02.ttf' if lang == 'japanese' else 'font01.ttf'
        settings = settings_for(lang)
        check_glyphs(fonts[name], set(''.join(settings.values())), f'{lang}/{name}')
        verify_layout(data, fonts[name], {}, settings)


def prepare_pack(args, language, selector):
    region = language.region
    dest = root / 'localization' / region
    print(region)
    texts, chars = read_translation(language)
    settings = settings_for(language.extension)
    chars.update(''.join(settings.values()))
    chars.update(''.join(selector))
    # Dynamic cash, time, key names and other values can contain punctuation
    # absent from the static dialogue. Keep the full printable ASCII range.
    chars.update('×' + string.ascii_letters + string.digits + string.punctuation)
    chars.update(alphabets.get(region, ''))
    fonts = {'font01.ttf': chars}
    if region == 'zh-CN':
        fonts['font02.ttf'] = set(''.join(selector))  # common Japanese selector
    files = {}
    for name, required in fonts.items():
        if args.check:
            payload = (dest / name).read_bytes()
        elif region in chinese_faces:
            face = han(args.font, *chinese_faces[region])
            payload = add_selector_and_chinese(name, required, face)
        else:
            payload = build_ui_font(region, required, args.font, args.rubik)
        font = TTFont(BytesIO(payload))
        check_glyphs(font, required, f'{region}/{name}')
        if name == 'font01.ttf':
            verify_layout(data_pack().path, font, texts, settings, selector, reflow=region not in chinese_faces)
        files[name] = payload
    files.update(compile_text(texts, language.extension))
    if args.check:
        for name, expected in files.items():
            if (dest / name).read_bytes() != expected:
                raise ValueError(f'Stale resource: {dest / name}')
    return texts, dest, files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='verify generated resources without writing')
    parser.add_argument('--chinese-only', action='store_true', help='only process the original two local packs')
    parser.add_argument('--font', type=Path, default=font_dir / 'SourceHanSans.ttc')
    parser.add_argument('--rubik', type=Path, default=font_dir / 'Rubik-VariableFont_wght.ttf')
    args = parser.parse_args()
    check_stock_settings()
    packs = PACKS[:2] if args.chinese_only else PACKS
    # A language's autonym must render before the player confirms the switch.
    selector = read_sheet(data_pack().path / 'menu.english')[2:9] + [p.label for p in PACKS]
    if args.chinese_only and args.check and not (root / 'localization' / 'ko-KR').exists():
        selector = selector[:9]
    pending = [prepare_pack(args, language, selector) for language in packs]
    check_names(pending[0][0], pending[1][0])
    if not args.check:
        # Finish validation of every locale before replacing any existing pack.
        for _, dest, files in pending:
            dest.mkdir(exist_ok=True)
            for name, payload in files.items():
                (dest / name).write_bytes(payload)
    print(f'{len(pending)} language packs and font coverage verified.')


if __name__ == '__main__':
    main()
