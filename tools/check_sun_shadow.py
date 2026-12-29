"""Compare Enhanced Shadows with an AO-only control in the same binary.

Run after a full build. Optional --sdk-root adds the XeSS Quality pair.
All runs use isolated profiles. --keep-captures retains the visual checks.
"""

import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re
import shutil
import statistics
import struct
import subprocess
import tempfile

from check_shadow_scene import FLAGS, FRAMES, ROOT, build, check, prepare, route, rows


def street():
    # Dismiss the hints and continue across the intersection to the sunlit wall.
    yield from (e for e in route() if e[0] < 1400)
    for frame in (761, 801, 1258, 1355, 1413):
        yield frame, 0, 1, 677, 49
        yield frame + 3, 0, 0, 677, 49


def crossing():
    # Take the right turn instead of stopping at the shop. The car travels
    # over 200 metres from spawn and crosses two palm shadows.
    yield from street()
    yield 1388, -1, 1, 68, 0
    yield 1412, -1, 0, 68, 0
    yield 1770, -1, 0, 87, 0


def palm():
    # Turn and walk into the palm shadow. Pause, change resolution and resume.
    yield from (e for e in street() if e[0] <= 845)
    yield 846, -1, 0, 87, 0
    for frame in range(868, 879):
        yield frame, -2, 1, 32, 12
    for frame in range(925, 938):
        yield frame, -2, 1, 0, 17
    yield 960, -1, 1, 87, 0
    yield 1030, -1, 0, 87, 0
    for frame in range(1060, 1073):
        yield frame, -2, 1, -15, 7
    yield 1100, -1, 1, 27, 0
    yield 1104, -1, 0, 27, 0
    for frame, x, y in [(1150, 542, 560), (1205, 140, 305), (1250, 488, 155),
                        (1300, 140, 455), (1350, 844, 155), (1405, 97, 560), (1455, 97, 560)]:
        yield frame, 0, 1, x, y
        yield frame + 3, 0, 0, x, y


def scripts(out):
    for name, events in [('drive', route()), ('street', street()), ('palm', palm()), ('crossing', crossing()),
                         ('resume', [(68, 0, 1, 500, 310), (71, 0, 0, 500, 310),
                                     (119, 0, 1, 244, 250), (122, 0, 0, 244, 250)])]:
        (out / (name + '.txt')).write_text(
            ''.join(' '.join(map(str, e)) + '\n' for e in sorted(events)), encoding='ascii')


def replay(work, out, tag, flag='', mode=0, script='drive', frames=FRAMES, *,
           effects=1, shots=(), debug=False, resume=None, paced=False, static_only=False):
    print('Replaying', tag, flush=True)
    profile = work / 'tests' / tag
    if resume:
        shutil.copytree(work / 'tests' / resume, profile)
    else:
        profile.mkdir(parents=True)
    ao, gi, reflect = (effects,) * 3 if isinstance(effects, int) else effects
    (profile / 'pc-settings.ini').write_text(
        f'[PC]\nWidth=2560\nSMAA=0\nXeSS={mode}\nGlobalIllumination={gi}\n'
        f'AmbientOcclusion={ao}\nEnhancedReflections={reflect}\nDrawDistance=6\nNPCDensity=2\n',
        encoding='ascii')
    command = [work / 'host.exe', '--offscreen', '--mute', '--fps', '60' if paced else '30',
               '--frames', str(frames), '--profile', tag, '--tag', tag, '--script', out / (script + '.txt')]
    if not paced:
        command.append('--step')
    command.extend(flag.split())
    if static_only:
        command.append('--sun-static')
    if debug:
        command.append('--d3d-debug')
    for frame in shots:
        command.extend(['--capture', str(frame)])
    result = subprocess.run(command, cwd=work, creationflags=FLAGS, timeout=240)
    for f in work.glob(tag + '*'):
        if f.suffix in ('.csv', '.log'):
            shutil.copyfile(f, out / f.name)
    result.check_returncode()
    log = (out / (tag + '.log')).read_text(encoding='utf8', errors='replace')
    settings = f'FX settings GTAO={ao} reflections={reflect} SSGI={gi}'
    size = '1707x960' if mode else '2560x1440'
    check(f'complete frames={frames} ' in log and 'unsupported=0' in log
          and f'render={size} output=2560x1440 XeSS={mode}' in log, tag + ': wrong render path')
    flags = set(flag.split())
    sunlight = static_only or (bool(ao) and '--no-sun-shadow' not in flags) or any(
        f.startswith('--inspect-sun-') or f in ('--sun-shadow', '--sun-static', '--inspect-gi-wall',
                                               '--inspect-gi-ground') for f in flags)
    if ao or gi or reflect or sunlight:
        check(settings in log, tag + ': wrong effect settings')
    if mode:
        temporal = re.search(r'Temporal SR frames=(\d+)', log)
        active = re.search(r'Draw distance scale=6 applied frames=(\d+)', log)
        check(temporal and active and int(temporal[1]) and temporal[1] == active[1],
              tag + ': missing XeSS frames')
    check((out / (tag + '-sun.csv')).exists() == sunlight, tag + ': unexpected sun instrumentation')
    return log


