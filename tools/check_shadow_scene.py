"""Compare stock and WCH_SHADOW_AUDIT builds on one deterministic 3.1.2 replay.

After a matching full build, run:
    python tools/check_shadow_scene.py --sdk-root <SDK parent>
Omit the SDK for native-only testing. The runner recompiles both hosts in a
temporary source tree, uses fresh test profiles and never deploys to bin/.
Only CSVs, logs, capture digests and the input script are retained by default.
"""

import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import statistics
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FRAMES = 1900
SHOTS = (694, 721, 735, 750, 955, 1280, 1440, 1600, 1830)
FLAGS = getattr(subprocess, 'CREATE_NO_WINDOW', 0)


def route():
    # Empty profile. Start, skip the tutorials, turn in place, walk to the
    # car, enter, drive across the block and reverse towards the same trees.
    start = [(68, 500, 310), (119, 244, 330), (167, 909, 54),
             (490, 420, 423), (582, 420, 423)]
    for frame, x, y in start:
        yield frame, 0, 1, x, y
        yield frame + 3, 0, 0, x, y
    yield 678, -1, 1, 8, 0
    yield 681, -1, 0, 8, 0
    for frame in range(695, 750):
        yield frame, -2, 1, 58 if frame < 749 else 10, 0
    for frame, down, key in [(754, 1, 87), (1025, 0, 87), (1173, 1, 70),
                             (1177, 0, 70), (1265, 1, 87), (1280, 1, 65),
                             (1282, 0, 65), (1400, 0, 87), (1401, 1, 83), (1850, 0, 83)]:
        yield frame, -1, down, key, 0


def prepare(work, sdk):
    for folder in ('src', 'third_party'):
        shutil.copytree(ROOT / folder, work / folder)
    shutil.copyfile(ROOT / 'compile.cmd', work / 'compile.cmd')
    (work / 'build').mkdir()
    for name in ('imports.h', 'pc_text.h', 'runtime_plan.h', 'game.obj',
                 'app.ico', 'runtime.rc', 'runtime.bin'):
        shutil.copyfile(ROOT / 'build' / name, work / 'build' / name)
    if sdk:
        shutil.copyfile(sdk / 'XeSS-SDK-3.0.2/bin/libxess.dll', work / 'libxess.dll')


def build(work, sdk, audit):
    env = os.environ.copy()
    env['WCH_SDK_ROOT'] = str(sdk) if sdk else ''
    env['CL'] = '/DWCH_SHADOW_AUDIT' if audit else ''
    subprocess.run(['cmd.exe', '/d', '/c', 'compile.cmd'], cwd=work, env=env,
                   creationflags=FLAGS, check=True)
    shutil.copyfile(work / 'build/GangstarWCH.exe', work / 'host.exe')


