# Direct3D 12 rendering

[gles.h](../src/gles.h) maps the game's fixed-function OpenGL ES state to D3D12 pipelines, textures and vertex streams. [shader.h](../src/shader.h) handles transforms, blending, fog and alpha testing. The renderer uses double buffering and a separate D24S8 depth buffer.

## Scene and HUD

The last transparent world batch includes palm leaves. The translator waits until the engine has submitted that batch before the [scene composition pass](../src/presentation.h). Upscaling too early sends those leaves to an empty HUD depth buffer, so they can appear through walls. The advanced replay checks that all fogged geometry stays in the world pass.

The HUD maps 1024 × 600 logical coordinates onto the selected 16∶9 output. Dynamic text uses [a denser glyph atlas](../src/font_atlas.h). The host keeps the original advances and layout while rasterizing copies of the outlines at output resolution.

| Output | Glyph scale | R8 atlas | Size |
| --- | ---: | ---: | ---: |
| 1280 × 720 | 2× | 4096 × 1024 | 4 MiB |
| 1920 × 1080 | 3× | 6144 × 1536 | 9 MiB |
| 2560 × 1440 | 4× | 8192 × 2048 | 16 MiB |
| 3840 × 2160 | 6× | 12288 × 3072 | 36 MiB |

## Filtering and AA

The sampler heap reserves the original 64 ES states and eight variants per anisotropy level. AF affects perspective draws with linear minification and magnification. Mip availability and address modes remain intact. HUD elements, fonts, the minimap and video retain their own sampling paths.

Native resolution uses [SMAA 1x High](../src/smaa_pass.hlsl) before the HUD. It detects luma edges, computes weights using the area and search tables, and blends in linear color space. The tables come from [SMAA](../third_party/smaa/LICENSE.txt). The opening movie bypasses this pass. With an upscaler active, the selected algorithm takes over AA.

## Optional graphics SDKs

[Streamline](../src/dlss.h), [FidelityFX](../src/fsr3.h) and [XeSS](../src/xess.h) implement the [provider interface](../src/upscale.h). The host queries the adapter, skips unsupported options and gives only one provider control of interpolation. Resolution and frame generation can use different providers. A failed backend is disabled for the session.

[Temporal history](../src/temporal.h) tracks the camera, projection and nearest matching rigid transforms. Motion vectors point to the previous frame. Skinned surfaces, particles and transparencies lack full per-vertex history and may show ghosting. Pauses, menus, video, camera cuts and output changes reset or suspend the history. The UI stays at output resolution.

Run [Test-Advanced.ps1](../Test-Advanced.ps1) with `-AllPairs` to check available combinations. The log records adapter support, resolved sizes, successful upscaling calls and generated frames. Hardware support varies. A GeForce RTX 3080 Ti exposed all three upscalers and 2× frame generation through FSR 3 and XeSS during local testing.
