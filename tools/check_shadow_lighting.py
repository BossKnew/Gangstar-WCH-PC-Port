"""Verify shadow composition and indirect light transfer on isolated 1440p replays.

Requires an existing full build. Pass --sdk-root to exercise XeSS mode changes.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import shutil
import statistics
import tempfile

from check_shadow_scene import ROOT, build, check, prepare, rows
from check_sun_shadow import bitmap, palm, replay, scripts, street


SHOTS = (80, 694, 835, 925, 1090, 1300, 1495, 1518, 1535, 1620, 1710, 1722, 1750)
# GTAO, GI, reflections and sunlight. Keep reflections fixed until the last pair.
MODES = {
    'plain': (0, 0, 0, 0), 'contact': (1, 0, 0, 0), 'direct': (0, 0, 0, 1),
    'combined': (1, 0, 0, 1), 'bounce': (0, 1, 0, 0), 'linked': (1, 1, 0, 1),
    'reflected': (1, 1, 1, 1),
}


def pixels(work, tag, frame, box):
    x, y, w, h = box
    with (work / f'{tag}-{frame}.bmp').open('rb') as image:
        for row in range(y, y + h):
            image.seek(54 + (row * 2560 + x) * 4)
            line = image.read(w * 4)
            yield from zip(line[2::4], line[1::4], line[::4])


def compare_states(out, tags):
    game = None
    keys = ('world_ms', 'physics_steps', 'body_x', 'body_y', 'driving', 'view_yaw',
            'camera_mode', 'scene_draws', 'scene_triangles', 'draws', 'triangles')
    for tag in tags:
        state = [tuple(r[k] for k in keys) for r in rows(out / (tag + '.csv'))]
        if game is None:
            game = state
        check(state == game, tag + ': simulation or scene submission changed')


def composition(work, out, debug):
    saves = set()
    for tag, (ao, gi, reflections, sun) in MODES.items():
        flag = '' if ao == sun else ('--sun-shadow' if sun else '--no-sun-shadow')
        log = replay(work, out, tag, flag, script='crossing',
                     frames=1777, shots=SHOTS, effects=(ao, gi, reflections), debug=debug)
        if debug:
            warnings = Counter(re.findall(r'D3D debug severity=\d+ id=(\d+)', log))
            if tag == 'plain':
                baseline = warnings
            check(not (warnings - baseline), f'{tag}: new D3D warnings {warnings}')
        if sun:
            check([int(x['frame']) for x in rows(out / (tag + '-sun.csv'))] == list(range(123, 1777)),
                  tag + ': shadow lifetime changed')
        saves.add((work / 'tests' / tag / 'Gangstar2.sav').read_bytes())
    compare_states(out, MODES)
    check(len(saves) == 1 and len(next(iter(saves))) > 0, 'saved progress changed')
    check((work / 'plain-80.bmp').read_bytes() == (work / 'direct-80.bmp').read_bytes(),
          'sun applied to menu')
    for off, on in [('plain', 'bounce'), ('combined', 'linked')]:
        check((work / f'{off}-80.bmp').read_bytes() == (work / f'{on}-80.bmp').read_bytes(),
              f'GI changed the menu background in {on}')
    overlaps = {}
    for f in SHOTS[1:]:
        # Sample a common blue channel. Compare against the product of the
        # two observed attenuations on pixels where both terms are visible.
        raw, ao, sun, both, gi, linked, reflected = [bitmap(work, t, f)[::37] for t in MODES]
        gain = [d - b*c/a for a, b, c, d in zip(raw, ao, sun, both) if min(a-b, a-c) > 4]
        check(len(gain) >= 12 and statistics.mean(gain) > 1, f'crushed shadow detail at {f}')
        check(all(d <= min(b, c)+1 for b, c, d in zip(ao, sun, both)), f'lost stronger shadow at {f}')
        check(sum(a-b > 10 for a, b in zip(raw, sun)) > 500, f'missing sunlight at {f}')
        check(any(b > a for a, b in zip(raw, gi)) and any(b > a for a, b in zip(both, linked)),
              f'missing bounce at {f}')
        if f >= 1300:
            check(linked != reflected, f'missing reflections at {f}')
        for box in [(110, 92, 300, 214), (1900, 76, 500, 24)]:
            check(list(pixels(work, 'plain', f, box)) == list(pixels(work, 'reflected', f, box)),
                  f'HUD changed at {f}')
        overlaps[f] = dict(samples=len(gain), blue_preserved=round(statistics.mean(gain), 3))

    # Rear glass and upper trunk enter and leave both palm shadows.
    canopy = {}
    for f in (1495, 1518, 1535, 1710, 1722, 1750):
        box = (1170, 955, 230, 160)
        a, b = [list(pixels(work, t, f, box)) for t in ('plain', 'direct')]
        dim = statistics.mean((sum(x)-sum(y))/3 for x, y in zip(a, b))
        check(dim > 3 if f in (1518, 1722) else dim < 2, f'trunk light transition at {f}')
        canopy[f] = round(dim, 3)
    lenses = {}
    for f in (1300, 1495, 1518, 1535, 1722):
        box = (980, 1050, 600, 240)
        a, b = [pixels(work, t, f, box) for t in ('plain', 'direct')]
        diffs = [abs(r-other[0]) for (r, g, blue), other in zip(a, b)
                 if r > max(g, blue)+60 and g < 40]
        check(len(diffs) > 10000 and statistics.mean(diffs) < 1, f'tail lamp attenuated at {f}')
        lenses[f] = dict(samples=len(diffs), red_change=round(statistics.mean(diffs), 4))
    return dict(overlap=overlaps, canopy=canopy, lenses=lenses)


def body_shadows(work, out):
    # Turn the Tawny slightly, then look across its left rear pillar and hood.
    events = [e for e in street() if e[0] < 1280]
    events += [(1285, -1, 1, 68, 0), (1292, -1, 0, 68, 0),
               (1300, -1, 0, 87, 0), (1320, -2, 1, -627, 0)]
    (out / 'body.txt').write_text(
        ''.join(' '.join(map(str, e)) + '\n' for e in sorted(events)), encoding='ascii')
    masks = []
    for tag, effects in [('body-alone', 0), ('body-lit', 1)]:
        replay(work, out, tag, '--inspect-sun-mask', script='body', frames=1340,
               shots=(1335,), effects=effects)
        masks.append(bitmap(work, tag, 1335))
    check(masks[0] == masks[1], 'vehicle visibility depends on AO, GI or reflections')
    # Measure horizontal ripples across each shadow transition. A smooth
    # linear ramp has zero residual. Require both lit and shaded pixels so
    # suppressing the shadow entirely cannot pass.
    result = {}
    for part, x, y, w, h in [('pillar', 960, 977, 110, 95), ('roof', 1130, 942, 202, 45),
                             ('fender', 1585, 1018, 128, 51)]:
        rows = [masks[0][j*2560+x:j*2560+x+w] for j in range(y, y+h)]
        check(min(map(min, rows)) < 90 and max(map(max, rows)) > 220, 'missing shadow on ' + part)
        ripple = statistics.mean(abs(b - (a+c)/2) for row in rows
                                 for a, b, c in zip(row, row[4:], row[8:]))
        check(ripple < 2, f'striped {part} shadow: {ripple:.3f}')
        result[part] = round(ripple, 3)
    return result


def transfer(work, out):
    cases = {'lit': '--inspect-gi', 'wall': '--inspect-gi-wall', 'ground': '--inspect-gi-ground',
             'real': '--sun-shadow --inspect-gi'}
    # Inspect raw incident light separately. The final RGB delta includes sky
    # fill, the nonlinear material response and highlight compression.
    sources = tuple(cases)
    cases.update({'linear-' + t: cases[t] + ' --inspect-gi-linear' for t in sources})
    cases.update(material='--inspect-material', protected='--sun-shadow --inspect-material')
    for tag, flag in cases.items():
        replay(work, out, tag, flag, script='street', frames=1622, shots=(1480, 1605), effects=(0, 1, 0))
    compare_states(out, cases)
    for f in (1480, 1605):
        check((work / f'material-{f}.bmp').read_bytes() == (work / f'protected-{f}.bmp').read_bytes(),
              f'sun changed diffuse eligibility at {f}')
    result = {}
    # Same camera. Sample the horizontal pavement looking at a coloured
    # storefront and the reverse path from the pavement to the wall.
    for name, box, donor, receiver in [('paving', (160, 1220, 240, 25), 'wall', 'ground'),
                                       ('store', (240, 1125, 225, 25), 'ground', 'wall')]:
        def sample(prefix):
            return {t: [round(statistics.mean(c), 3) for c in zip(*pixels(work, prefix+t, 1605, box))]
                    for t in sources}
        linear = sample('linear-')
        # The 6 m kernel also sees a few neighbouring surfaces in these
        # regions. Allow a single 8-bit step for the receiver-only change.
        for lit, shaded, receiving, real in zip(linear['lit'], linear[donor], linear[receiver], linear['real']):
            check(lit > 30 and .48 < shaded/lit < .52 and abs(receiving-lit) < 1 and .48 < real/lit < .52,
                  f'wrong linear GI energy at {name}: {linear}')
        final = sample('')
        for lit, shaded, receiving, real in zip(final['lit'], final[donor], final[receiver], final['real']):
            check(lit > 80 and shaded < .85*lit and receiving >= lit-1 and real < .9*lit,
                  f'lost colour transfer at {name}: {final}')
        # The shaded receiver should gain more blue than red from the sky.
        def cool_gain(a, b):
            return (a[2] - b[2]) - (a[0] - b[0])
        check(cool_gain(final[receiver], final['lit']) > 2 and cool_gain(final['real'], final[donor]) > 2,
              f'missing cool sky fill at {name}: {final}')
        result[name] = dict(linear=linear, final=final)
    return result


def switches(work, out, sdk, debug):
    # Pause on the palm shadow twice. Visit the same pages in both runs.
    # Restore the initial settings and compare the resulting native frames.
    shots = (1085, 1120, 1590, 1620, 1680, 2175, 2210)
    for change, tag in enumerate(('unchanged', 'switch')):
        events = [e for e in palm() if e[0] < 1240]
        events += [(1640, -1, 1, 27, 0), (1643, -1, 0, 27, 0)]
        for start, page in [(1250, [(140, 455), (844, 465), (844, 260), (844, 155),
                                   (97, 560), (97, 560)]),
                            (1690, [(542, 560), (140, 455), (844, 260), (844, 465),
                                    (844, 155), (844, 155), (844, 155), (97, 560), (97, 560)])]:
            for i, (x, y) in enumerate(page):
                if x == 844 and (not change or (y == 155 and not sdk)):
                    continue
                f = start + 48 * i
                events += [(f, 0, 1, x, y), (f + 3, 0, 0, x, y)]
        (out / (tag + '.txt')).write_text(
            ''.join(' '.join(map(str, e)) + '\n' for e in sorted(events)), encoding='ascii')
        log = replay(work, out, tag, script=tag, frames=2225, shots=shots,
                     effects=(1, 0, 0), debug=debug)
        active = {int(x['frame']): x for x in rows(out / f'{tag}-sun.csv')}
        check(all(f in active for f in (1085, 1590, 1620, 2175, 2210)) and
              not any(f in active for f in (1120, 1680)), 'incorrect sun lifetime across pause')
        rebuilt = [f for f, r in active.items() if r['rebuild'] == '1']
        check(len(rebuilt) == 3 and all(active[f]['rebuild'] == '1' for f in active if f-1 not in active),
              'missing refresh after pause')
        if change:
            check('GTAO=1 reflections=1 SSGI=1' in log and
                  log.rfind('GTAO=1 reflections=0 SSGI=0') > log.rfind('GTAO=1 reflections=1 SSGI=1'),
                  'settings not restored')
            if sdk:
                check(all(f'output=2560x1440 XeSS={mode}' in log for mode in (1, 2, 3)) and
                      re.search(r'Temporal SR frames=[1-9]', log), 'XeSS not exercised')
            if debug:
                check(not set(re.findall(r'D3D debug severity=\d+ id=(\d+)', log)) - {'820'},
                      'unexpected D3D diagnostic on effect switch')
    for f in (1085, 1120, 2175, 2210):
        check((work / f'unchanged-{f}.bmp').read_bytes() == (work / f'switch-{f}.bmp').read_bytes(),
              f'stale frame after lighting switch at {f}')
    return dict(rebuilds=rebuilt, xess=bool(sdk), identical=[1085, 1120, 2175, 2210])


def retry_events():
    # Reach the phone booth, skip the film, engage once, then wait for
    # mission failure. Confirm retry and return to the starting footbridge.
    yield from street()
    yield 1568, -1, 0, 87, 0
    for f, key, duration in [(1380, 65, 33), (1535, 68, 4), (1568, 83, 36), (1630, 70, 4),
                             (1650, 8, 3), (1780, 13, 3), (1910, 87, 32), (1910, 68, 14),
                             (1950, 32, 7), (3075, 13, 3), (3430, 8, 3)]:
        yield f, -1, 1, key, 0
        yield f + duration, -1, 0, key, 0
    for f in (1470, 1860, 3160, 3510, 3590):
        x, y = (540, 380) if f == 3160 else (677, 49)
        yield f, 0, 1, x, y
        yield f + 3, 0, 0, x, y


def retry(work, out, debug):
    (out / 'retry.txt').write_text(
        ''.join(' '.join(map(str, e)) + '\n' for e in sorted(retry_events())), encoding='ascii')
    shots = (1570, 1620, 1700, 1910, 2100, 2980, 3090, 3210, 3340, 3520, 3640)
    for tag, flag in [('retry-off', '--no-sun-shadow'), ('retry-on', '')]:
        replay(work, out, tag, flag, script='retry', frames=3720, shots=shots, debug=debug)
    compare_states(out, ['retry-off', 'retry-on'])
    game = rows(out / 'retry-on.csv')
    check(game[1570]['driving'] == '1' and game[1620]['camera_mode'] == '3' and
          game[2980]['world_ms'] == game[3074]['world_ms'] and game[3210]['camera_mode'] == '3' and
          game[3640]['camera_mode'] == '0' and game[3640]['driving'] == '0',
          'missing mission failure or retry')
    active = {int(r['frame']): r for r in rows(out / 'retry-on-sun.csv')}
    starts = [f for f in active if f-1 not in active]
    check(len(starts) == 2 and starts == [f for f, r in active.items() if r['rebuild'] == '1'] and
          2980 not in active and 3075 <= starts[1] < 3210, 'invalid cache lifetime during retry')
    for f in (1620, 1910, 2980, 3090, 3210, 3640):
        same = (work / f'retry-off-{f}.bmp').read_bytes() == (work / f'retry-on-{f}.bmp').read_bytes()
        check(same == (f in (2980, 3090)), f'incorrect shadow state during retry at {f}')
    check((work / 'tests/retry-on/Gangstar2.sav').read_bytes() ==
          (work / 'tests/retry-off/Gangstar2.sav').read_bytes(), 'save changed on retry')
    return dict(frames=len(game), active=len(active), rebuilds=starts)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--sdk-root', type=Path)
    cli.add_argument('--out', type=Path, required=True)
    cli.add_argument('--keep-captures', action='store_true')
    cli.add_argument('--d3d-debug', action='store_true')
    args = cli.parse_args()
    sdk = args.sdk_root.resolve() if args.sdk_root else None
    out = args.out.resolve()
    out.mkdir(parents=True)
    scripts(out)
    with tempfile.TemporaryDirectory(prefix='lighting-', dir=ROOT) as temp:
        work = Path(temp)
        prepare(work, sdk)
        build(work, sdk, False)
        report = dict(composition=composition(work, out, args.d3d_debug), body=body_shadows(work, out),
                      transfer=transfer(work, out),
                      switches=switches(work, out, sdk, args.d3d_debug),
                      retry=retry(work, out, args.d3d_debug))
        if args.keep_captures:
            for path in work.glob('*.bmp'):
                shutil.copyfile(path, out / path.name)
    (out / 'lighting.json').write_text(json.dumps(report, indent=2), encoding='ascii')
    print('Shadow composition and GI checks passed.')


if __name__ == '__main__':
    main()