def marks(values):
    x = sorted(values)
    check(x and all(math.isfinite(v) and 0 <= v < 10000 for v in x), 'invalid timing')
    return dict(median=round(statistics.median(x), 5), p95=round(x[math.ceil(.95 * len(x)) - 1], 5))


def measure(out, off, on):
    # Stable scripted gameplay, no captures, no loading or first-use PSOs.
    a, b = [rows(out / (tag + '.csv')) for tag in (off, on)]
    check(len(a) == len(b) == FRAMES and b[1440]['driving'] == '1', 'incomplete driving run')
    ignored = {'end_ms', 'work_ms', 'interval_ms', 'present_interval_ms', 'present_call_ms'}
    for i, (x, y) in enumerate(zip(a, b)):
        diff = [k for k in x if k not in ignored and x[k] != y[k]]
        check(not diff and x['frame'] == str(i), f'{on}: changed game or draw state at {i}: {diff}')
    indexes = range(694, FRAMES)
    gpu = [[float(x['gpu_ms']) for x in rows(out / (tag + '-gpu.csv'))] for tag in (off, on)]
    sun = {int(x['frame']): x for x in rows(out / (on + '-sun.csv'))}
    check(set(sun) == set(range(123, FRAMES)), on + ': unexpected pass lifetime')
    check(all(x['palms'] == '307' and int(x['rebuild']) == (i == 123)
              for i, x in sun.items()), on + ': missing caster or cache invalidation')
    for axis, expected in zip('xyz', (-620.935, -781.305, 63.25)):
        check(all(abs(float(sun[i]['glow_d' + axis]) - expected) < .1 for i in indexes),
              on + ': unexpected glow offset')
    def peak(tag):
        return float(re.search(r'peak local usage ([\d.]+)', (out / (tag + '.log')).read_text(
            encoding='utf8', errors='replace'))[1])
    upload = re.search(r'Sun peak upload (\d+) of (\d+) bytes at frame (\d+)',
                       (out / (on + '.log')).read_text(encoding='utf8', errors='replace'))
    check(upload and int(upload[1]) <= int(upload[2]) == 64 << 20, 'upload arena limit')
    check(all(int(sun[i]['actor_bytes']) <= int(sun[i]['upload_bytes']) for i in indexes),
          'actor references exceeded current frame upload')
    return dict(frames=len(indexes), **{key: marks(float(sun[i][key]) for i in indexes)
                                        for key in ('depth_ms', 'apply_ms', 'cpu_ms')},
                peak_upload_bytes=int(upload[1]), peak_frame=int(upload[3]),
                play_upload_bytes=max(int(sun[i]['upload_bytes']) for i in indexes),
                actor_bytes=max(int(sun[i]['actor_bytes']) for i in indexes),
                people_draws=sum(int(x['people']) for x in sun.values()),
                vehicle_draws=sum(int(x['cars']) for x in sun.values()),
                pass_ms=marks(float(sun[i]['depth_ms']) + float(sun[i]['apply_ms']) for i in indexes),
                first_cpu_ms=float(sun[123]['cpu_ms']),
                gpu_off=marks(gpu[0][i] for i in indexes), gpu_on=marks(gpu[1][i] for i in indexes),
                work_off=marks(float(a[i]['work_ms']) for i in indexes),
                work_on=marks(float(b[i]['work_ms']) for i in indexes),
                peak_mib=[peak(off), peak(on)])


def benchmark(work, out, sdk, repeats):
    results = {}
    for mode, name in enumerate(['native', 'quality'] if sdk else ['native']):
        results[name] = []
        for n in range(repeats):
            off, on = [f'{name}-{n}-{label}' for label in ('off', 'on')]
            for tag in ((on, off) if n % 2 else (off, on)):
                replay(work, out, tag, '' if tag == on else '--no-sun-shadow', mode)
            results[name].append(measure(out, off, on))
            (out / 'timings.json').write_text(json.dumps(results, indent=2), encoding='ascii')
    return results


