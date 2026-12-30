"""Exercise Enhanced Shadows through the main and pause menus, without sun overrides."""
import argparse
from configparser import ConfigParser
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from check_shadow_scene import FLAGS, ROOT, build, check, prepare, rows
from check_sun_shadow import palm, replay, scripts


def clicks(positions):
    for f, x, y in positions:
        yield f, 0, 1, x, y
        yield f + 3, 0, 0, x, y


def pause_route(change):
    yield from (e for e in palm() if e[0] < 1240)
    yield from clicks([(1250, 140, 455), (1442, 97, 560), (1490, 97, 560),
                       (1690, 542, 560), (1738, 140, 455), (1834, 97, 560), (1882, 97, 560)])
    yield 1640, -1, 1, 27, 0
    yield 1643, -1, 0, 27, 0
    if change:
        yield from clicks([(1298, 844, 360), (1346, 488, 360), (1394, 844, 360), (1786, 488, 360)])


def write_route(path, events):
    path.write_text(''.join(' '.join(map(str, e)) + '\n' for e in sorted(events)), encoding='ascii')


def check_pause(work, out):
    active = {int(r['frame']): r for r in rows(out / 'pause-cycle-sun.csv')}
    lit = {int(r['frame']) for r in rows(out / 'pause-lit-sun.csv')}
    check(set(active) == {i for i in lit if i < 1302 or i >= 1790}, 'sun active while disabled')
    check([f for f, r in active.items() if r['rebuild'] == '1'] == [123, 1897], 'unexpected rebuild')
    log = (out / 'pause-cycle.log').read_text(encoding='utf8', errors='replace')
    check(log.count('Sun targets released') == 2 and log.count('Sun depth ') == 3, 'resource lifetime')
    check(re.findall(r'PC option AmbientOcclusion=(\d)', log) == list('0101'), 'wrong pause setting')
    check(not set(re.findall(r'D3D debug severity=\d+ id=(\d+)', log)) - {'820'}, 'new D3D warning')
    effects = {int(r['frame']): r for r in rows(out / 'pause-cycle-effects.csv')}
    for f, state in [(1085, 'lit'), (1530, 'off'), (1610, 'off'), (1960, 'lit'), (2010, 'lit')]:
        baseline = (work / f'pause-{state}-{f}.bmp').read_bytes()
        check(baseline == (work / f'pause-cycle-{f}.bmp').read_bytes(), f'stale lighting at {f}')
        enabled = state == 'lit'
        check((f in active) == enabled and (float(effects[f]['gtao_ms']) > 0) == enabled,
              f'unpaired shadow passes at {f}')
        check(float(effects[f]['gi_gather_ms']) > 0, 'lost independent GI')
    check(all(float(r['gtao_ms']) == 0 for f, r in effects.items() if 1398 <= f < 1790),
          'GTAO still executing with shadows off')
    return dict(on_frames=len(active), matching_frames=[1085, 1530, 1610, 1960, 2010])


def pause(work, out):
    for tag in ('pause-cycle', 'pause-lit', 'pause-off'):
        write_route(out / (tag + '.txt'), pause_route(tag == 'pause-cycle'))
        replay(work, out, tag, script=tag, effects=(int(tag != 'pause-off'), 1, 1), frames=2020,
               shots=(1085, 1285, 1332, 1426, 1530, 1610, 1814, 1960, 2010), debug=tag == 'pause-cycle')
    return check_pause(work, out)


def preferences(work, out):
    menu = [(68, 500, 310), (119, 244, 410), (175, 140, 225), (222, 140, 305),
            (263, 140, 375), (304, 140, 455), (350, 844, 360)]
    write_route(out / 'toggle.txt', clicks(menu))

    def run(tag, profile, toggle=False):
        script = 'toggle.txt' if toggle else 'drive.txt'
        args = [work / 'host.exe', '--offscreen', '--step', '--mute', '--fps', '30',
                '--frames', '420', '--tag', tag, '--profile', profile.name, '--script', out / script]
        if toggle:
            args.extend(['--capture', '335', '--capture', '400'])
        subprocess.run(args, cwd=work, creationflags=FLAGS, timeout=180, check=True)
        for ext in ('.log', '-sun.csv', '-effects.csv'):
            p = work / (tag + ext)
            if p.exists():
                shutil.copyfile(p, out / p.name)
        log = (out / (tag + '.log')).read_text(encoding='utf8', errors='replace')
        check('complete frames=420 ' in log and 'unsupported=0' in log, tag)
        return log

    configured = {}
    for case, value in [('missing', None), ('zero', '0'), ('one', '1'), ('range', '2'), ('invalid', '1x')]:
        tag = 'legacy-' + case
        profile = work / 'tests' / tag
        profile.mkdir(parents=True)
        ini = profile / 'pc-settings.ini'
        raw = '[PC]\nWidth=1280\nGlobalIllumination=1\nEnhancedReflections=0\n'
        if value is not None:
            raw += 'AmbientOcclusion=' + value + '\n'
        ini.write_bytes(raw.encode('ascii'))
        log = run(tag, profile)
        enabled = int(value != '0')
        check(f'GTAO={enabled} reflections=0 SSGI=1 size=1280x720 sun={enabled}' in log, tag)
        check(('Sun depth ' in log) == bool(enabled) and ('Sun city ' in log) == bool(enabled), tag)
        check(ini.read_bytes() == raw.encode('ascii'), 'launch rewrote ' + case)
        configured[case] = enabled

    profile = work / 'tests' / 'menu-restart'
    profile.mkdir(parents=True)
    ini = profile / 'pc-settings.ini'
    ini.write_text('[PC]\nWidth=1280\nGlobalIllumination=1\nEnhancedReflections=0\n', encoding='ascii')
    for state in (0, 1):
        log = run(f'main-{state}', profile, toggle=True)
        check(f'PC option AmbientOcclusion={state}' in log, 'main menu did not persist the switch')
        saved = ConfigParser()
        saved.read(ini)
        check(dict(saved['PC']) == dict(width='1280', globalillumination='1', enhancedreflections='0',
                                        ambientocclusion=str(state)), 'unrelated preferences changed')
        log = run(f'restart-{state}', profile)
        check(f'GTAO={state} reflections=0 SSGI=1 size=1280x720 sun={state}' in log, 'lost setting')
        check(('Sun city ' in log) == bool(state), 'wrong pass after restart')
    return dict(legacy=configured, restarted=[0, 1])


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--sdk-root', type=Path)
    cli.add_argument('--out', type=Path, required=True)
    cli.add_argument('--keep-captures', action='store_true')
    args = cli.parse_args()
    sdk = args.sdk_root.resolve() if args.sdk_root else None
    out = args.out.resolve()
    out.mkdir(parents=True)
    scripts(out)
    with tempfile.TemporaryDirectory(prefix='shadow-options-', dir=ROOT) as temp:
        work = Path(temp)
        prepare(work, sdk)
        build(work, sdk, False)
        result = dict(preferences=preferences(work, out), pause=pause(work, out))
        if args.keep_captures:
            for file in work.glob('*.bmp'):
                shutil.copyfile(file, out / file.name)
    (out / 'options.json').write_text(json.dumps(result, indent=2), encoding='ascii')
    print('Enhanced Shadows menu checks passed.')


if __name__ == '__main__':
    main()
