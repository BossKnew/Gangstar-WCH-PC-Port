// One light transform per tile. Actor b1 points to the original ES draw's
// constants. Its first matrix is the unjittered model-view used by vsMain.
cbuffer Cascade : register(b0) {
    float4x4 worldToSun,eyeToSun;
};
cbuffer Actor : register(b1) {
    float4x4 modelView;
};
Texture2D atlas:register(t0);
SamplerState linearWrap:register(s0);
struct ShadowVertex {float4 pos:SV_Position;float2 uv:TEXCOORD0;};
ShadowVertex sunVS(float3 world:POSITION,float2 uv:TEXCOORD0){
    ShadowVertex o;
    o.pos=mul(worldToSun,float4(world,1));
    o.uv=uv;
    return o;
}
float4 sunActorVS(float3 local:POSITION):SV_Position {
    return mul(eyeToSun,mul(modelView,float4(local,1)));
}
void sunCutout(ShadowVertex i){
    clip(atlas.SampleLevel(linearWrap,i.uv,0).a-.5);
}
