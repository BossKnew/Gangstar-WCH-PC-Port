// One diffuse bounce and sky fill from the same screen-space samples.
// The t3 slot holds the diffuse MRT here, then the lit scene for water.
#include "effects.hlsl"

// Keep an exact full-resolution sample position even at odd XeSS sizes.
int2 fullPixel(int2 cell){return min(cell*2+1,int2(sizeTime.xy)-1);}
int2 lastCell(){return (int2(sizeTime.xy)-1)>>1;}
float2 centerUV(int2 pixel){return (float2(pixel)+.5)/sizeTime.xy;}
float4 guideGI(Full i):SV_Target {
    int2 p=fullPixel(int2(i.pos.xy));
    float z=depthAt(p),edge;
    if(z>=giEnd+giRadius)return 0;
    float3 N=normalAt(p,eyeAt(centerUV(p),z),edge);
    return float4(N,z);
}

float3 bounceSide(float3 P,float3 V,float3 N,float3 up,int2 cell,float2 dir,float phase,bool shadows,inout float covered){
    float3 d=float3(dir*ray.xy*2/sizeTime.xy,0);
    float3 tangent=normalize(d-dot(d,V)*V);
    float x=dot(N,tangent),y=max(dot(N,V),.001);
    float horizonCos=-x*rsqrt(x*x+y*y);
    float radius=min(giRadius/(P.z*length(d)),.26*sizeTime.y);
    float3 light=0;
    // Quadratic spacing keeps the near samples dense even at 6 m.
    [loop] for(int k=0;k<6;++k){
        float f=(k+.25+.74*frac(phase+k*.618034))/6;
        int2 q=cell+int2(round(dir*(1+radius*f*f)));
        if(any(q<0) || any(q>lastCell()))break;
        float4 other=t1.Load(int3(q,0));
        if(other.w<=0)continue;
        int2 pixel=fullPixel(q);
        float2 uv=centerUV(pixel);
        float3 delta=eyeAt(uv,other.w)-P;
        float r2=dot(delta,delta);
        if(r2<4 || r2>=giRadius*giRadius)continue;
        float3 L=delta*rsqrt(r2);
        // Only count the newly visible angular interval. Back faces and
        // excluded materials still occlude more distant samples.
        float elevation=dot(V,L);
        float interval=max(0,elevation-horizonCos);
        horizonCos=max(horizonCos,elevation);
        // Only occluders above the receiver block the sky. Let all visible
        // geometry occlude even when its material cannot transfer colour.
        float cosine=saturate(dot(N,L)-.035);
        float falloff=1-smoothstep(14400,giRadius*giRadius,r2);
        covered+=interval*cosine*smoothstep(-.08,.35,dot(up,L))*falloff;
        float facing=cosine*saturate(-dot(other.xyz,L)*2-.04);
        if(interval*facing<=0)continue;
        float4 src=opaque.Load(int3(pixel,0));
        float2 border=min(uv,1-uv);
        float fade=smoothstep(0,.04,min(border.x,border.y))*falloff;
        // The donor's energy is already in approximate linear space. Do
        // not square the shadow factor or apply it again at the receiver.
        float3 energy=min(src.rgb*src.rgb,.78);
        if(shadows)energy*=lerp(.5,1,t0.Load(int3(pixel,0)).r);
        light+=energy*(interval*facing*fade*src.a);
    }
    return light;
}
float3 gatherBounce(Full i,bool shadows){
    int2 cell=int2(i.pos.xy);
    float4 guide=t1.Load(int3(cell,0));
    if(guide.w<=0 || guide.w>=giEnd)return 0;
    float2 uv=centerUV(fullPixel(cell));
    float3 P=eyeAt(uv,guide.w),V=normalize(-P);
    // A static pattern also works with native SMAA. Decorrelate step sizes
    // across slices without adding frame noise or reusing disoccluded pixels.
    float rotation=frac(52.982*frac(dot(float2(cell),float2(.06711056,.00583715))));
    float phase=frac(dot(float2(cell),float2(.75487767,.56984029)));
    float3 sum=0,up=mul((float3x3)worldToEye,float3(0,0,1));
    float covered=0;
    [loop] for(int j=0;j<4;j++){
        float a=(rotation+j)*(pi*.25);
        float2 dir=float2(cos(a),sin(a));
        float offset=frac(phase+j*.381966);
        sum+=bounceSide(P,V,guide.xyz,up,cell,dir,offset,shadows,covered);
        sum+=bounceSide(P,V,guide.xyz,up,cell,-dir,1-offset,shadows,covered);
    }
    float2 border=min(uv,1-uv);
    float fade=smoothstep(0,.032,min(border.x,border.y))*(1-smoothstep(2400,giEnd,P.z));
    float3 lit=sum*(fade*.25);
    if(sizeTime.w<0)return lit;
    // A hemispherical sky term complements the local transfer. Keep its
    // blue bias mainly in shade, away from strong local coloured bounce.
    float direct=shadows?t0.Load(int3(fullPixel(cell),0)).r:.78;
    float nearWeight=smoothstep(.006,.055,dot(lit,float3(.299,.587,.114)));
    float exposure=saturate(.48+.52*dot(guide.xyz,up)-.32*covered);
    float skyWeight=lerp(1,.11,direct)*(1-.8*nearWeight)*exposure;
    return lit+float3(.022,.041,.063)*(skyWeight*(1-smoothstep(2350,3400,length(P))));
}
float3 gatherGI(Full i):SV_Target {return gatherBounce(i,false);}
float3 gatherSunGI(Full i):SV_Target {return gatherBounce(i,true);}

