"""Locate the user's 3.1.2 inputs without extracting a copy into the project."""
import hashlib
from pathlib import Path
import zipfile
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[1]
# PC build number. The Android data and APK still target version 3.1.2.
PC_VERSION = '1.1.0'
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


class LanguagePack(NamedTuple):
    region: str
    extension: str
    label: str
    directory: str


# Persisted indices and pc-settings.tsv columns are append-only. The first
# seven slots are supplied by the game, followed by the original Chinese pair.
STOCK = 7
PACKS = (
    LanguagePack('zh-CN', 'chinese', '简体中文', 'strings'),
    LanguagePack('zh-TW', 'taiwan', '繁體中文', 'strings-TW'),
    LanguagePack('ko-KR', 'korean', '한국어', 'strings-KO'),
    LanguagePack('ru-RU', 'russian', 'Русский', 'strings-RU'),
    LanguagePack('tr-TR', 'turkish', 'Türkçe', 'strings-TR'),
)


def active_packs():
    """Allow a stock build, the legacy Chinese pair, or the complete set."""
    base = ROOT / 'localization'
    present = [p for p in PACKS if (base / p.region).exists()]
    if not present:
        return ()
    packs = PACKS[:2] if present == list(PACKS[:2]) else PACKS
    sheets = list(DATA.glob('*.english*'))
    if sum(p.suffix == '.english' for p in sheets) != 11:
        raise SystemExit(f'Expected 11 original English sheets in {DATA}.')
    for region, extension, _, _ in packs:
        names = [p.name.replace('.english', '.' + extension) for p in sheets]
        names.append('font01.ttf')
        if region == 'zh-CN':
            names.append('font02.ttf')
        for name in names:
            path = base / region / name
            if not path.is_file():
                raise SystemExit(f'Incomplete local language packs. Missing {path}. '
                                 'Rebuild with -RebuildLanguages or remove the incomplete set.')
    return packs
