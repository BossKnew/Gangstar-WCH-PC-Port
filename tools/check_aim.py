"""Replay close-range attacks and mouse aiming after Build.ps1."""
import csv
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from game_inputs import ROOT


def new_game(scale):
    for tick, x, y in ((68, 500, 310), (119, 244, 330), (167, 909, 54),
                       (330, 904, 57), (460, 903, 58)):
        yield f'{tick * scale} 0 1 {x} {y}'
        yield f'{(tick + 3) * scale} 0 0 {x} {y}'


def inputs(scale):
    yield from new_game(scale)
    # Walk up to a nearby NPC.
    for tick, event in (
        (485, '-1 1 87 0'), (700, '-2 2 480 0'), (890, '-1 0 87 0'),
        # Release attack with a one-count mouse movement, then hold RMB.
        (895, '-1 1 1 0'), (897, '-1 0 1 0'), (897, '-2 2 1 0'),
        (900, '-1 1 2 0'), (903, '-1 0 2 0'),
        # Attack again with Space. Tap RMB within one frame to unlock.
        (915, '-1 1 32 0'), (917, '-1 0 32 0'), (918, '-2 2 1 1'),
        (929, '-1 1 2 0'), (929, '-1 0 2 0'),
        # Turn the free camera and aim from an unlocked state.
        (935, '-2 2 18 0'), (965, '-1 1 2 0'), (990, '-1 0 2 0'),
    ):
        yield f'{tick * scale} {event}'


def melee_inputs(scale):
    yield from new_game(scale)
    # Drive to the phone booth. The tutorial and steering timing differ by FPS.
    confirm, turn_end = (1240, 1253) if scale == 1 else (1245, 1252)
    for tick, event in (
        (485, '-1 1 87 0'), (810, '-1 0 87 0'),
        (904, '-1 1 70 0'), (908, '-1 0 70 0'), (1095, '-1 1 87 0'),
        (confirm, '-1 1 13 0'), (confirm + 3, '-1 0 13 0'),
        (1250, '-1 1 65 0'), (turn_end, '-1 0 65 0'),
        (1324, '-1 0 87 0'), (1324, '-1 1 83 0'), (1335, '-1 0 83 0'),
        (1336, '-1 1 70 0'), (1338, '-1 0 70 0'),
        # Skip the cutscene, dismiss the hint and switch to fists.
        (1450, '-1 1 8 0'), (1453, '-1 0 8 0'),
        (1474, '0 1 677 48'), (1477, '0 0 677 48'), (1480, '-3 2 120 0'),
    ):
        yield f'{tick * scale} {event}'
    # At 30 FPS each release shares a frame with the next press. At 60 FPS
    # the opponent interrupts a punch, leaving the native punch flag set.
    duration = 5 if scale == 1 else 2
    for tick in range(1500, 1630, 5):
        yield f'{tick * scale} -1 1 1 0'
        yield f'{(tick + duration) * scale} -1 0 1 0'


def replay(fps, name, events, frames):
    build = ROOT / 'build'
    profiles = build / 'tests'
    profiles.mkdir(exist_ok=True)
    tag = f'check-{name}-{fps}'
    with TemporaryDirectory(dir=profiles) as folder:
        profile = Path(folder)
        (profile / 'pc-settings.ini').write_text('[PC]\nWidth=1280\n', 'ascii')
        script = profile / 'inputs.txt'
        script.write_text('\n'.join(events), 'ascii')
        subprocess.run([build / 'GangstarWCH.exe', '--offscreen', '--step', '--mute',
                        '--fps', str(fps), '--frames', str(frames), '--script', script,
                        '--profile', profile.name, '--tag', tag], check=True, timeout=120)
    with (build / f'{tag}.csv').open(newline='') as stream:
        rows = list(csv.DictReader(stream))
    if len(rows) != frames:
        raise AssertionError(f'{fps} FPS replay ended at {len(rows)} of {frames} frames')
    return rows


def check(fps):
    scale = fps // 30
    rows = replay(fps, 'aim', inputs(scale), 1000 * scale)
    for start, release, end in ((895, 903, 915), (915, 929, 965), (965, 990, 1000)):
        target = rows[start * scale]['player_target']
        if not target or target == '0':
            raise AssertionError(f'{fps} FPS failed to acquire a target at frame {start * scale}')
        for frame in range(start * scale, end * scale):
            row = rows[frame]
            if frame < release * scale:
                if row['player_target'] != target:
                    raise AssertionError(f'{fps} FPS lost or switched target at frame {frame}')
            elif row['player_target'] != '0' or row['camera_mode'] != '0':
                raise AssertionError(f'{fps} FPS still locked at frame {frame}')
    print(f'OK  {fps} FPS attack lock, RMB release and manual aim')


def check_melee(fps):
    scale = fps // 30
    rows = replay(fps, 'melee', melee_inputs(scale), 1720 * scale)
    fight = rows[1500 * scale:]
    if fight[0]['camera_mode'] != '1' or fight[0]['player_target'] in ('', '0'):
        raise AssertionError(f'{fps} FPS failed to engage the phone booth opponent')
    # A lock alone also occurs when stuck. Winning starts the next cutscene.
    if not any(row['camera_mode'] == '3' and row['player_target'] == '0' for row in fight):
        raise AssertionError(f'{fps} FPS repeated clicks did not finish the fight')
    print(f'OK  {fps} FPS phone booth fight with repeated left clicks')


if __name__ == '__main__':
    for fps in (30, 60):
        check(fps)
        check_melee(fps)
