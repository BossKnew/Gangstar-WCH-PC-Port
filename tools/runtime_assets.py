"""Build the Windows resources and instructions for rebuilding local assets."""
from hashlib import sha256
from struct import pack, unpack_from
import zipfile
import zlib

from game_inputs import (LIBRARY, MENU, PACKS, PC_VERSION, REQUIRED_DATA, ROOT, STOCK,
                         active_packs, apk_member, apk_path, data_pack)
from pc_menu import build_menu, write_labels

LITERAL = 0xffffffff
ZERO = LITERAL - 1


class Delta:
    """Runs reference the player's input, zero bytes or a small replacement."""
    def __init__(self, source):
        self.source = source
        self.result = bytearray()
        self.ops = bytearray()

    def copy(self, offset, size):
        if size:
            self.ops += pack('<II', offset, size)
            self.result += self.source[offset:offset+size]

    def replace(self, data):
        if data:
            if data.count(0) == len(data):
                self.ops += pack('<II', ZERO, len(data))
            else:
                self.ops += pack('<II', LITERAL, len(data)) + data
            self.result += data

    def match(self, start, size, target):
        # Find moved TrueType tables, glyphs and retained SWF tag fields.
        width = 12
        index = {self.source[i:i+width]: i for i in range(start, start+size-width+1)}
        pos = pending = 0
        while pos < len(target):
            old = index.get(target[pos:pos+width])
            if old is None:
                pos += 1
                continue
            self.replace(target[pending:pos])
            length = width
            while (old+length < start+size and pos+length < len(target)
                   and self.source[old+length] == target[pos+length]):
                length += 1
            self.copy(old, length)
            pos += length
            pending = pos
        self.replace(target[pending:])

    def finish(self, expected):
        if self.result != expected:
            raise ValueError('Resource delta does not reproduce the expected file')
        return (pack('<II', len(self.ops), len(expected)) + sha256(self.source).digest()
                + sha256(expected).digest() + self.ops)


def image_delta(so, elf, image):
    delta = Delta(so)
    for seg in elf.iter_segments():
        if seg['p_type'] != 'PT_LOAD':
            continue
        offset, va, size = seg['p_offset'], seg['p_vaddr'], seg['p_filesz']
        delta.replace(image[len(delta.result):va])
        # Runs of unchanged words come from PT_LOAD. Most of .text is zeroed.
        src = memoryview(so)[offset:offset+size].cast('I')
        dst = memoryview(image)[va:va+size].cast('I')
        i = 0
        while i < len(dst):
            begin = i
            if not dst[i]:
                while i < len(dst) and not dst[i]:
                    i += 1
                delta.replace(bytes((i-begin)*4))
            elif dst[i] == src[i]:
                while i < len(dst) and dst[i] == src[i]:
                    i += 1
                delta.copy(offset+begin*4, (i-begin)*4)
            else:
                while i < len(dst) and dst[i] and dst[i] != src[i]:
                    i += 1
                delta.replace(image[va+begin*4:va+i*4])
    delta.replace(image[len(delta.result):])
    return delta.finish(image)


def menu_delta():
    original = zlib.decompress(data_pack().menu[8:])
    edits = []
    menu = build_menu(edits)
    # FWS is the uncompressed equivalent of CWS. Only the edited widgets
    # and the new header need to be carried by the host.
    header = b'FWS' + menu[3:8]
    delta = Delta(original)
    delta.replace(header)
    end = 0
    for pos, old, new in edits:
        delta.copy(end, pos-end)
        delta.match(pos, len(old), new)
        end = pos+len(old)
    delta.copy(end, len(original)-end)
    return delta.finish(header + zlib.decompress(menu[8:]))


def text_delta(source, target):
    # Keep unchanged credit, brand and formatting rows in the user's data.
    delta = Delta(source)
    count, = unpack_from('<H', source)
    delta.copy(0, 2)
    i = j = 2
    for _ in range(count):
        src = unpack_from('<H', source, i)[0]+2
        dst = unpack_from('<H', target, j)[0]+2
        if source[i:i+src] == target[j:j+dst]:
            delta.copy(i, src)
        else:
            delta.replace(target[j:j+dst])
        i += src
        j += dst
    return delta.finish(target)


