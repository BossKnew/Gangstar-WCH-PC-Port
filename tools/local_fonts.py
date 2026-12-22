"""Static TrueType subsets for the game's embedded FreeType renderer."""
from functools import lru_cache
from io import BytesIO

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

from game_inputs import data_pack


@lru_cache
def han(path, index, region):
    font = TTFont(path, fontNumber=index)
    name = f'Source Han Sans {region} Medium'
    if font['name'].getDebugName(1) != name or font['head'].unitsPerEm != 1000:
        raise ValueError(f'Expected {name} at index {index} in {path}')
    return font


@lru_cache
def rubik(path):
    font = TTFont(path)
    if font['name'].getDebugName(16) != 'Rubik' or font['head'].unitsPerEm != 1000:
        raise ValueError(f'Expected Rubik variable TTF in {path}')
    return instantiateVariableFont(font, {'wght': 600}, inplace=True)


def outline(glyphs, name, scale_x=1, scale_y=1, shift=42):
    # Decompose Rubik composites before subsetting. The engine cannot use
    # variable tables or cubic outlines from a CJK collection directly.
    drawing = DecomposingRecordingPen(glyphs)
    glyph = glyphs[name]
    glyph.draw(drawing)
    pen = TTGlyphPen(None)
    quad = Cu2QuPen(pen, max_err=1, reverse_direction=True) if 'CFF ' in glyphs.font else pen
    drawing.replay(TransformPen(quad, (scale_x, 0, 0, scale_y, 0, shift)))
    geometry = pen.glyph()
    geometry.recalcBounds(None)
    return geometry, (round(glyph.width * scale_x), getattr(geometry, 'xMin', 0))


def save(font):
    out = BytesIO()
    font.save(out)
    return out.getvalue()


def add_selector_and_chinese(base, wanted, face):
    # Retain the original metrics and Japanese glyphs for the stock locales.
    font = TTFont(data_pack().path / base, recalcTimestamp=False)
    src = face.getGlyphSet()
    cmap = face.getBestCmap()
    original = font.getBestCmap()
    tables = [t for t in font['cmap'].tables if t.isUnicode() and t.format in (4, 12)]
    for ch in sorted(wanted):
        cp = ord(ch)
        if cp in original and not (base == 'font01.ttf' and 0x4e00 <= cp <= 0x9fff):
            continue
        name = f'zh{cp:04X}'
        geometry, metrics = outline(src, cmap[cp])
        font['glyf'][name] = geometry
        font['hmtx'][name] = metrics
        for t in tables:
            t.cmap[cp] = name
    font['maxp'].numGlyphs = len(font['glyf'].glyphs)
    return save(font)


def build_ui_font(region, wanted, collection, variable):
    # Draw a whole alphabet in one face, rather than mixing GROBOLD letters
    # with isolated Turkish accents. CJK language names need to work even
    # when the current menu uses Rubik.
    korean = region == 'ko-KR'
    cjk = han(collection, 26, 'K')
    primary = cjk if korean else rubik(variable)
    fonts = [(f.getGlyphSet(), f.getBestCmap()) for f in (primary, cjk)]
    family = 'WCH UI ' + region.split('-')[0].upper()
    glyphs = {}
    metrics = {}
    cmap = {}
    for char in [''] + sorted(wanted):
        cp = ord(char) if char else 0
        key = f'uni{cp:04X}' if char else '.notdef'
        if char:
            cmap[cp] = key
        for index, (source, mapping) in enumerate(fonts):
            if cp and cp not in mapping:
                continue
            # Fit Rubik's wider characters to the fixed-width HUD and move
            # its cap height toward the original game's baseline.
            transform = (0.98, 1, 42) if korean or index else (0.90, 1.05, 55)
            glyphs[key], metrics[key] = outline(source, mapping[cp] if cp else '.notdef', *transform)
            break
        else:
            raise ValueError(f'{region}: no source glyph for U+{cp:04X} {char!r}')

    fb = FontBuilder(1000, isTTF=True)
    fb.font.recalcTimestamp = False
    fb.setupHead(created=cjk['head'].created, modified=cjk['head'].modified)
    fb.setupGlyphOrder(list(glyphs))
    fb.setupCharacterMap(cmap)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=1012, descent=-230)
    fb.setupOS2(sTypoAscender=1012, sTypoDescender=-230, usWinAscent=1012,
                usWinDescent=230, usWeightClass=500 if korean else 600)
    copyrights = [cjk['name'].getDebugName(0)]
    if not korean:
        copyrights.append(primary['name'].getDebugName(0))
    fb.setupNameTable({'familyName': family, 'styleName': 'Regular',
                       'fullName': family, 'psName': family.replace(' ', ''),
                       'copyright': ' / '.join(copyrights),
                       'licenseDescription': 'SIL Open Font License, Version 1.1',
                       'licenseInfoURL': 'https://openfontlicense.org/'})
    fb.setupPost()
    return save(fb.font)
