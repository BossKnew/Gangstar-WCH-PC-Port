"""After Build.ps1, check both data finders using the local 3.1.2 inputs."""
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

from game_inputs import MENU, REQUIRED_DATA, ROOT, apk_path, data_pack, find_data


def check_layout(relative):
    with TemporaryDirectory(dir=ROOT / 'build') as tmp:
        root = Path(tmp)
        exe = shutil.copyfile(ROOT / 'bin/GangstarWCH.exe', root / 'GangstarWCH.exe')
        files = root / 'GameFiles'
        target = files / relative
        target.mkdir(parents=True)
        shutil.copyfile(apk_path(), files / 'original.apk')
        # Only copy inputs used by --verify-files, including the language cache.
        source = data_pack().path
        for name in (MENU, *REQUIRED_DATA):
            shutil.copyfile(source / name, target / name)
        for path in source.glob('*.english*'):
            shutil.copyfile(path, target / path.name)

        data = files / 'Data'
        if target != data:
            # Neither an incomplete pack nor a wrong version may hide a good one.
            data.mkdir(exist_ok=True)
            shutil.copyfile(source / MENU, data / MENU)
            wrong = data / '00-wrong'
            wrong.mkdir()
            for name in REQUIRED_DATA:
                (wrong / name).touch()
            (wrong / MENU).write_bytes(b'wrong version')
        if not find_data(files).path.samefile(target):
            raise AssertionError(f'Build tools selected the wrong folder for {relative}')
        run = subprocess.run([exe, '--verify-files'], timeout=30)
        log = (root / 'run.log').read_text('utf-8')
        selected = next((line.split('Data folder ', 1)[1] for line in log.splitlines()
                         if 'Data folder ' in line), None)
        if run.returncode or not selected or not target.samefile(selected):
            raise AssertionError(log)
        print(f'OK  GameFiles/{relative}')


if __name__ == '__main__':
    for layout in ('Data', 'Data/Gangstar-OBB', 'Data/gameloft/games/gangstar',
                   'Data/备份 1/Android/1/2/3/4/5/6/7/8/9/10/原版', 'Legacy-OBB'):
        check_layout(layout)
