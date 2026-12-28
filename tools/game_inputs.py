"""Locate the user's 3.1.2 inputs without extracting a copy into the project."""
from collections import deque
from functools import cache
import hashlib
import os
from pathlib import Path
import stat
import zipfile
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[1]
# PC build number. The Android data and APK still target version 3.1.2.
PC_VERSION = '2.0.0'
ANDROID = ROOT / 'GameFiles'
if not ANDROID.is_dir():
    ANDROID = ROOT.parent / 'GangstarWCH-Android'
LIBRARY = 'lib/armeabi/libsanangeles.so'
LIBRARY_SHA256 = 'fc019e42640be08f54c8689bc7539011fd003db65a29ab37b46c24ed679384a2'
MENU = 'newmenu_mahesh123.swf'
MENU_SHA256 = 'da8e015f008575d962482d02c49caa27bfb11b8d00a61ea917e8b8752f3cc604'
REQUIRED_DATA = ('font01.ttf', 'font02.ttf', 'menu.english', 'global.english', 'intro.mp4')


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


def _subfolders(parent):
    children = []
    try:
        with os.scandir(parent) as entries:
            for entry in entries:
                try:
                    if not entry.is_dir(follow_symlinks=False):
                        continue
                    # Junctions can point to an ancestor even with follow_symlinks=False.
                    if os.name == 'nt':
                        attrs = entry.stat(follow_symlinks=False).st_file_attributes
                        if attrs & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                            continue
                    children.append(Path(entry.path))
                except OSError:
                    continue
    except OSError:
        pass
    return sorted(children, key=lambda path: path.name)


def _data_folders(folder):
    # Match the host's breadth-first search, including on Windows with MAX_PATH enabled.
    if os.name == 'nt' and not str(folder).startswith('\\\\?\\'):
        name = str(folder.absolute())
        folder = Path('\\\\?\\UNC\\' + name[2:] if name.startswith('\\\\') else '\\\\?\\' + name)
    pending = deque([folder / 'Data'])
    while pending:
        path = pending.popleft()
        yield path
        pending.extend(_subfolders(path))
    # Preserve the old single-folder layout beside the APK.
    yield from (path for path in _subfolders(folder) if path.name.lower() != 'data')


class DataPack(NamedTuple):
    path: Path
    menu: bytes


def find_data(folder):
    """Select one matching pack without mixing files from different directories."""
    missing = None
    wrong_version = False
    for directory in _data_folders(folder):
        try:
            menu = directory / MENU
            if not menu.is_file():
                continue
            absent = next((name for name in REQUIRED_DATA if not (directory / name).is_file()), None)
            if absent:
                missing = missing or absent
                continue
            # Limit malformed candidates just as the host's file reader does.
            if menu.stat().st_size > 64 * 1024 * 1024:
                wrong_version = True
                continue
            raw = menu.read_bytes()
            if hashlib.sha256(raw).hexdigest() == MENU_SHA256:
                return DataPack(directory, raw)
            wrong_version = True
        except OSError:
            continue
    if wrong_version:
        raise SystemExit(f'Unsupported {MENU}. Use the original 3.1.2 data pack.')
    raise SystemExit(f'Missing {missing or MENU}. Extract the complete 3.1.2 data pack into '
                     f'{folder / "Data"} or any subfolder.')


@cache
def data_pack():
    return find_data(ANDROID)


class LanguagePack(NamedTuple):
    region: str
    extension: str
    label: str
    directory: str


# The indices are persisted. Keep the original 3.1.2 language table in order
# and append new packs after the existing entries.
STOCK_LANGUAGES = ('english', 'french', 'german', 'spanish', 'italian', 'japanese', 'brazilian')
STOCK = len(STOCK_LANGUAGES)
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
    data = data_pack().path
    sheets = list(data.glob('*.english*'))
    if sum(p.suffix == '.english' for p in sheets) != 11:
        raise SystemExit(f'Expected 11 original English sheets in {data}.')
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
