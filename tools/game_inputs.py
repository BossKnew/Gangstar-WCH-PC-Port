"""Locate the user's 3.1.2 inputs without extracting a copy into the project."""
import hashlib
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parents[1]
ANDROID = ROOT / 'GameFiles'
if not ANDROID.is_dir():
    ANDROID = ROOT.parent / 'GangstarWCH-Android'
DATA = ANDROID / 'Data'
if not (DATA / 'newmenu_mahesh123.swf').is_file():
    DATA = ANDROID / 'Gangstar-West-Coast-Hustle-HD-3.1.2-OBB'
LIBRARY = 'lib/armeabi/libsanangeles.so'
LIBRARY_SHA256 = 'fc019e42640be08f54c8689bc7539011fd003db65a29ab37b46c24ed679384a2'
MENU = 'newmenu_mahesh123.swf'
MENU_SHA256 = 'da8e015f008575d962482d02c49caa27bfb11b8d00a61ea917e8b8752f3cc604'


def apk_path():
    files = [p for p in ANDROID.glob('*.apk') if p.is_file()]
    if len(files) != 1:
        raise SystemExit(f'Place exactly one 3.1.2 APK in {ANDROID} (found {len(files)}).')
    return files[0]


def apk_member(name):
    apk = apk_path()
    try:
        with zipfile.ZipFile(apk) as archive:
            data = archive.read(name)
    except (zipfile.BadZipFile, KeyError, OSError) as error:
        raise SystemExit(f'Cannot read {name} from {apk.name}. Check your 3.1.2 APK.') from error
    if name == LIBRARY and hashlib.sha256(data).hexdigest() != LIBRARY_SHA256:
        raise SystemExit('Unsupported libsanangeles.so. Use the original 3.1.2 armeabi build.')
    return data


def read_menu():
    for name in (MENU, 'font01.ttf', 'font02.ttf', 'menu.english', 'global.english'):
        if not (DATA / name).is_file():
            raise SystemExit(f'Missing {name}. Put the extracted 3.1.2 data files directly in {DATA}.')
    raw = (DATA / MENU).read_bytes()
    if hashlib.sha256(raw).hexdigest() != MENU_SHA256:
        raise SystemExit(f'Unsupported {MENU}. Use the original 3.1.2 data pack.')
    return raw


def chinese_packs_present():
    """Enable the extra language slots only for a complete local pair."""
    base = ROOT / 'localization'
    packs = (('zh-CN', 'chinese'), ('zh-TW', 'taiwan'))
    if not any((base / region).exists() for region, _ in packs):
        return False
    sheets = list(DATA.glob('*.english*'))
    if sum(p.suffix == '.english' for p in sheets) != 11:
        raise SystemExit(f'Expected 11 original English sheets in {DATA}.')
    for region, extension in packs:
        names = [p.name.replace('.english', '.' + extension) for p in sheets]
        names.append('font01.ttf')
        if region == 'zh-CN':
            names.append('font02.ttf')
        for name in names:
            path = base / region / name
            if not path.is_file():
                raise SystemExit(f'Incomplete local language packs. Missing {path}. '
                                 'Rebuild both packs or move both zh-* directories out of localization.')
    return True
