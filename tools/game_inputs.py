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
PC_VERSION = '2.1.1'
ANDROID = ROOT / 'GameFiles'
if not ANDROID.is_dir():
    ANDROID = ROOT.parent / 'GangstarWCH-Android'
LIBRARY = 'lib/armeabi/libsanangeles.so'
LIBRARY_SHA256 = 'fc019e42640be08f54c8689bc7539011fd003db65a29ab37b46c24ed679384a2'
MENU = 'newmenu_mahesh123.swf'
MENU_SHA256 = 'da8e015f008575d962482d02c49caa27bfb11b8d00a61ea917e8b8752f3cc604'
REQUIRED_DATA = ('font01.ttf', 'font02.ttf', 'menu.english', 'global.english', 'intro.mp4')


def _extended_path(folder):
    if os.name == 'nt':
        name = str(folder)
        if not name.startswith('\\\\?\\'):
            name = os.path.normpath(os.path.abspath(name))
            return Path('\\\\?\\UNC\\' + name[2:] if name.startswith('\\\\') else '\\\\?\\' + name)
    return Path(folder)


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


def _walk_dirs(folder, *, prefer_data=False, max_depth=64):
    # Match the host's breadth-first search, including on Windows with MAX_PATH enabled.
    root = _extended_path(folder)
    skip_data = False
    if prefer_data:
        data = root / 'Data'
        if data.is_dir():
            skip_data = True
            pending = deque([(data, 0)])
            while pending:
                path, depth = pending.popleft()
                yield path
                if depth < max_depth:
                    pending.extend((child, depth + 1) for child in _subfolders(path))
    pending = deque([(root, 0)])
    while pending:
        path, depth = pending.popleft()
        yield path
        if depth >= max_depth:
            continue
        for child in _subfolders(path):
            if depth == 0 and skip_data and child.name.lower() == 'data':
                continue
            pending.append((child, depth + 1))


def _zip_entry(archive, name):
    try:
        return archive.getinfo(name)
    except KeyError:
        wanted = name.replace('\\', '/').lower()
        for info in archive.infolist():
            if info.filename.replace('\\', '/').lower() == wanted:
                return info
    return None


def find_apk(folder):
    saw_apk = False
    saw_library = False
    for directory in _walk_dirs(folder, prefer_data=False):
        files = []
        try:
            with os.scandir(directory) as entries:
                for entry in entries:
                    try:
                        if entry.is_file(follow_symlinks=False) and entry.name.lower().endswith('.apk'):
                            files.append(Path(entry.path))
                    except OSError:
                        continue
        except OSError:
            continue
        for apk in sorted(files, key=lambda path: path.name):
            saw_apk = True
            try:
                with zipfile.ZipFile(apk) as archive:
                    info = _zip_entry(archive, LIBRARY)
                    if info is None:
                        continue
                    saw_library = True
                    data = archive.read(info)
            except (zipfile.BadZipFile, KeyError, OSError, RuntimeError):
                continue
            if hashlib.sha256(data).hexdigest() == LIBRARY_SHA256:
                return apk
    if not saw_apk:
        raise SystemExit(f'Missing APK. Put a 3.1.2 APK in {folder}.')
    if saw_library:
        raise SystemExit('Unsupported libsanangeles.so. Use a 3.1.2 APK with the original armeabi core library.')
    raise SystemExit(f'Unsupported APK. Could not find {LIBRARY} in the APK inside {folder}.')


@cache
def apk_path():
    return find_apk(ANDROID)


def apk_member(name):
    apk = apk_path()
    try:
        with zipfile.ZipFile(apk) as archive:
            info = _zip_entry(archive, name)
            if info is None:
                raise KeyError(name)
            data = archive.read(info)
    except (zipfile.BadZipFile, KeyError, OSError, RuntimeError) as error:
        raise SystemExit(f'Cannot read {name} from {apk.name}. Check your 3.1.2 APK.') from error
    if name == LIBRARY and hashlib.sha256(data).hexdigest() != LIBRARY_SHA256:
        raise SystemExit('Unsupported libsanangeles.so. Use the original 3.1.2 armeabi build.')
    return data


def _data_folders(folder):
    return _walk_dirs(folder, prefer_data=True)


class DataPack(NamedTuple):
    path: Path
    menu: bytes


def find_data(folder):
    """Select one matching pack without mixing files from different directories."""
    missing = None
    wrong_version = False
    fallback = None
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
            if hashlib.sha256(raw).hexdigest() != MENU_SHA256:
                wrong_version = True
                continue
            if (directory / 'allscripts.gmap').is_file():
                return DataPack(directory, raw)
            if fallback is None:
                fallback = DataPack(directory, raw)
        except OSError:
            continue
    if fallback is not None:
        return fallback
    if wrong_version:
        raise SystemExit(f'Unsupported {MENU}. Use the original 3.1.2 data pack.')
    raise SystemExit(f'Missing {missing or MENU}. Extract the complete 3.1.2 data pack into {folder}.')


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
