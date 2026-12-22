#pragma once
// Fixed function ES 1.1. The host uploads OpenGL column-major matrices.
constexpr char shader[]=R"HLSL(
struct Light {float4 position,diffuse,ambient,atten;};
struct HazeCurve {float start,softness,halfDistance,opacity;};
cbuffer State : register(b0) {
    float4x4 model, projection, texM0, texM1;
    float4 ambient, emission, diffuse, globalAmbient, fogColor, fog, opts, control;
    Light lights[8];
    HazeCurve haze;
    float4x4 previousClip;
    float4 jitterBias;
    float4 pixels;
};
struct V {float3 pos:POSITION;float4 color:COLOR;float3 normal:NORMAL;float2 uv:TEXCOORD0;float2 uv1:TEXCOORD1;};
struct V2P {
    float4 pos:SV_Position;
    float4 color:COLOR;
    float2 uv:TEXCOORD0;
    float2 uv1:TEXCOORD1;
    float fog:TEXCOORD2;
    float3 hazeCoord:TEXCOORD3;
    float4 nowClip:TEXCOORD4;
    float4 oldClip:TEXCOORD5;
};
V2P vsMain(V v) {
    V2P o;
    float4 eye=mul(model,float4(v.pos,1));
    o.pos=mul(projection,eye);
    o.pos.z=(o.pos.z+o.pos.w)*.5;
    o.nowClip=o.pos;
    o.oldClip=mul(previousClip,float4(v.pos,1));
    o.pos.xy+=jitterBias.xy*o.pos.w;
    o.uv=mul(texM0,float4(v.uv,0,1)).xy;
    o.uv1=mul(texM1,float4(v.uv1,0,1)).xy;
    o.color=v.color;
    if(opts.z>0){
        float3 n=normalize(mul((float3x3)model,v.normal));
        float4 A=control.x>0?v.color:ambient;
        float4 D=control.x>0?v.color:diffuse;
        float3 color=globalAmbient.rgb*A.rgb+emission.rgb;
        [loop] for(int i=0;i<8;i++)if(lights[i].atten.w!=0){
            float3 l=lights[i].position.xyz-eye.xyz*lights[i].position.w;
            float dist=max(length(l),.00001);
            float k=lights[i].position.w==0?1:rcp(max(.00001,dot(float3(1,dist,dist*dist),lights[i].atten.xyz)));
            color+=k*(A.rgb*lights[i].ambient.rgb+D.rgb*lights[i].diffuse.rgb*saturate(dot(n,l/dist)));
        }
        o.color=float4(saturate(color),D.a);
    }
    float z=abs(eye.z);
    // The camera-centred sky mesh is Z-up. Use height above the horizon
    // for that mesh and camera-relative position for world geometry.
    o.hazeCoord=control.w>0 ? float3(0,0,dot(eye.xyz,mul((float3x3)model,float3(0,0,1)))) : eye.xyz;
    o.fog=1;
    if(fog.w==9729)o.fog=saturate((fog.y-z)/max(.0001,fog.y-fog.x));
    if(fog.w==2048)o.fog=exp(-fog.z*z);
    if(fog.w==2049)o.fog=exp(-fog.z*z*fog.z*z);
    return o;
}
Texture2D t0:register(t0);
Texture2D t1:register(t1);
SamplerState s0:register(s0);
SamplerState s1:register(s1);
float4 combine(float4 prev,float4 t,float mode){
    float4 value=prev*t;
    if(mode==7681)value=t;
    if(mode==260)value.rgb=prev.rgb+t.rgb;
    if(mode==8449)value=float4(lerp(prev.rgb,t.rgb,t.a),prev.a);
    if(mode==34160)value.a=t.a;
    return value;
}
float4 psMain(V2P input):SV_Target {
    float4 c=input.color;
    if(opts.x>0)c=combine(c,t0.SampleBias(s0,input.uv,jitterBias.z),opts.x);
    if(opts.y>0)c=combine(c,t1.SampleBias(s1,input.uv1,jitterBias.z),opts.y);
    // RenderFX applies only the multiplicative tint to bitmap arrows.
    // Desaturate the disabled PC control tint, preserving shading/alpha.
    if(all(abs(input.color.rgb*255-float3(126,124,125))<.4))
        c.rgb=dot(c.rgb,float3(.299,.587,.114)).xxx*1.25;
    float a=c.a;float r=opts.w;int f=(int)control.y;
    if(f==512 || (f==513 && a>=r)||(f==514 && a!=r)||(f==515 && a>r)||
       (f==516 && a<=r)||(f==517 && a==r)||(f==518 && a<r)) discard;
    c.rgb=lerp(fogColor.rgb,c.rgb,input.fog);
    if(haze.opacity>0){
        // Match the painted skyline to distant buildings, then clear the upper sky.
        float d=control.w>0 ? 46000.0 : length(input.hazeCoord);
        float x=max(d-haze.start,0.0);
        float path=x*x/(x+haze.softness);
        float amount=haze.opacity*(1.0-exp2(-path/haze.halfDistance));
        if(control.w>0) amount*=1.0-smoothstep(540.0,2100.0,input.hazeCoord.z);
        // Additive lights lose intensity without adding the haze colour again.
        float3 tint=control.z>0 ? float3(0,0,0) : float3(0.80,0.88,0.94);
        c.rgb=lerp(c.rgb,tint,amount);
    }
    return c;
}
struct MRT {float4 color:SV_Target0;float4 aux:SV_Target1;};
MRT psMotion(V2P input){
    MRT o;
    o.color=psMain(input);
    // Unjittered current-to-previous displacements, in top-left pixel space.
    float2 velocity=0;
    if(input.oldClip.w>0 && input.nowClip.w>0)
        velocity=(input.oldClip.xy/input.oldClip.w-input.nowClip.xy/input.nowClip.w)*pixels.xy;
    o.aux=float4(clamp(velocity,-abs(pixels.xy)*2,abs(pixels.xy)*2),0,1);
    return o;
}
MRT psHud(V2P input){
    MRT o;o.color=psMain(input);
    float a=jitterBias.w>0?o.color.a:1;
    o.aux=a.xxxx;
    return o;
}
struct Full {float4 pos:SV_Position;float2 uv:TEXCOORD0;};
Full vsFull(uint index:SV_VertexID){
    Full o;o.uv=float2((index<<1)&2,index&2);
    o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;
}
float psDepth(Full i):SV_Target{return t0.Load(int3(i.pos.xy,0)).r;}
float4 psFallback(Full i):SV_Target{return t0.SampleLevel(s0,i.uv,0);}
)HLSL";
