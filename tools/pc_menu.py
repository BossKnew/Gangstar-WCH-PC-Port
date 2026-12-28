"""Build the PC options layout from the supplied 3.1.2 menu. Keep the OBB intact."""
from struct import pack, unpack_from
import zlib

from text_layout import rect
from game_inputs import PACKS, ROOT, STOCK_LANGUAGES, data_pack

LANGUAGES = STOCK_LANGUAGES + tuple(p.extension for p in PACKS)


def labels():
    lines = (ROOT / 'localization/pc-settings.tsv').read_text('utf-8-sig').splitlines()
    header, *columns = lines[0].split('\t')
    if header != 'key' or sorted(columns) != sorted(LANGUAGES):
        raise ValueError('PC settings must cover each game language exactly once')
    for line in lines[1:]:
        key, *translations = line.split('\t')
        if len(translations) != len(columns) or not all(translations):
            raise ValueError(f'Incomplete PC label: {key}')
        yield key, dict(zip(columns, translations))


def tag(kind, body=b''):
    if len(body) < 63:
        return pack('<H', kind << 6 | len(body)) + body
    return pack('<HI', kind << 6 | 63, len(body)) + body


def tags(stream, pos):
    while pos < len(stream):
        start = pos
        header, = unpack_from('<H', stream, pos)
        pos += 2
        size = header & 63
        if size == 63:
            size, = unpack_from('<I', stream, pos)
            pos += 4
        end = pos + size
        yield header >> 6, stream[pos:end], stream[start:end]
        pos = end


def place(depth, symbol, name, x, y, filters=b''):
    # PlaceObject2/3, unscaled translation in twips, two signed 16-bit fields.
    tx, ty = round(x * 20), round(y * 20)
    matrix = (16 << 33 | (tx & 65535) << 17 | (ty & 65535) << 1).to_bytes(5, 'big')
    flags = bytes([0x26 if name else 0x06]) + (b'\x01' if filters else b'')
    body = flags + pack('<HH', depth, symbol) + matrix
    if name:
        body += name.encode('ascii') + b'\0'
    return tag(70 if filters else 26, body + filters)


def sidebar(sprite):
    # IGMenu::GoToFrame addresses the outer groupBoutons (466). The original
    # four tabs live inside a nested group (465) at (-362.1, -71.7).
    assert unpack_from('<HH', sprite) == (466, 5)
    result = bytearray(pack('<HH', 466, 6))
    result += tag(43, b'Show4\0') + tag(43, b'Show5\0')
    for kind, body, raw in tags(sprite, 4):
        if kind == 0:
            result += tag(43, b'PCOptions\0') + tag(12, b'\x07\x00')
            result += place(48, 211, 'btnMenu4', -390.4, 295) + tag(1)
        result += raw
    return bytes(result)


def selector(depth, x, y, filters, title, value, left, right, background=''):
    # One layout for the brush, text fields and animated button hit areas.
    return (place(depth, 346, background, x - 18, y - 2)
            + place(depth + 1, 350, title, x - 84, y - 46, filters)
            + place(depth + 2, 351, value, x - 50, y - 1, filters)
            + place(depth + 3, 64, left, x - 75, y)
            + place(depth + 4, 63, right, x + 283, y))


def controls(filters):
    result = bytearray(pack('<HH', 358, 1))
    for row in range(4):
        result += selector(1 + row * 6, 0, -38 + row * 104, filters,
                           f'txtTitle{row}', f'txtValue{row}', f'btnLeft{row}', f'btnRight{row}')
    return bytes(result) + tag(1) + tag(0)


def general(sprite, filters):
    # widgetLanguage sits to the left of widgetControls in the parent movie.
    # Keep the General row heights, native event names and confirmation button.
    x = 541.55 - 491.05
    assert unpack_from('<HH', sprite) == (352, 1)
    confirm, = [raw for kind, body, raw in tags(sprite, 4) if kind == 26 and b'btnOk\0' in body]
    result = bytearray(sprite[:4])
    result += selector(1, x, 70, filters, 'txtTitle', 'txtValue',
                       'btnLeft', 'btnRight', 'selectionBackground')
    result += confirm
    result += selector(14, x, -38, filters, 'txtTutorial', 'txtTutorialValue',
                       'btnTutorialLeft', 'btnTutorialRight')
    return bytes(result) + tag(1) + tag(0)


def build_menu(replacements=None):
    raw = data_pack().menu
    assert raw[:3] == b'CWS'
    stream = zlib.decompress(raw[8:])
    start = rect(stream, 0)[1] + 4
    result = bytearray(stream[:start])
    modified = set()
    pos = start
    for kind, body, encoded in tags(stream, start):
        original = encoded
        if kind == 39:  # DefineSprite
            ident, = unpack_from('<H', body)
            if ident == 352:
                title, = [p for t, p, _ in tags(body, 4) if t == 70 and b'txtTitle\0' in p]
                filters = title.split(b'txtTitle\0')[1]
                encoded = tag(39, general(body, filters))
                modified.add(ident)
            elif ident == 358:
                assert b'steering\0' in body and b'throttle\0' in body
                encoded = tag(39, controls(filters))
                modified.add(ident)
            elif ident == 466:
                encoded = tag(39, sidebar(body))
                modified.add(ident)
        if replacements is not None and original != encoded:
            replacements.append((pos, original, encoded))
        pos += len(original)
        result += encoded
    assert modified == {352, 358, 466}
    return raw[:4] + pack('<I', 8 + len(result)) + zlib.compress(result)


def write_labels(out):
    with (out / 'pc_text.h').open('w', encoding='utf-8') as header:
        print('// Generated from localization/pc-settings.tsv by tools/pc_menu.py', file=header)
        for key, translations in labels():
            values = ','.join(f'"{translations[lang]}"' for lang in LANGUAGES)
            print(f'constexpr Label {key}{{{{{values}}}}};', file=header)
