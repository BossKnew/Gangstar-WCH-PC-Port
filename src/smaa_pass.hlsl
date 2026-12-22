// The scene is stored as display RGB. Only neighborhood blending uses sRGB views.
cbuffer Screen : register(b0) { float4 SMAA_RT_METRICS; }
Texture2D source : register(t0); // scene, edges, then linearized scene
Texture2D auxiliary : register(t1); // area LUT or weights
Texture2D searchLut : register(t2);
SamplerState bilinear : register(s0);
SamplerState nearest : register(s1);

#define SmaaRoot \
    "RootConstants(num32BitConstants=4, b0)," \
    "DescriptorTable(SRV(t0), visibility=SHADER_VISIBILITY_PIXEL)," \
    "DescriptorTable(SRV(t1), visibility=SHADER_VISIBILITY_PIXEL)," \
    "DescriptorTable(SRV(t2), visibility=SHADER_VISIBILITY_PIXEL)," \
    "StaticSampler(s0, filter=FILTER_MIN_MAG_LINEAR_MIP_POINT, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP)," \
    "StaticSampler(s1, filter=FILTER_MIN_MAG_MIP_POINT, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP)"

// Explicit sampler bindings replace the effect-style declarations in SMAA.hlsl.
#define SMAA_PRESET_HIGH
#define SMAA_CUSTOM_SL
#define SMAATexture2D(tex) Texture2D tex
#define SMAATexturePass2D(tex) tex
#define SMAASampleLevelZero(tex, uv) tex.SampleLevel(bilinear, uv, 0)
#define SMAASampleLevelZeroPoint(tex, uv) tex.SampleLevel(nearest, uv, 0)
#define SMAASampleLevelZeroOffset(tex, uv, delta) tex.SampleLevel(bilinear, uv, 0, delta)
#define SMAASample(tex, uv) tex.Sample(bilinear, uv)
#define SMAASamplePoint(tex, uv) tex.Sample(nearest, uv)
#define SMAASampleOffset(tex, uv, delta) tex.Sample(bilinear, uv, delta)
#define SMAA_FLATTEN [flatten]
#define SMAA_BRANCH [branch]
#include "../third_party/smaa/SMAA.hlsl"

struct Vertex {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float2 pixel : TEXCOORD1;
    float4 offsets[3] : TEXCOORD2;
};

Vertex fullscreen(uint id) {
    Vertex v = (Vertex)0;
    v.uv = float2((id << 1) & 2, id & 2);
    v.pos = float4(v.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return v;
}

Vertex edgesVS(uint id : SV_VertexID) {
    Vertex v = fullscreen(id);
    SMAAEdgeDetectionVS(v.uv, v.offsets);
    return v;
}
float2 edgesPS(Vertex v) : SV_Target {
    return SMAALumaEdgeDetectionPS(v.uv, v.offsets, source);
}

Vertex weightsVS(uint id : SV_VertexID) {
    Vertex v = fullscreen(id);
    SMAABlendingWeightCalculationVS(v.uv, v.pixel, v.offsets);
    return v;
}
float4 weightsPS(Vertex v) : SV_Target {
    return SMAABlendingWeightCalculationPS(v.uv, v.pixel, v.offsets,
        source, auxiliary, searchLut, float4(0, 0, 0, 0)); // SMAA 1x
}

Vertex blendVS(uint id : SV_VertexID) {
    Vertex v = fullscreen(id);
    SMAANeighborhoodBlendingVS(v.uv, v.offsets[0]);
    return v;
}
float4 blendPS(Vertex v) : SV_Target {
    return SMAANeighborhoodBlendingPS(v.uv, v.offsets[0], source, auxiliary);
}
