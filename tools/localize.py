"""Build/check the two independent PC Chinese language packs for 3.1.2."""
from collections import Counter, defaultdict
from pathlib import Path
from struct import pack, unpack_from
import argparse
import json
import os
import re
from check_chinese_layout import verify_layout
from pc_menu import labels
from game_inputs import ROOT as root, DATA as data

packs = [('zh-CN', 'strings', 'chinese', 'SC', 27), ('zh-TW', 'strings-TW', 'taiwan', 'TC', 28)]
selector = "简体中文繁體中文"
ttc = Path(os.environ.get('WCH_SDK_ROOT') or root / 'sdk') / 'Fonts/SourceHanSans.ttc'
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


def check_row(sheet, i, en, line, taiwan):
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
    if not re.search('[一-龥]', line):
        raise ValueError(f'{label} untranslated: {line}')
    if re.findall(r'\\[01]', line) != [r'\0', r'\1'] * line.count(r'\0'):
        raise ValueError(f'{label} unbalanced emphasis')
    if sheet != 'menu' and en.count(r'\0') != line.count(r'\0'):
        raise ValueError(f'{label} missing or extra emphasis')
    if en.count('%v') != line.count('%v') or len(line.encode()) + line.count('\\')*32 >= 1024:
        raise ValueError(f'{label} invalid placeholder or oversized text')
    if sheet.startswith('ch'):
        if line.count('\n') > 2 or re.search(r'\n[。！？、，）”]', line):
            raise ValueError(f'{label} subtitle layout')
        if re.search(r'帕申|帕丝洛|帕絲洛|佩罗德|佩羅德|山口[组組]|洛杉[矶磯]黑[帮幫]',line):
            raise ValueError(f'{label} obsolete name')
        for word, target in (tw_terms if taiwan else terms).items():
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


def compile_text(source, ext):
    files = {}
    chars = set(selector)
    count = 0
    sheets = sorted(data.glob('*.english'))
    if len(sheets) != 11:
        raise ValueError(f'Expected 11 source sheets at {data}')
    for english in sheets:
        sheet = english.stem
        original = read_sheet(english)
        styles = read_sheet(english.with_suffix('.type'))
        rows = (source / (sheet + '.tsv')).read_text('utf-8-sig').splitlines()
        if len(rows) != len(original) or len(styles) != len(rows):
            raise ValueError(f'{sheet}: expected {len(original)} rows, got {len(rows)}')
        lines = []
        glyphs = defaultdict(Counter)
        for i, (row, en, style) in enumerate(zip(rows, original, styles)):
            key, line = row.split('\t', 1)
            line = line.replace(r'\LF', '\n')
            if key != str(i):
                raise ValueError(f'{sheet}:{i} wrong ID {key}')
            check_row(sheet, i, en, line, ext=='taiwan')
            lines.append(line)
            visible = re.sub(r'\\[01n]|\n', '', line)
            chars.update(visible)
            if style.strip():
                glyphs[style].update(visible)
        files[sheet+'.'+ext] = encode_sheet(lines)
        for style, freq in glyphs.items():
            files[f'{sheet}.{ext}.{style}.glyph'] = ''.join(c for c, _ in freq.most_common()).encode()
        count += len(lines)
    print(f'{len(sheets)} sheets, {count} rows, {len(chars)} distinct characters')
    return files, chars


def build_font(base, wanted, face):
    # The embedded FreeType supports the original TrueType metrics. Append
    # quadratic outlines from SC or TC, keeping Latin kerning and advances.
    from fontTools.ttLib import TTFont
    from fontTools.pens.cu2quPen import Cu2QuPen
    from fontTools.pens.transformPen import TransformPen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from io import BytesIO
    font = TTFont(data / base, recalcTimestamp=False)
    src = face.getGlyphSet()
    cmap = face.getBestCmap()
    original = font.getBestCmap()
    tables = [t for t in font['cmap'].tables if t.isUnicode() and t.format in (4, 12)]
    for ch in sorted(wanted):
        cp = ord(ch)
        if cp in original and not (base == 'font01.ttf' and 0x4e00 <= cp <= 0x9fff):
            continue
        name = f'zh{cp:04X}'
        glyph = src[cmap[cp]]
        pen = TTGlyphPen(None)
        quad = Cu2QuPen(pen, max_err=1, reverse_direction=True)
        glyph.draw(TransformPen(quad, (1, 0, 0, 1, 0, 42)))
        g = pen.glyph()
        g.recalcBounds(font['glyf'])
        font['glyf'][name] = g
        font['hmtx'][name] = (glyph.width, g.xMin)
        for t in tables:
            t.cmap[cp] = name
    font['maxp'].numGlyphs = len(font['glyf'].glyphs)
    out = BytesIO()
    font.save(out)
    return out.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='verify generated resources without writing')
    parser.add_argument('--font', type=Path, default=ttc)
    args = parser.parse_args()
    texts = []
    for region, directory, ext, family, index in packs:
        print(region)
        texts.append(build_pack(args, region, directory, ext, family, index))
    check_names(*texts)


def build_pack(args, region, directory, ext, family, index):
    source = root / 'localization' / directory
    dest = root / 'localization' / region
    files, chars = compile_text(source, ext)
    # The PC-only fields are rendered by the same regional font.
    for key, en, cn, tw in labels():
        chars.update(tw if family == 'TC' else cn)
    chars.update('×0123456789SMAFP')
    from fontTools.ttLib import TTFont
    fonts = {'font01.ttf': chars}
    if family=='SC':
        fonts['font02.ttf'] = selector  # common Japanese selector
    if not args.check:
        face = TTFont(args.font, fontNumber=index)
        expected = f'Source Han Sans {family} Medium'
        if face['name'].getDebugName(1) != expected or face['head'].unitsPerEm != 1000:
            raise ValueError(f'Expected {expected}, TTC index {index}')
        for filename, required in fonts.items():
            files[filename] = build_font(filename, required, face)
        dest.mkdir(parents=True, exist_ok=True)
        for filename, payload in files.items():
            (dest / filename).write_bytes(payload)
    texts={}
    for name, expected in files.items():
        path = dest / name
        if path.read_bytes() != expected:
            raise ValueError(f'Stale resource: {name}')
        if name.endswith('.'+ext):
            texts[path.stem]=read_sheet(path)
    for filename, required in fonts.items():
        font = TTFont(dest / filename)
        mapping = font.getBestCmap()
        missing = {ch for ch in required if ord(ch) not in mapping or
                   (not ch.isspace() and not font['glyf'][mapping[ord(ch)]].numberOfContours)}
        if missing:
            raise ValueError(f'{filename} missing: {missing}')
        if filename=='font01.ttf':
            verify_layout(data, font, texts)
    print('Pack and font coverage verified.')
    return texts


if __name__ == '__main__':
    main()
