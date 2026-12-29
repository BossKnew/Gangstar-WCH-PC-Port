// Fixed function ES 1.1. The host uploads OpenGL column-major matrices.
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
#if SURFACE
    float4 eyeHeight:TEXCOORD6;
    float3 eyeNormal:TEXCOORD7;
#endif
#if DIFFUSE
    float3 panel:TEXCOORD8;
#endif
};
#if SURFACE
float3 shadeSurface(V2P input,float3 color,out float reflection);
#endif
V2P vsMain(V v) {
    V2P o;
    float4 eye=mul(model,float4(v.pos,1));
#if SURFACE
    o.eyeHeight=float4(eye.xyz,v.pos.z);
    o.eyeNormal=mul((float3x3)model,v.normal);
#endif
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
#if DIFFUSE
    o.panel=float3(v.pos.yz,v.normal.y);
#endif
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
// ground_00 and ground_03 mix beach and water in the same opaque batch.
// Share the tile test between water reflections and diffuse light transfer.
float waterBand(float v,bool ground03){
    v=frac(v);
    return ground03?smoothstep(.908,.941,v):smoothstep(.545,.62,v)*(1-smoothstep(.842,.855,v));
}
float waterTint(float3 tile){return smoothstep(.075,.21,tile.b-tile.r)*smoothstep(.45,.61,tile.g);}
#if DIFFUSE
// pixels.z is the draw classification from es::draw. Retain the textured
// vertex colour before glass, paint reflections, fog, haze and contact AO.
float4 diffuseSample(V2P i,float3 color,float3 texel,out float receiver){
    float kind=pixels.z;
    float weight=saturate(kind);
    receiver=weight;
    if(kind==2){
        float height=i.panel.y;
        float luma=dot(texel,float3(.299,.587,.114));
        float chroma=max(texel.r,max(texel.g,texel.b))-min(texel.r,min(texel.g,texel.b));
        float window=smoothstep(76,106,height)*(1-smoothstep(.035,.16,chroma))*(1-smoothstep(.27,.42,luma));
        // A red stripe on a door is paint. Lamps face along the vehicle's
        // longitudinal axis and sit near the ends of the body.
        float endPanel=smoothstep(115,168,abs(i.panel.x))*smoothstep(.25,.75,abs(i.panel.z));
        float lamp=endPanel*smoothstep(.16,.4,texel.r-max(texel.g,texel.b))*(1-smoothstep(76,108,height));
        weight=smoothstep(.045,.19,luma)*smoothstep(12,36,height)*(1-.94*window)*(1-.95*lamp);
        // The red lens remains saturated even in darker mip levels.
        // Keep neutral headlight highlights on the same end panels too.
        float lens=endPanel*smoothstep(24,42,height)*(1-smoothstep(76,96,height));
        float headlight=lens*smoothstep(.68,.88,luma)*(1-smoothstep(.09,.23,chroma));
        receiver=(1-.65*window)*(1-smoothstep(.055,.35,max(lamp,headlight)));
    }else if(kind==3){
        // Indexed wheel and underbody batches share the vehicle atlas.
        weight=.12;
        receiver=.55;
    }else if(kind>=4){
        weight=1-saturate(4*waterBand(i.uv.y,kind==5)*waterTint(texel));
        receiver=weight;
    }
    // Baked creases and dark rubber already lose substantial light. Keep
    // the transfer colour and weight independent of direct illumination.
    float brightness=dot(color,float3(.299,.587,.114));
    receiver*=lerp(.35,1,smoothstep(.055,.32,brightness));
    if(opts.z>0)receiver*=1-saturate(max(emission.r,max(emission.g,emission.b)));
    return float4(saturate(color),weight);
}
#endif
float4 shadeScene(V2P input,out float4 source,out float2 response) {
    float4 c=input.color;
    float receiver;
    float4 texel=1;
    if(opts.x>0){
        texel=t0.SampleBias(s0,input.uv,jitterBias.z);
        c=combine(c,texel,opts.x);
    }
    if(opts.y>0)c=combine(c,t1.SampleBias(s1,input.uv1,jitterBias.z),opts.y);
    // RenderFX applies only the multiplicative tint to bitmap arrows.
    // Desaturate the disabled PC control tint, preserving shading/alpha.
    if(all(abs(input.color.rgb*255-float3(126,124,125))<.4))
        c.rgb=dot(c.rgb,float3(.299,.587,.114)).xxx*1.25;
    float a=c.a;float r=opts.w;int f=(int)control.y;
    if(f==512 || (f==513 && a>=r)||(f==514 && a!=r)||(f==515 && a>r)||
       (f==516 && a<=r)||(f==517 && a==r)||(f==518 && a<r)) discard;
#if DIFFUSE
    source=diffuseSample(input,c.rgb,texel.rgb,receiver);
#else
    source=0;receiver=0;
#endif
#if SURFACE
    float reflection;
    c.rgb=shadeSurface(input,c.rgb,reflection);
    receiver*=1-reflection;
#endif
    receiver*=input.fog;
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
        receiver*=1-amount;
    }
    // Classify the depth winner even with reflections or GI disabled.
    // Only the body atlas draw gets the close-range shadow filter.
    response=float2(receiver,pixels.z==2);
    return c;
}
float4 psMain(V2P input):SV_Target {
    float4 unused;float2 receiver;
    return shadeScene(input,unused,receiver);
}
float4 motionVector(V2P input){
    // Unjittered current-to-previous displacements, in top-left pixel space.
    float2 velocity=0;
    if(input.oldClip.w>0 && input.nowClip.w>0)
        velocity=(input.oldClip.xy/input.oldClip.w-input.nowClip.xy/input.nowClip.w)*pixels.xy;
    return float4(clamp(velocity,-abs(pixels.xy)*2,abs(pixels.xy)*2),0,1);
}
struct MRT {float4 color:SV_Target0;float4 aux:SV_Target1;};
MRT psMotion(V2P input){
    MRT o;
    o.color=psMain(input);
    o.aux=motionVector(input);
    return o;
}
MRT psDiffuse(V2P input){
    MRT o;float2 receiver;
    o.color=shadeScene(input,o.aux,receiver);
    return o;
}
struct MotionDiffuse {float4 color:SV_Target0;float4 motion:SV_Target1;float4 source:SV_Target2;};
MotionDiffuse psMotionDiffuse(V2P input){
    MotionDiffuse o;float2 receiver;
    o.color=shadeScene(input,o.source,receiver);
    o.motion=motionVector(input);
    return o;
}
// Opaque targets are ordered colour, optional motion, optional diffuse,
// optional RG8 sun response and body flag.
struct Receiver {float4 color:SV_Target0;float2 response:SV_Target1;};
Receiver psReceiver(V2P input){
    Receiver o;float4 unused;
    o.color=shadeScene(input,unused,o.response);
    return o;
}
struct AuxReceiver {float4 color:SV_Target0;float4 aux:SV_Target1;float2 response:SV_Target2;};
AuxReceiver psMotionReceiver(V2P input){
    AuxReceiver o;float4 unused;
    o.color=shadeScene(input,unused,o.response);
    o.aux=motionVector(input);
    return o;
}
AuxReceiver psDiffuseReceiver(V2P input){
    AuxReceiver o;
    o.color=shadeScene(input,o.aux,o.response);
    return o;
}
struct MotionDiffuseReceiver {
    float4 color:SV_Target0;float4 motion:SV_Target1;float4 source:SV_Target2;float2 response:SV_Target3;
};
MotionDiffuseReceiver psMotionDiffuseReceiver(V2P input){
    MotionDiffuseReceiver o;
    o.color=shadeScene(input,o.source,o.response);
    o.motion=motionVector(input);
    return o;
}
struct Full {float4 pos:SV_Position;float2 uv:TEXCOORD0;};
Full vsFull(uint index:SV_VertexID){
    Full o;o.uv=float2((index<<1)&2,index&2);
    o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;
}
float psDepth(Full i):SV_Target{return t0.Load(int3(i.pos.xy,0)).r;}
float4 psFallback(Full i):SV_Target{return t0.SampleLevel(s0,i.uv,0);}