def localized_files(packs):
    data = data_pack().path
    for region, extension, _, _ in packs:
        folder = ROOT / 'localization' / region
        names = ['font01.ttf'] + (['font02.ttf'] if region == 'zh-CN' else [])
        names += sorted(p.name for p in data.glob('*.english*') if p.suffix in ('.english', '.glyph'))
        for name in names:
            local = name.replace('.english', '.' + extension)
            source = (data / name).read_bytes()
            target = (folder / local).read_bytes()
            if name.endswith('.english'):
                patch = text_delta(source, target)
            else:
                delta = Delta(source)
                delta.match(0, len(source), target)
                patch = delta.finish(target)
            yield name, region + '/' + local, patch


def original_icon():
    # The smaller APK resources are Android placeholders. Let Windows scale
    # the single HD artwork for Explorer, the title bar and the taskbar.
    png = apk_member('res/drawable-hdpi-v4/icon.png')
    if sha256(png).hexdigest() != 'e162591a3a42cfd62f4d80c19f4ee8f92caeb4102103ae6f81f293174556b256':
        raise SystemExit('Unexpected 3.1.2 HD application icon')
    w, h = unpack_from('>II', png, 16)
    return pack('<HHHBBBBHHII', 0, 1, 1, w, h, 0, 0, 1, 32, len(png), 22) + png


def resource_script():
    version = PC_VERSION.replace('.', ',') + ',0'
    return f'''1 ICON "app.ico"
2 RCDATA "runtime.bin"
1 VERSIONINFO
FILEVERSION {version}
PRODUCTVERSION {version}
FILEOS 0x40004L
FILETYPE 0x1L
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904B0"
    BEGIN
      VALUE "FileDescription", "Gangstar West Coast Hustle for PC"
      VALUE "FileVersion", "{PC_VERSION}"
      VALUE "OriginalFilename", "GangstarWCH.exe"
      VALUE "ProductName", "GangstarWCH-PC"
      VALUE "ProductVersion", "{PC_VERSION}"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
'''


def main():
    out = ROOT / 'build'
    write_labels(out)
    # The input digest binds the offsets to this exact, checked APK.
    apk = apk_path()
    raw = apk.read_bytes()
    with zipfile.ZipFile(apk) as archive:
        entry = archive.getinfo(LIBRARY)
        pos = entry.header_offset
        start = pos + 30 + sum(unpack_from('<HH', raw, pos+26))
        if entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
            raise SystemExit('Unsupported APK compression')
    data = data_pack().menu
    packs = active_packs()
    with (out/'runtime_plan.h').open('w', encoding='ascii') as h, (out/'runtime.bin').open('wb') as blob:
        print(f'constexpr char pcVersion[]="{PC_VERSION}";', file=h)
        print(f'constexpr unsigned stockLanguages={STOCK}, packCount={len(packs)}, '
              'languageTotal=stockLanguages+packCount;', file=h)
        print('constexpr struct { const char *region, *extension; } locales[]={', file=h)
        for language in PACKS:
            print(f'    {{"{language.region}", "{language.extension}"}},', file=h)
        print('};', file=h)
        print(f'constexpr unsigned apkSize={len(raw)}, libOffset={start}, packedSize={entry.compress_size}, '
              f'libSize={entry.file_size}, compression={entry.compress_type};', file=h)
        print(f'constexpr unsigned menuSize={len(data)}, streamSize={len(zlib.decompress(data[8:]))};', file=h)
        print('constexpr const char* requiredData[]={' + ','.join(f'"{name}"' for name in REQUIRED_DATA) + '};', file=h)
        for key, content in (('apkHash', raw), ('menuHash', data)):
            print(f'constexpr unsigned char {key}[]={{' + ','.join(map(str, sha256(content).digest())) + '};', file=h)
        print('constexpr Plan plans[]={', file=h)
        def add(source, dest, delta):
            print(f'    {{"{source}", "{dest}", {blob.tell()}}},', file=h)
            blob.write(delta)
        add('', '', (out/'image.delta').read_bytes())
        add(MENU, 'pc-menu.swf', menu_delta())
        for fields in localized_files(packs):
            add(*fields)
        print('};', file=h)
    (out/'app.ico').write_bytes(original_icon())
    (out/'runtime.rc').write_text(resource_script(), encoding='ascii')
    print(f'Runtime assets ready. Languages: {STOCK + len(packs)}.')


if __name__ == '__main__':
    main()
