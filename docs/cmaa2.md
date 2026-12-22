# CMAA2 experiment

A separate prototype tested single-sample CMAA2 2.3 High using the existing D3D12 scene and HUD boundaries. The production renderer offers SMAA and an off setting at native resolution. No CMAA2 implementation or runtime is bundled.

Two offscreen 30 Hz runs per mode sampled 1,800 frames each in total on a GeForce RTX 3080 Ti. The GPU timestamps cover the interval between scene completion and HUD rebinding, including any output copy.

| Mode | Mean | Median | P95 |
| --- | ---: | ---: | ---: |
| Copy only | 0.035 ms | 0.032 ms | 0.044 ms |
| SMAA High | 0.132 ms | 0.132 ms | 0.139 ms |
| CMAA2 High | 0.112 ms | 0.104 ms | 0.168 ms |

On that device CMAA2 reduced mean GPU time by 0.020 ms and increased P95 by 0.029 ms. The difference is too small to justify changing the default on this evidence. Further evaluation would need multiple adapters, resizing, synchronization and motion comparisons. See [graphics](graphics.md) for the current path.