def bitmap(work, tag, frame, width=2560):
    data = (work / f'{tag}-{frame}.bmp').read_bytes()
    check(struct.unpack_from('<ii', data, 18) == (width, -width * 9 // 16), f'wrong size {tag}-{frame}')
    pixels = data[54::4]
    check(len(pixels) == width * width * 9 // 16 and statistics.pstdev(pixels[::1697]) > 10,
          f'blank capture {tag}-{frame}')
    return pixels


def paced_runs(work, out, sdk):
    # Same controls at 60 Hz. Real elapsed time drives simulation, so
    # compare cadence to the budget, not individual poses across runs.
    events = ((2 * f, *event) for f, *event in route())
    (out / 'realtime.txt').write_text(
        ''.join(' '.join(map(str, e)) + '\n' for e in events), encoding='ascii')
    stats = {}
    for mode, tag in enumerate(['live-native', 'live-quality'] if sdk else ['live-native']):
        replay(work, out, tag, '', mode, 'realtime', 3720, paced=True)
        start = 1388
        frames = rows(out / f'{tag}.csv')[start:]
        gpu = rows(out / f'{tag}-gpu.csv')[start:]
        sun = rows(out / f'{tag}-sun.csv')
        dt = [float(r['interval_ms']) for r in frames]
        driving = sum(int(r['driving']) for r in frames)
        check(driving and len(dt) == 3720 - start and
              {int(r['frame']) for r in sun if int(r['frame']) >= start} == set(range(start, 3720)),
              tag + ': incomplete paced route')
        stats[tag] = dict(frames=len(dt), driving=driving, sun_frames=len(sun),
                          mean_fps=1000 / statistics.mean(dt), interval=marks(dt),
                          interval_max=max(dt), over20=sum(t > 20 for t in dt),
                          work=marks(float(r['work_ms']) for r in frames),
                          gpu=marks(float(r['gpu_ms']) for r in gpu),
                          sun_gpu=marks(float(r['depth_ms']) + float(r['apply_ms']) for r in sun
                                        if int(r['frame']) >= start))
    (out / 'realtime.json').write_text(json.dumps(stats, indent=2), encoding='ascii')


def alignment(work, out):
    # Register the central square by the measured displacement of the snapped
    # light-space origin. The debug viewport scales 2048 texels to 1440 pixels.
    data = {int(row['frame']): row for row in rows(out / 'depth-sun.csv')}
    start = bitmap(work, 'depth', 694)
    errors = {}
    for f in (721, 750):
        image = bitmap(work, 'depth', f)
        x, y = [round((int(data[f][key]) - int(data[694][key])) * 1440 / 2048)
                for key in ('cell_x', 'cell_y')]
        check(abs(x) < 60 and abs(y) < 60, 'unexpected orbit displacement')
        histogram = Counter()
        for row in range(60, 1380):
            i = row * 2560 + 620
            j = i + y * 2560 - x
            histogram.update(abs(a - b) for a, b in zip(start[i:i + 1320], image[j:j + 1320]))
        share = sum(n for d, n in histogram.items() if d <= 2) / histogram.total()
        check(share >= .99, f'sun depth changed on orbit at {f}')
        errors[f] = dict(shift=[-x, y], within_two=share)
    return errors


def visuals(work, out, sdk, debug):
    # Isolate the feature from both indirect lighting and reflections.
    logs = {}
    for name, flag in [('off', '--no-sun-shadow'), ('on', '--sun-shadow'), ('mask', '--inspect-sun-mask')]:
        replay(work, out, 'street-' + name, flag, script='street', frames=1540,
               shots=(80, 694, 835, 1360, 1443, 1480, 1520))
        logs[name] = replay(work, out, 'palm-' + name, flag, script='palm', frames=1550,
                            shots=(80, 884, 1030, 1085, 1120, 1275, 1500), debug=debug, effects=0)
    replay(work, out, 'depth', '--inspect-sun-depth', script='drive', frames=754,
           shots=(694, 721, 750), effects=0)
    replay(work, out, 'resume', '--sun-shadow', script='resume', frames=500,
           resume='street-on', shots=(110, 320))
    check(all(abs(float(row['glow_dz']) - 63.25) < .1 for row in rows(out / 'resume-sun.csv')[180:]),
          'glow changed after loading')
    check(len(rows(out / 'resume-sun.csv')) == 377, 'missing world after loading')
    for kind, frame in [('street', 80), ('palm', 80), ('palm', 1120), ('palm', 1275)]:
        for name in ('on', 'mask'):
            check((work / f'{kind}-off-{frame}.bmp').read_bytes() ==
                  (work / f'{kind}-{name}-{frame}.bmp').read_bytes(), f'menu changed at {frame}')
    warnings = {name: Counter(re.findall(r'D3D debug severity=\d+ id=(\d+)', log))
                for name, log in logs.items()}
    for name in ('on', 'mask'):
        log = logs[name]
        check(not (warnings[name] - warnings['off']), f'new D3D debug warnings: {warnings}')
        check('output=1920x1080 XeSS=0' in log, 'missing resolution change')
        if sdk:
            check('render=1280x720 output=1920x1080 XeSS=1' in log and
                  re.search(r'Temporal SR frames=[1-9]', log), 'resize or temporal recovery failed')
        active = {int(r['frame']) for r in rows(out / f'palm-{name}-sun.csv')}
        check(1085 in active and not active.intersection(range(1120, 1455)) and 1500 in active,
              'shadow pass lifetime across pause')
    # The diagonal shadow crosses the upper shop wall and continues onto the road.
    wall = bitmap(work, 'street-mask', 1443)
    check(wall[200 * 2560 + 1080] < 10 and wall[200 * 2560 + 1900] > 245 and
          wall[1300 * 2560 + 1900] < 10, 'wall or road shadow missing')
    # Require several separated leaves with actual gaps, not just a bounding rectangle.
    crown = bitmap(work, 'palm-mask', 1030)
    # The PCF transition includes fractional visibility. Count distinct
    # dark and bright runs across the fronds instead of exact-white pixels.
    def separated(y):
        line = crown[y * 2560 + 1024:y * 2560 + 2010]
        bands = ''.join('D' if c < 100 else 'L' if c > 215 else '.' for c in line)
        return len(re.findall('D{16,}', bands)) >= 4 and len(re.findall('L{12,}', bands)) >= 2
    passed = sum(separated(y) for y in range(630, 705))
    check(passed >= 25, 'missing alpha-tested palm silhouette')
    for name, frame, width in [('street', 1443, 2560), ('palm', 1030, 2560), ('palm', 1500, 1920)]:
        before, after = [bitmap(work, name + '-' + state, frame, width) for state in ('off', 'on')]
        check(sum(a - b > 10 for a, b in zip(before[::41], after[::41])) > 500,
              f'missing final shading at {frame}')
    return dict(depth=alignment(work, out), leaf_rows=passed, debug=debug, warnings=warnings)


def motion(work, out):
    # The static-only pass still draws the same cars and people as receivers.
    # Mask differences therefore isolate their contribution as casters.
    shots = (694, 835, 844, 925, 952, 1090, 1300, 1335, 1431,
             1495, 1518, 1535, 1620, 1710, 1722, 1750)
    exits = (
        # First frame without the body draw, last frame, road region, minimum shadow area.
        (1442, 1446, (1920, 1010, 640, 430), 40000),
        (1543, 1546, (0, 820, 215, 195), 8000),
    )
    mask_shots = shots + tuple(f for start, end, *_ in exits for f in range(start - 1, end + 1))
    for tag, flag, captures, static in [
        ('cross', '--sun-shadow', shots, False),
        ('fixed', '--sun-static', (835, 925, 1090, 1300, 1335, 1620, 1722), True),
        ('dynamic-mask', '--inspect-sun-mask', mask_shots, False),
        ('fixed-mask', '--inspect-sun-mask', mask_shots, True),
        ('splits', '--inspect-sun-cascades', (694, 1335, 1518, 1722), False),
    ]:
        replay(work, out, tag, flag, script='crossing', frames=1780, shots=captures,
               static_only=static and flag != '--sun-static')
    game = rows(out / 'cross.csv')
    active = {int(x['frame']): x for x in rows(out / 'cross-sun.csv')}
    check(all(x['people'] == x['cars'] == x['extra_bodies'] == x['actor_bytes'] == '0'
              for x in rows(out / 'fixed-mask-sun.csv')), 'static control contains actors')
    check(set(active) == set(range(123, 1780)), 'shadow pass lost across blocks')
    distance = math.dist(*(tuple(float(game[f][k]) for k in ('body_x', 'body_y')) for f in (694, 1750)))
    check(distance > 200 and game[1750]['driving'] == '1', 'short drive')
    check(abs(float(game[1380]['view_yaw']) - float(game[1420]['view_yaw'])) > .45, 'no turn')
    for tag in ('dynamic-mask', 'fixed-mask', 'fixed', 'splits'):
        state = rows(out / (tag + '.csv'))
        check(len(state) == len(game) and all(
            a[k] == b[k] for a, b in zip(game, state)
            for k in ('world_ms', 'body_x', 'body_y', 'view_yaw', 'driving', 'scene_draws', 'scene_triangles')
        ), tag + ': different gameplay or scene order')

    def region(tag, f, x, y, w, h, stride=1):
        plane = bitmap(work, tag, f)
        return b''.join(plane[j * 2560 + x:j * 2560 + x + w:stride] for j in range(y, y + h, stride))

    changes = {}
    previous = None
    for f in (835, 844, 925, 952, 1300, 1335, 1620, 1722):
        kind = 'people' if f < 1200 else 'cars'
        check(int(active[f][kind]) > 0, f'missing {kind} at {f}')
        base, full = [region(t, f, 1220, 1020, 820, 415, 3) for t in ('fixed-mask', 'dynamic-mask')]
        silhouette = bytes(a - b > 150 for a, b in zip(base, full))
        changes[f] = sum(silhouette)
        check(changes[f] > 2500, f'missing actor shadow at {f}')
        if previous is not None and f in (844, 952, 1335):
            check(sum(x != y for x, y in zip(previous, silhouette)) > 1000, f'frozen silhouette at {f}')
        previous = silhouette

    # A parked vehicle crosses the right edge, then another crosses the left.
    # Their shadows must still move out of view after the camera culls them.
    edge_pixels = {}
    for start, end, rect, minimum in exits:
        for f in range(start - 1, end + 1):
            base, full = [region(t, f, *rect) for t in ('fixed-mask', 'dynamic-mask')]
            edge_pixels[f] = sum(a - b > 100 for a, b in zip(base, full))
        check(int(active[start]['extra_bodies']) > 0 and edge_pixels[start] > minimum,
              f'offscreen vehicle lost its shadow at {start}')
        check(all(edge_pixels[f] < edge_pixels[f - 1] for f in range(start, end + 1))
              and edge_pixels[end] < 500, f'vehicle shadow stalled near the edge at {end}')

    # Upper trunk and rear glass stay in this rectangle while driving. Confirm
    # occlusion in the static-caster mask as well, excluding vehicle self-shadow.
    glass = {}
    for f in (1495, 1518, 1535, 1710, 1722, 1750):
        roi = region('fixed-mask', f, 1170, 955, 230, 160)
        ratio = sum(x < 100 for x in roi) / len(roi)
        check(ratio > .35 if f in (1518, 1722) else ratio < .05, f'canopy crossing at {f}')
        glass[f] = round(ratio, 4)
    blends = {}
    for f in (694, 1335, 1518, 1722):
        data = (work / f'splits-{f}.bmp').read_bytes()
        # RGB = near, middle and far. Only the last band fades into black.
        counts = [0, 0, 0]
        for b, g, r in zip(data[54::4 * 17], data[55::4 * 17], data[56::4 * 17]):
            check(r + g + b <= 256 and (not (r or g) or r + g + b >= 254), 'cascade weight gap')
            counts[0] += r > 5 and g > 5
            counts[1] += g > 5 and b > 5
            counts[2] += g == 0 and 5 < b < 250
        check(min(counts) > 100, f'missing transition at {f}')
        blends[f] = counts
    return dict(distance_m=round(distance, 2), moving_samples=changes, edge_pixels=edge_pixels,
                glass_shadow=glass, blends=blends)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--sdk-root', type=Path)
    cli.add_argument('--out', type=Path)
    cli.add_argument('--repeats', type=int, default=2, choices=range(1, 6))
    cli.add_argument('--keep-captures', action='store_true')
    cli.add_argument('--d3d-debug', action='store_true')
    cli.add_argument('--paced', action='store_true', help='also test offscreen 60 Hz cadence in real time')
    args = cli.parse_args()
    sdk = args.sdk_root.resolve() if args.sdk_root else None
    if args.out:
        out = args.out.resolve()
        out.mkdir(parents=True)
    else:
        out = Path(tempfile.mkdtemp(prefix='sun-evidence-', dir=ROOT / 'build'))
    print('Evidence:', out, flush=True)
    scripts(out)
    with tempfile.TemporaryDirectory(prefix='sun-test-', dir=ROOT) as temp:
        work = Path(temp)
        prepare(work, sdk)
        build(work, sdk, False)
        benchmark(work, out, sdk, args.repeats)
        if args.paced:
            paced_runs(work, out, sdk)
        results = visuals(work, out, sdk, args.d3d_debug)
        results['motion'] = motion(work, out)
        if args.keep_captures:
            for path in work.glob('*.bmp'):
                shutil.copyfile(path, out / path.name)
    (out / 'visuals.json').write_text(json.dumps(results, indent=2), encoding='ascii')
    print('Sun map checks passed.')


if __name__ == '__main__':
    main()