def replay(work, out, tag, mode, audit, keep):
    print(f'Replaying {tag}', flush=True)
    profile = work / 'tests' / tag
    profile.mkdir(parents=True)
    (profile / 'pc-settings.ini').write_text(
        f'[PC]\nWidth=2560\nSMAA=0\nXeSS={mode}\nGlobalIllumination=1\n'
        'AmbientOcclusion=1\nEnhancedReflections=1\nDrawDistance=6\nNPCDensity=2\n',
        encoding='ascii')
    # Keep the original AO-only audit reference across the menu migration.
    args = [work / 'host.exe', '--offscreen', '--step', '--mute', '--no-sun-shadow', '--fps', '30',
            '--frames', str(FRAMES), '--profile', tag, '--tag', tag, '--script', out / 'route.txt']
    for frame in SHOTS:
        args.extend(['--capture', str(frame)])
    result = subprocess.run(args, cwd=work, creationflags=FLAGS, timeout=240)
    for file in work.glob(tag + '*'):
        if file.suffix in ('.log', '.csv'):
            shutil.copyfile(file, out / file.name)
    result.check_returncode()
    log = (out / f'{tag}.log').read_text(encoding='utf8', errors='replace')
    if (f'complete frames={FRAMES} ' not in log or 'unsupported=0' not in log
            or 'output=2560x1440' not in log or 'FX settings GTAO=1 reflections=1 SSGI=1' not in log):
        raise ValueError(f'{tag}: incomplete replay or unexpected display settings')
    sr = re.search(r'Temporal SR frames=(\d+)', log)
    active = re.search(r'Draw distance scale=6 applied frames=(\d+)', log)
    if mode and ('render=1707x960 output=2560x1440 XeSS=1' not in log
                 or not sr or not active or int(sr[1]) == 0 or sr[1] != active[1]):
        raise ValueError(f'{tag}: XeSS Quality did not run')
    # Builds without the SDK omit the temporal reconstruction counter.
    if not mode and ('render=2560x1440 output=2560x1440 XeSS=0' not in log or (sr and int(sr[1]))):
        raise ValueError(f'{tag}: expected native resolution')
    if (out / f'{tag}-shadow.csv').exists() != audit:
        raise ValueError(f'{tag}: unexpected instrumentation state')
    digests = {}
    for frame in SHOTS:
        bmp = work / f'{tag}-{frame}.bmp'
        image = bmp.read_bytes()
        if (struct.unpack_from('<ii', image, 18) != (2560, -1440)
                or statistics.pstdev(image[54::4 * 1697]) < 10):
            raise ValueError(f'{tag}: wrong size or blank capture at {frame}')
        digests[str(frame)] = hashlib.sha256(image).hexdigest()
        if keep and audit:
            shutil.copyfile(bmp, out / bmp.name)
    return digests


def rows(path):
    with path.open(encoding='utf8', newline='') as source:
        return list(csv.DictReader(source))


def check(value, message):
    if not value:
        raise ValueError(message)


