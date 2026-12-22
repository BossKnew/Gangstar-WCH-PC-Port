"""Deploy the host and optionally create one portable, allowlisted release."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
from zipfile import ZIP_DEFLATED, ZipFile

from game_inputs import PACKS, PC_VERSION, ROOT, active_packs, apk_path

SL = 'Streamline-SDK-v2.14.16'
AMD = 'FidelityFX-SDK-2.4.0'
INTEL = 'XeSS-SDK-3.0.2'
RUNTIMES = {
    SL + '/bin/x64': ('sl.interposer', 'sl.common', 'sl.dlss', 'nvngx_dlss', 'sl.dlss_g',
                      'nvngx_dlssg', 'sl.reflex', 'sl.pcl'),
    AMD + '/Kits/FidelityFX/signedbin': ('amd_fidelityfx_loader_dx12', 'amd_fidelityfx_upscaler_dx12',
                                        'amd_fidelityfx_framegeneration_dx12'),
    INTEL + '/bin': ('libxess', 'libxess_fg', 'libxell'),
}
NOTICES = {
    'Streamline.txt': SL + '/license.txt',
    'Streamline-third-party.md': SL + '/3rd-party-licenses.md',
    'NVIDIA-DLSS.txt': SL + '/bin/x64/nvngx_dlss.license.txt',
    'NVIDIA-Reflex.txt': SL + '/bin/x64/reflex.license.txt',
    'FidelityFX.md': AMD + '/docs/license.md',
    'FidelityFX-kit.md': AMD + '/Kits/FidelityFX/docs/license.md',
    'FidelityFX-third-party.md': AMD + '/3rdpartynotice.md',
    'XeSS.txt': INTEL + '/LICENSE.txt',
    'XeSS-third-party.txt': INTEL + '/third-party-programs.txt',
}


def files(sdk, packs):
    yield 'GangstarWCH.exe', ROOT / 'build/GangstarWCH.exe'
    yield 'LICENSE', ROOT / 'LICENSE'
    yield 'licenses/SMAA.txt', ROOT / 'third_party/smaa/LICENSE.txt'
    if packs:
        yield 'licenses/SourceHanSans-OFL.txt', ROOT / 'third_party/SourceHanSans-OFL.txt'
    if any(p.extension == 'russian' for p in packs):
        yield 'licenses/Rubik-OFL.txt', ROOT / 'third_party/Rubik-OFL.txt'
    if sdk:
        for folder, names in RUNTIMES.items():
            for name in names:
                yield name + '.dll', Path(sdk) / folder / (name + '.dll')
        for name, path in NOTICES.items():
            yield 'licenses/' + name, Path(sdk) / path


def deploy(release):
    sdk = os.environ.get('WCH_SDK_ROOT')
    packs = active_packs()
    if release and (not sdk or packs != PACKS):
        raise SystemExit('A full release requires all three graphics SDKs and all local language packs.')
    manifest = dict(files(sdk, packs))
    for name, path in manifest.items():
        if not path.is_file() or not path.stat().st_size:
            raise SystemExit(f'Missing release dependency: {path}')
        dest = ROOT / 'bin' / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, dest)
        if name.endswith('.dll'):
            shutil.copyfile(path, ROOT / 'build' / name)
    # The decoder and DEFLATE reader have the same MIT notice.
    stb = (ROOT / 'third_party/stb_vorbis.c').read_text('utf-8')
    notice = stb.split('ALTERNATIVE A - ')[1].split('-----')[0]
    credit = ROOT / 'bin/licenses/stb.txt'
    credit.write_text('stb_vorbis.c and stb_image.h\n\n' + notice, encoding='utf-8')
    manifest['licenses/stb.txt'] = credit
    if not release:
        return
    out = ROOT / 'Release'
    out.mkdir(exist_ok=True)
    archive = out / f'GangstarWCH-PC-{PC_VERSION}-Windows-x64.zip'
    staging = archive.with_suffix('.zip.tmp')
    digest = hashlib.sha256(apk_path().read_bytes()).hexdigest()
    guide = (ROOT / 'docs/player-guide.txt').read_text('utf-8')
    guide = guide.replace('{PC_VERSION}', PC_VERSION).replace('{APK_SHA256}', digest)
    # No recursive packaging. Exclude installs, user settings, caches, game
    # inputs, generated menus and any unrelated local or debug DLLs.
    with ZipFile(staging, 'w', ZIP_DEFLATED, compresslevel=6) as bundle:
        for name, path in manifest.items():
            bundle.write(path, name)
        bundle.writestr('README.txt', guide.encode('utf-8-sig'))
        bundle.writestr('GameFiles/Put-APK-here.txt', 'Put your single unmodified 3.1.2 APK here.\r\n')
        bundle.writestr('GameFiles/Data/Put-extracted-data-here.txt',
                        'Put the unpacked data files here, including newmenu_mahesh123.swf and intro.mp4.\r\n')
    with ZipFile(staging) as bundle:
        if bundle.testzip() is not None:
            raise SystemExit('ZIP integrity check failed')
    staging.replace(archive)
    print(archive)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--release', action='store_true')
    deploy(parser.parse_args().release)