// Weight by distance from the local tangent plane, not just view Z.
// This admits pavement at grazing angles without blurring across a curb.
float surfaceWeight(float3 P,float3 N,int2 cell){
    float4 q=t1.Load(int3(cell,0));
    float alignment=saturate((dot(q.xyz,N)-.76)/.24);
    float3 delta=eyeAt(centerUV(fullPixel(cell)),q.w)-P;
    float bias=dot(delta,N)/max(.85,P.z*.0025);
    float gap=delta.z/max(10,P.z*.045);
    return alignment*alignment*exp2(-bias*bias-gap*gap);
}
float3 filterGI(Full i):SV_Target {
    int2 cell=int2(i.pos.xy);
    float4 g=t1.Load(int3(cell,0));
    if(g.w<=0 || g.w>=giEnd)return 0;
    float3 P=eyeAt(centerUV(fullPixel(cell)),g.w);
    float3 sum=0;
    float total=0;
    [unroll] for(int y=-2;y<=2;y++) [unroll] for(int x=-2;x<=2;x++){
        int2 q=clamp(cell+int2(x,y),0,lastCell());
        float w=exp2(-.30*(x*x+y*y))*surfaceWeight(P,g.xyz,q);
        float3 c=t0.Load(int3(q,0)).rgb;
        // A few bright samples near a silhouette should not dominate.
        w/=1+3*max(c.r,max(c.g,c.b));
        sum+=c*w;total+=w;
    }
    return sum/max(total,.001);
}
float4 resolveGI(Full i):SV_Target {
    int2 p=int2(i.pos.xy);
    // Inspect the unfiltered donor energy at 2x, before sky, material gain
    // and highlight compression. Each 2x2 footprint shares one sample.
    if(sizeTime.w<0)return float4(t0.Load(int3(p>>1,0)).rgb*2,1);
    float z=depthAt(p),edge;
    float4 base=opaque.Load(int3(p,0));
    if(sizeTime.w==4)return float4(base.aaa,1);
    if(z>=giEnd || base.a<=0)return 0;
    float3 P=eyeAt(i.uv,z),N=normalAt(p,P,edge);
    float3 sum=0;
    float total=0;
    [unroll] for(int y=-1;y<=1;y++) [unroll] for(int x=-1;x<=1;x++){
        int2 q=clamp((p>>1)+int2(x,y),0,lastCell());
        float2 offset=float2(fullPixel(q)-p);
        float w=exp2(-.20*dot(offset,offset))*surfaceWeight(P,N,q);
        sum+=t0.Load(int3(q,0)).rgb*w;total+=w;
    }
    // The legacy vertex colours already include lighting. Estimate the
    // response in approximate linear space, and add only a bounded RGB delta.
    float3 c=base.rgb;
    float3 irradiance=sum/max(total,.35);
    const float3 luma=float3(.299,.587,.114);
    // Boost the tint of the incoming light, leaving the surface colour intact.
    float3 incoming=max(0,lerp(dot(irradiance,luma).xxx,irradiance,1.4));
    float gain=lerp(1,2.6,smoothstep(.035,.20,dot(c,luma))*base.a);
    float3 bounced=incoming*gain*(.012+.76*c);
    float3 delta=max(0,sqrt(c*c+bounced)-c);
    // Apply one shoulder to the whole colour to retain hue in bright corners.
    float peak=max(delta.r,max(delta.g,delta.b));
    float3 add=delta*rsqrt(1+100*peak*peak)*base.a*(1-.65*edge);
    return float4(sizeTime.w>=3?add*10:add,1);
}
