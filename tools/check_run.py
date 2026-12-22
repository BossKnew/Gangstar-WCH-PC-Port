"""Verify frame submission and compare the game and physics clocks with elapsed time."""
from decimal import Decimal
from pathlib import Path
import sys,csv,math,re
tag=sys.argv[1]
fps=int(sys.argv[3]) if len(sys.argv)>3 else 60
step=len(sys.argv)>4 and sys.argv[4]=='step'
stationary=len(sys.argv)>5 and sys.argv[5]=='stationary'
scale=fps//30
count=int(sys.argv[2]) if len(sys.argv)>2 else 2720*scale
start=470*scale
base=Path('build')
rows=list(csv.DictReader((base/f'{tag}.csv').open()))
gpu=list(csv.DictReader((base/f'{tag}-gpu.csv').open()))
log=(base/f'{tag}.log').read_text(errors='replace')
assert len(rows)==len(gpu)==count
assert all(int(a['frame'])==int(b['frame'])==i for i,(a,b) in enumerate(zip(rows,gpu)))
assert f'fps cap={0 if step else fps} simulated clock={int(step)}' in log
assert f'step Hz={fps if step else 0}' in log
assert 'unsupported=0' in log and f'DXGI S_OK={0 if step else count} occluded=0' in log
assert 'render=2560x1440 output=2560x1440' in log
captures=[int(r['frame']) for r in rows if int(r['capture'])]
shots=(106,596,1240,2080 if stationary else 2695)
assert captures==([n*scale for n in shots] if step else [])
assert all(float(r['gpu_ms'])>0 for r in gpu)
assert 'FATAL' not in log and 'FAULT' not in log
assert sum(int(r['scene_triangles'])>0 for r in rows[start:])>=count-start-10

# The clock is sampled near frame start. Compare with the preceding frame's
# completion. Limit the physics check to the first 30 s before scene changes.
def elapsed(end):
    if step:
        return (end-1)*1000//fps-(start-1)*1000//fps
    return float(rows[end-2]['end_ms'])-float(rows[start-2]['end_ms'])

game=sum(int(r['game_dt_ms']) for r in rows[start:])
expected=elapsed(count)
assert abs(game-expected)<=(0 if step else 1000/fps), (game,expected)
end=min(count,start+30*fps)
world=(int(rows[end-1]['world_ms'])-int(rows[start-1]['world_ms'])) % 2**32
steps=[int(r['physics_steps']) for r in rows[start:end]]
assert abs(world-elapsed(end))<=(0 if step else 1000/fps), (world,elapsed(end))
assert abs(sum(steps)-world*60/1000)<=2, (sum(steps),world)
if step and fps==60:
    assert all(n==1 for n in steps), 'Uneven physics updates at a steady 60 Hz'
if len(sys.argv)>7:
    settings=re.search(r'Density traffic=(\S+) pedestrians=(\S+) caps=(\d+)/(\d+) shared=(\d+)',log)
    assert settings, 'Missing density settings'
    traffic,people=map(float,settings.groups()[:2])
    for actual,requested in zip((traffic,people),map(float,sys.argv[6:8])):
        assert 1<=actual<=4 and math.isclose(actual,requested,rel_tol=1e-6)
    car_cap,ped_cap,shared=map(int,settings.groups()[2:])
    assert abs(car_cap-traffic*5)<=.50001 and abs(ped_cap-people*8)<=.50001
    assert shared==21+(car_cap-5)+(ped_cap-8)
    pool=re.findall(r'Spawn pool original=(\d+) planned=(\d+) capacity=(\d+)',log)
    assert pool and all(0<int(a)<=int(b)<=int(c)==256 for a,b,c in pool)
    if traffic==people==1:
        assert all(a==b for a,b,_ in pool)
    play=rows[start:]
    if stationary:
        assert len({(r['body_x'],r['body_y']) for r in play})==1 and play[0]['body_x']
        assert not any(int(r['driving']) for r in play)
        assert all(int(r['scene_draws'])>0 for r in play)
        assert len({r['world_ms'] for r in play})==len(play)
    for key,cap in [('traffic',car_cap),('pedestrians',ped_cap)]:
        values=[int(r[key]) for r in play if r[key]]
        assert values and max(values)>0 and min(values)>=0
        if stationary:
            assert len(values)==len(play) and max(values)<=cap
        mean=Decimal(sum(values))/len(values)
        print(f'{key}: mean {mean:.2f}, peak {max(values)}, spawn cap {cap}')
print(f'{tag} OK. Game {game} ms / expected {expected:.3f} ms. '
      f'Physics {sum(steps)} steps / {world} ms. Vehicle frames:',
      sum(int(r['driving']) for r in rows[start:]))
