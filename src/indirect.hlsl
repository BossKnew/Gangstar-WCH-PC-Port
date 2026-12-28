// One diffuse bounce from visible opaque surfaces. The t3 slot holds the
// diffuse MRT here. Once lighting is finished, water uses it for the scene.
#include "effects.hlsl"

// Keep an exact full-resolution sample position even at odd XeSS sizes.
int2 fullPixel(int2 cell){return min(cell*2+1,int2(sizeTime.xy)-1);}
int2 lastCell(){return (int2(sizeTime.xy)-1)>>1;}
float2 centerUV(int2 pixel){return (float2(pixel)+.5)/sizeTime.xy;}
float4 guideGI(Full i):SV_Target {
    int2 p=fullPixel(int2(i.pos.xy));
    float z=depthAt(p),edge;
    // Maximum receiving depth is 30 m, with another 2.4 m for donors.
    if(z>=3240)return 0;
    float3 N=normalAt(p,eyeAt(centerUV(p),z),edge);
    return float4(N,z);
}

float3 bounceSide(float3 P,float3 V,float3 N,int2 cell,float2 dir,float phase){
    float3 d=float3(dir*ray.xy*2/sizeTime.xy,0);
    float3 tangent=normalize(d-dot(d,V)*V);
    float x=dot(N,tangent),y=max(dot(N,V),.001);
    float horizonCos=-x*rsqrt(x*x+y*y);
    float radius=min(240/(P.z*length(d)),.175*sizeTime.y);
    float3 light=0;
    [loop] for(int k=0;k<4;++k){
        float f=(k+.25+.74*frac(phase+k*.618034))*.25;
        int2 q=cell+int2(round(dir*(1+radius*f*f)));
        if(any(q<0) || any(q>lastCell()))break;
        float4 other=t1.Load(int3(q,0));
        if(other.w<=0)continue;
        int2 pixel=fullPixel(q);
        float2 uv=centerUV(pixel);
        float3 delta=eyeAt(uv,other.w)-P;
        float r2=dot(delta,delta);
        if(r2<4 || r2>=57600)continue;
        float3 L=delta*rsqrt(r2);
        // Only count the newly visible angular interval. Back faces and
        // excluded materials still occlude more distant samples.
        float elevation=dot(V,L);
        float interval=max(0,elevation-horizonCos);
        horizonCos=max(horizonCos,elevation);
        float facing=saturate(dot(N,L)-.035)*saturate(-dot(other.xyz,L)*2-.04);
        if(interval*facing<=0)continue;
        float4 src=opaque.Load(int3(pixel,0));
        float2 border=min(uv,1-uv);
        float fade=smoothstep(0,.04,min(border.x,border.y))*(1-smoothstep(3600,57600,r2));
        light+=min(src.rgb*src.rgb,.78)*(interval*facing*fade*src.a);
    }
    return light;
}
float3 gatherGI(Full i):SV_Target {
    int2 cell=int2(i.pos.xy);
    float4 guide=t1.Load(int3(cell,0));
    if(guide.w<=0 || guide.w>=3000)return 0;
    float2 uv=centerUV(fullPixel(cell));
    float3 P=eyeAt(uv,guide.w),V=normalize(-P);
    // A static pattern also works with native SMAA. Decorrelate step sizes
    // across slices without adding frame noise or reusing disoccluded pixels.
    float rotation=frac(52.982*frac(dot(float2(cell),float2(.06711056,.00583715))));
    float phase=frac(dot(float2(cell),float2(.75487767,.56984029)));
    float3 sum=0;
    [loop] for(int j=0;j<4;j++){
        float a=(rotation+j)*(pi*.25);
        float2 dir=float2(cos(a),sin(a));
        float offset=frac(phase+j*.381966);
        sum+=bounceSide(P,V,guide.xyz,cell,dir,offset);
        sum+=bounceSide(P,V,guide.xyz,cell,-dir,1-offset);
    }
    float2 border=min(uv,1-uv);
    float fade=smoothstep(0,.032,min(border.x,border.y))*(1-smoothstep(1500,3000,P.z));
    return sum*(fade*.25);
}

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
    if(g.w<=0 || g.w>=3000)return 0;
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
    float z=depthAt(p),edge;
    float4 base=opaque.Load(int3(p,0));
    if(sizeTime.w==4)return float4(base.aaa,1);
    if(z>=3000 || base.a<=0)return 0;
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
    float3 bounced=sum/max(total,.35)*(.025+.76*c);
    float3 add=min(.075,max(0,sqrt(c*c+bounced)-c))*base.a*(1-.65*edge);
    return float4(sizeTime.w==3?add*10:add,1);
}