def validate(out, name, hashes):
    control, probe = 'control-' + name, 'probe-' + name
    base = rows(out / f'{control}.csv')
    run = rows(out / f'{probe}.csv')
    audit = rows(out / f'{probe}-shadow.csv')
    check(len(base) == len(run) == len(audit) == FRAMES, 'incomplete frame logs')
    check(hashes[control] == hashes[probe], f'{name}: capture mismatch')
    ignored = {'end_ms', 'work_ms', 'interval_ms', 'present_interval_ms', 'present_call_ms'}
    for i, (a, b, c) in enumerate(zip(base, run, audit)):
        check(a['frame'] == b['frame'] == c['frame'] == str(i), f'frame sequence at {i}')
        changed = [k for k in a if k not in ignored and a[k] != b[k]]
        check(not changed, f'{name}: state changed at {i}: {changed}')
        check(c['invalid'] == '0' and c['grid_draws'] == c['matched_draws'],
              f'{name}: incomplete geometry match at {i}')
        if c['grid'] == '0':
            check(c['segments'] == c['palms'] == '0', f'stale casters at {i}')
    yaw = [float(r['view_yaw']) for r in run[694:751]]
    turn = sum(math.remainder(b - a, math.tau) for a, b in zip(yaw, yaw[1:]))
    check(abs(abs(turn) - math.tau) < .02, 'incomplete camera orbit')
    def position(i):
        return tuple(float(run[i][key]) for key in ('body_x', 'body_y'))
    check(run[1440]['driving'] == '1' and math.dist(position(694), position(1440)) > 70
          and math.dist(position(694), position(1600)) < 35, 'missing drive or return')
    valid = [x for x in audit if x['grid'] != '0']
    check(valid and any(int(x['expired']) for x in audit), 'missing scene or lifecycle gap')
    check(all(
        x['grid'] != '0' and int(x['segments']) and int(x['palms']) for x in audit[694:]),
        'scene data lost during play')
    details = {}
    for e in rows(out / f'{probe}-casters.csv'):
        if e['kind'] == 'palm' or 'building_' in e['atlas']:
            details.setdefault((e['kind'], e['id']), []).append(e)
    offscreen = {'grid': 0, 'palm': 0}
    later = offscreen.copy()
    returns = offscreen.copy()
    for (kind, _), history in details.items():
        first = next((i for i, e in enumerate(history) if int(e['submitted'])), None)
        if first is None:
            continue
        witnesses = [int(e['frame']) for e in history[:first]
                     if e['outside'] == '1' and 0 <= float(e['distance_m']) <= 150]
        if witnesses:
            offscreen[kind] += 1
            if witnesses[-1] >= 267:  # exclude menu and initial loading transitions
                later[kind] += 1
        near = [int(e['frame']) for e in history if int(e['submitted']) and 0 <= float(e['distance_m']) <= 150]
        if (any(694 <= f <= 750 for f in near) and any(f >= 1500 for f in near)
                and any(e['frame'] == '1440' and float(e['distance_m']) > 150 for e in history)):
            returns[kind] += 1
    check(all(later.values()) and all(returns.values()), 'no off-camera or returning samples')
    totals = {k: sum(int(x[k]) for x in valid) for k in
              ('grid_draws', 'matched_draws', 'submitted_palms', 'late_palms', 'character_draws',
               'character_ready', 'shared_character_buffer', 'vehicle_draws', 'vehicle_ready')}
    check(all(totals[k] for k in ('grid_draws', 'late_palms', 'character_draws', 'vehicle_draws')),
          'missing street activity')
    live = [x for x in valid if int(x['frame']) >= 123]
    late = sum(int(x['late_palms']) for x in live)
    count = sum(int(x['submitted_palms']) for x in live)
    gpu = rows(out / f'{control}-gpu.csv')
    check(len(gpu) == FRAMES, 'incomplete GPU timing')
    usable = [i for i in range(694, FRAMES) if i not in SHOTS]
    def timing(values):
        ordered = sorted(values)
        return {'median': round(statistics.median(ordered), 4),
                'p95': round(ordered[math.ceil(len(ordered) * .95) - 1], 4)}
    return dict(frames=FRAMES, grid_frames=len(valid), turn_degrees=round(math.degrees(turn), 2),
                cold_offscreen=offscreen, cold_from_267=later, left_and_returned=returns, **totals,
                gameplay_palm_matches=count, gameplay_late_palms=late,
                baseline_gpu_ms=timing(float(gpu[i]['gpu_ms']) for i in usable),
                baseline_work_ms=timing(float(base[i]['work_ms']) for i in usable),
                audit_collect_ms=timing(float(audit[i]['collect_ms']) for i in usable))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--sdk-root', type=Path, default=os.environ.get('WCH_SDK_ROOT') or None)
    cli.add_argument('--out', type=Path, help='New evidence folder (default: unique folder under build/)')
    cli.add_argument('--keep-captures', action='store_true', help='Keep one BMP per matched pair')
    args = cli.parse_args()
    sdk = args.sdk_root.resolve() if args.sdk_root else None
    modes = ['native', 'quality'] if sdk else ['native']
    if args.out:
        out = args.out.resolve()
        out.mkdir(parents=True, exist_ok=False)
    else:
        out = Path(tempfile.mkdtemp(prefix='scene-evidence-', dir=ROOT / 'build'))
    print(f'Evidence: {out}', flush=True)
    (out / 'route.txt').write_text(''.join(' '.join(map(str, r)) + '\n' for r in route()), encoding='ascii')
    hashes = {}
    with tempfile.TemporaryDirectory(prefix='scene-test-', dir=ROOT) as temp:
        work = Path(temp)
        prepare(work, sdk)
        for audit in (False, True):
            build(work, sdk, audit)
            for mode, name in enumerate(modes):
                tag = ('probe-' if audit else 'control-') + name
                hashes[tag] = replay(work, out, tag, mode, audit, args.keep_captures)
    (out / 'captures.json').write_text(json.dumps(hashes, indent=2), encoding='ascii')
    report = {name: validate(out, name, hashes) for name in modes}
    (out / 'summary.json').write_text(json.dumps(report, indent=2), encoding='ascii')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
