# Draw distance and population

[view_distance.h](../src/view_distance.h) extends the street camera during scene rendering. The default multiplies the original 15,000-unit far plane by six. Setting `--draw-distance 1` restores the original visibility and fog. Values up to 12 are accepted. The extra haze starts at 4,000 units and fades near the sky. Select `--haze off` to keep the longer distance without the extra haze.

A historical 30 Hz fixed-step first-mission replay measured the following average scene triangle counts over frames 470–2719. The counts include hidden surfaces submitted to the GPU and exclude the HUD.

| Scale | Far plane | Triangles per frame |
| --- | ---: | ---: |
| 1× | 15,000 | 7,845 |
| 2× | 30,000 | 16,156 |
| 4× | 60,000 | 40,749 |
| 6× | 90,000 | 57,721 |
| 8× | 120,000 | 59,260 |
| 12× | 180,000 | 59,263 |

The last two steps added little geometry on this route. Other areas may behave differently. Compare identical replays with [check_distance.py](../tools/check_distance.py). The tool checks game time, physics, position and vehicle state before comparing geometry.

[population.h](../src/population.h) adjusts traffic and pedestrian limits independently of visibility. The original caps are five moving cars and eight pedestrians. Both default to twice the original density. The host also adjusts spawn intervals and the shared population cap. Existing entities leave normally after a density change. Spawn points, routes and local conditions determine actual counts.

```powershell
.\bin\GangstarWCH.exe --traffic 1 --pedestrians 1 --draw-distance 1
.\bin\GangstarWCH.exe --traffic 1.5 --pedestrians 3 --haze light
.\Test-Port.ps1 -Stationary -Trace -Fps 30 -Traffic 2 -Pedestrians 3
```
