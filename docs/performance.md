# Frame pacing and measurement

The default cap is 60 FPS. Use `--fps 30` for a comparison. The host measures elapsed time with QueryPerformanceCounter, uses the video timestamps for the opening movie and paces rendered frames before presentation. Frame generation changes presentation frequency independently of input, game time and physics.

The engine works in integer milliseconds and advances physics at 1/60 second per step. A 16/17 ms cadence can occasionally yield zero steps followed by two. [main.cpp](../src/main.cpp) adds a small, bounded timing adjustment at 60 FPS and repays the last adjustment before applying the next one. Very long stalls can still affect physics because the engine clamps each elapsed interval to 250 ms.

## Measure a session

Exit the game, then run the following from the source tree. The default input is `bin/run.csv`. Copy the file before launching again if you want to keep the data.

```powershell
.\Measure-Game.ps1
.\Measure-Game.ps1 -Csv .\bin\run.csv -FromFrame 940 -EndExclusive 5440
```

[measure.py](../tools/measure.py) computes 1% low FPS as 1,000 divided by the mean of the slowest 1% of measured frame intervals in milliseconds, rounding the number of frames up. The end frame is exclusive. Loading stalls and screenshot captures count if the selected range contains them.

## Reproducible checks

A historical real-time test on a GeForce RTX 3080 Ti used 2560 × 1440, SMAA High and the first mission's walking and driving route. These application-side measurements exclude startup and count base frames.

| Cap | Sample frames | Average FPS | 1% low FPS | Game time | Physics steps |
| --- | --- | ---: | ---: | ---: | ---: |
| 60 | 940–5439 | 60.00 | 58.08 | 75.000 s | 4,500 |
| 30 | 470–2719 | 30.00 | 29.08 | 74.998 s | 4,499 |

Run [Test-Port.ps1](../Test-Port.ps1) with `-Fps 30` or `-Fps 60` for new real-time measurements. The `-Trace` switch uses a fixed clock and offscreen rendering for functional comparisons. Exclude those runs from performance comparisons. More options include `-Stationary` for population counts and `-Extended` for the longer route.
