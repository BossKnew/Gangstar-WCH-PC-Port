#include "scene.hlsl"

cbuffer SceneView : register(b1) {
    float4 depthRange; // projection Z scale, offset, viewport min, max
    float4 ray;        // view ray xy = uv * scale + bias, z = 1
    float4 sizeTime;   // internal width/height, world seconds, debug view (negative for raw GI)
    float4x4 worldToEye;
};
Texture2D<float> sceneZ:register(t2);
Texture2D opaque:register(t3);
Texture2D sky:register(t4);
SamplerState bilinear:register(s2);
static const float infinityZ=1.e6;
static const float pi=3.14159265;

float3 eyeAt(float2 uv,float z){return float3(uv*ray.xy+ray.zw,1)*z;}
float2 screenAt(float3 p){return (p.xy/p.z-ray.zw)/ray.xy;}
float unpackDepth(Full i):SV_Target {
    float z=t0.Load(int3(i.pos.xy,0)).r;
    float d=(z-depthRange.z)/(depthRange.w-depthRange.z);
    float linearZ=depthRange.y/(d-depthRange.x);
    return d>=0 && d<1 && linearZ>0?linearZ:infinityZ;
}
// Keep the foreground surface intact instead of averaging foreground
// geometry with the far plane at silhouettes.
float reduceDepth(Full i):SV_Target {
    int2 p=int2(i.pos.xy)*2;
    float4 z=float4(t0.Load(int3(p,0)).r,t0.Load(int3(p+int2(1,0),0)).r,
                    t0.Load(int3(p+int2(0,1),0)).r,t0.Load(int3(p+1,0)).r);
    float nearest=min(min(z.x,z.y),min(z.z,z.w));
    float4 w=saturate(1-(z-nearest)/max(4,nearest*.015));
    return dot(z,w)/dot(w,1);
}
int2 bounds(int2 p){return clamp(p,0,int2(sizeTime.xy)-1);}
float depthAt(int2 p){return sceneZ.Load(int3(bounds(p),0));}
float3 normalAt(int2 p,float3 center,out float edge){
    float4 z=float4(depthAt(p-int2(1,0)),depthAt(p+int2(1,0)),
                    depthAt(p-int2(0,1)),depthAt(p+int2(0,1)));
    float4 dz=z-center.z;
    float2 slope=float2(abs(dz.x)<abs(dz.y)?-dz.x:dz.y,abs(dz.z)<abs(dz.w)?-dz.z:dz.w);
    float2 residual=abs(dz.xz+dz.yw);
    edge=saturate(max(residual.x,residual.y)/max(1,center.z*.003));
    float2 stepXY=ray.xy*center.z/sizeTime.xy;
    float3 dx=float3(stepXY.x,0,0)+center/center.z*slope.x;
    float3 dy=float3(0,stepXY.y,0)+center/center.z*slope.y;
    return normalize(cross(dx,dy));
}
float4 inspectDepth(Full i):SV_Target {
    float z=depthAt(i.pos.xy),edge;
    if(z>=infinityZ)return float4(0,0,0,1);
    float3 n=normalAt(i.pos.xy,eyeAt(i.uv,z),edge);
    return float4(sizeTime.w==1?rcp(1+z/1500).xxx:n*.5+.5,1);
}

// Integrate the cosine-weighted visible arc between two horizons. Each
// slice is perpendicular to the image plane at its own view direction.
float arc(float h,float n,float s,float c){
    return .25*(c+2*h*s-cos(2*h-n));
}
float horizon(float3 P,float3 V,float2 pixel,float2 axis,float radius,float phase){
    float best=-1;
    [unroll] for(int k=0;k<3;k++){
        float f=(k+.38+.6*phase)/3;
        float dist=1+radius*f*f;
        int2 q=int2(floor(pixel+axis*dist));
        int level=clamp(int(floor(log2(dist)))-3,0,4);
        int2 cell=clamp(q>>level,0,(int2(sizeTime.xy)>>level)-1);
        float z=sceneZ.Load(int3(cell,level));
        float3 delta=eyeAt((float2(cell)+.5)*(1<<level)/sizeTime.xy,z)-P;
        float len2=max(dot(delta,delta),.00001);
        float cosine=dot(delta,V)*rsqrt(len2);
        // 60 game units = 0.6 m. Ignore invalid taps and fade near the radius.
        float w=saturate((3600-len2)/2200);
        if(all(q>=0) && all(q<int2(sizeTime.xy)))best=max(best,lerp(-1,cosine-.025,w));
    }
    return acos(clamp(best,-1,1));
}
float2 gtao(Full i):SV_Target {
    int2 p=int2(i.pos.xy);
    float z=depthAt(p);
    if(z>=infinityZ)return float2(1,1);
    float3 P=eyeAt(i.uv,z),V=normalize(-P);
    float edge;
    float3 N=normalAt(p,P,edge);
    float noise=frac(52.982*frac(dot(float2(p),float2(.06711056,.00583715))));
    float phase=frac(dot(float2(p),float2(.75487767,.56984029)));
    float light=0,open=0;
    [unroll] for(int j=0;j<3;j++){
        float angle=(j+noise)*pi/3;
        float2 dir=float2(cos(angle),sin(angle));
        float3 D=float3(dir*ray.xy/sizeTime.xy,0);
        float radius=60/(z*length(D));
        float3 T=normalize(D-V*dot(D,V));
        float x=dot(N,T),y=max(dot(N,V),.0001);
        float projected=sqrt(x*x+y*y);
        float n=atan2(x,y),s=x/projected,c=y/projected;
        float a=min(horizon(P,V,i.pos.xy,dir,radius,phase),n+.5*pi);
        float b=max(-horizon(P,V,i.pos.xy,-dir,radius,1-phase),n-.5*pi);
        light+=projected*(arc(a,n,s,c)+arc(b,n,s,c));
        open+=y+n*x;
    }
    return float2(saturate(light/max(open,.0001)),edge);
}
float denoiseAO(Full i):SV_Target {
    int2 p=int2(i.pos.xy);
    float z=depthAt(p);
    if(z>=infinityZ)return 1;
    float sum=0,total=0;
    float edge=t0.Load(int3(p,0)).g;
    [unroll] for(int y=-2;y<=2;y++) [unroll] for(int x=-2;x<=2;x++){
        int2 q=bounds(p+int2(x,y));
        float2 value=t0.Load(int3(q,0)).rg;
        float dz=abs(depthAt(q)-z)/max(1.5,z*.005);
        float w=exp2(-.36*(x*x+y*y)-dz*dz);
        if(x || y)w*=1-.87*max(edge,value.g);
        sum+=value.r*w;total+=w;
    }
    return sum/total;
}
float4 applyAO(Full i):SV_Target {
    // There is no separate ambient channel in the baked ES lighting.
    // Limit the attenuation of the already lit LDR colour. Preserve alpha.
    float v=t0.Load(int3(i.pos.xy,0)).r;
    return float4((.42+.58*v).xxx,1);
}

// t0 is the frame's single filtered visibility result. t1 is the opaque
// material response. t3 is available for GTAO until GI binds its albedo.
float4 compositeSun(int2 p,float ao){
    float blocked=1-t0.Load(int3(p,0)).r;
    float direct=.32*blocked*t1.Load(int3(p,0)).r;
    float contact=.58*(1-ao);
    // Preserve the stronger shadow and only part of the weaker one's
    // remaining contrast. Both inputs reduce to their original curve alone.
    float scale=(1-max(direct,contact))*(1-.35*min(direct,contact));
    return float4(scale.xxx,1);
}
float4 sunApply(Full i):SV_Target {return compositeSun(int2(i.pos.xy),1);}
float4 sunApplyAO(Full i):SV_Target {
    return compositeSun(int2(i.pos.xy),opaque.Load(int3(i.pos.xy,0)).r);
}

// View-space distances in centimetres, shared by GI and its visibility tests.
static const float giRadius=600;
static const float giEnd=4500;

// Controlled GI-only captures. Replace the visibility field, leaving the
// material, normals, sampling pattern and receiving response untouched.
float testSun(Full i):SV_Target {
    float z=depthAt(i.pos.xy),edge;
    if(z<=0 || z>=giEnd+giRadius)return 1;
    float3 n=normalAt(i.pos.xy,eyeAt(i.uv,z),edge);
    float up=abs(mul(n,(float3x3)worldToEye).z);
    return abs(sizeTime.w)==5?step(.25,up):1-step(.9,up);
}

// Four horizontal 90-degree faces stacked vertically. The upper sky and
// lower ground are outside the painted strip. Clamp within each face.
float3 environment(float3 d){
    float2 a=abs(d.xy);
    float major=max(.0001,max(a.x,a.y));
    float band=(a.x>=a.y)?(d.x>0?0:2):(d.y>0?1:3);
    float side=(a.x>=a.y)?sign(d.x)*d.y:-sign(d.y)*d.x;
    float slope=d.z/major;
    float2 uv=clamp(float2(.5+.5*side/major,(1306.25-slope*4560)/2090),.003,.997);
    uv.y=(band+uv.y)*.25;
    float3 c=sky.SampleLevel(bilinear,uv,0).rgb;
    c=lerp(c,float3(.49,.81,.96),smoothstep(.22,.85,slope));
    return lerp(c,float3(.22,.235,.25),1-smoothstep(-.19,-.045,slope));
}
float pow5(float x){return x*x*x*x*x;}

// Advance in screen pixels with perspective-correct ray depth. Refine
// the first front-to-back crossing against full resolution depth only.
float4 traceWater(float3 origin,float3 dir,float3 up){
    float2 start=screenAt(origin);
    float2 tangent=(dir.xy-dir.z*origin.xy/origin.z)/ray.xy;
    float rate=max(.001,length(tangent*sizeTime.xy));
    float2 axis=tangent/rate;
    float prior=0;
    float gap=-1;
    [loop] for(int k=0;k<112;k++){
        float along=1.25*k+.16*k*k+1.5;
        float2 uv=start+axis*along;
        if(any(uv<=0)||any(uv>=1))break;
        float denom=rate-along*dir.z;
        if(denom<=0)break;
        float travel=along*origin.z/denom;
        if(travel>15000)break;
        float viewZ=origin.z+dir.z*travel;
        if(viewZ<=0)break;
        float delta=viewZ-depthAt(int2(uv*sizeTime.xy));
        if(delta>=0 && gap<0){
            float lo=prior,hi=along;
            [unroll] for(int step=0;step<6;step++){
                float mid=(hi+lo)*.5;
                float z=origin.z*rate/(rate-mid*dir.z);
                if(z>=depthAt(int2((start+axis*mid)*sizeTime.xy)))hi=mid;
                else lo=mid;
            }
            uv=start+axis*hi;
            float z=depthAt(int2(uv*sizeTime.xy));
            float error=origin.z*rate/(rate-hi*dir.z)-z;
            float2 border=min(uv,1-uv);
            float confidence=smoothstep(0,.045,min(border.x,border.y));
            confidence*=1-smoothstep(3,14+z*.004,abs(error));
            confidence*=smoothstep(2,16,travel)*(1-smoothstep(10500,15000,travel));
            confidence*=smoothstep(-2,4,dot(eyeAt(uv,z)-origin,up));
            return float4(opaque.SampleLevel(bilinear,uv,0).rgb,confidence);
        }
        gap=delta;prior=along;
    }
    return 0;
}
// Fade a wave continuously when several crests would land on the same
// pixel. Derivatives follow the surface under perspective and SR jitter.
float2 wave(float2 phase){
    float2 width=fwidth(phase);
    return sin(phase)*exp2(-.12*width*width);
}
float4 reflectedWater(float3 eye,float3 normal){
    float3 V=normalize(-eye);
    float3 world=mul(eye-mul(worldToEye,float4(0,0,0,1)).xyz,(float3x3)worldToEye);
    float t=sizeTime.z;
    float2 ripples=wave(float2(dot(world.xy,float2(.052,.035))+t*1.6,
                               dot(world.xy,float2(.017,-.081))-t*1.3));
    ripples+=.35*wave(world.yx*float2(.22,.19)+t*2.3);
    ripples+=.48*wave(float2(dot(world.xy,float2(.012,.015))+t*.9,
                               dot(world.xy,float2(.023,-.008))-t*.65));
    float3 n=normalize(normal+mul((float3x3)worldToEye,float3(.014*ripples,0)));
    float3 d=reflect(-V,n);
    float3 env=environment(mul(d,(float3x3)worldToEye));
    float4 hit=traceWater(eye+normal*1.5,d,normal);
    float fresnel=pow5(1-saturate(dot(n,V)));
    return float4(lerp(env,hit.rgb,hit.a),.32+.53*fresnel);
}
#if SURFACE
float3 shadeSurface(V2P input,float3 color,out float reflected){
    float3 eye=input.eyeHeight.xyz;
    float3 n=input.eyeNormal;
    n*=rsqrt(max(.0001,dot(n,n)));
#if SURFACE == 1
    float3 V=normalize(-eye);
    float3 dir=mul(reflect(-V,n),(float3x3)worldToEye);
    float3 albedo=t0.Sample(s0,input.uv).rgb;
    float luma=dot(albedo,float3(.299,.587,.114));
    // The glass is baked into the body atlas. Limit its stronger Fresnel
    // response to cool, darker upper panels. Exclude rubber, lamps and trim.
    float height=input.eyeHeight.w;
    float chroma=max(albedo.r,max(albedo.g,albedo.b))-min(albedo.r,min(albedo.g,albedo.b));
    float glass=smoothstep(76,106,height)*(1-smoothstep(.035,.16,chroma))
                 *smoothstep(.035,.09,luma)*(1-smoothstep(.27,.42,luma));
    float paint=smoothstep(.085,.245,luma)*smoothstep(21,47,height);
    float lamp=smoothstep(.16,.4,albedo.r-albedo.g)*(1-smoothstep(76,108,height));
    float facing=saturate(dot(n,V));
    float fresnel=pow5(1-facing);
    float weight=lerp(.18+.37*fresnel,.32+.53*fresnel,glass);
    weight*=max(glass,paint)*(1-lamp)*smoothstep(0,.12,facing);
    // Give paint a broader highlight than glass, including at cube seams.
    float3 env=environment(dir);
    float3 dx=float3(-dir.y,dir.x,0)*.045;
    float3 dy=cross(dir,dx);
    float3 soft=(environment(dir+dx)+environment(dir-dx)+
                 environment(dir+dy)+environment(dir-dy))*.25;
    env=lerp(soft,env,.28+.72*glass);
    float3 tint=lerp(.54+.46*color,float3(.67,.79,.88),glass);
    reflected=weight;
    return lerp(color,env*tint,weight);
#else
    float4 reflection=reflectedWater(eye,n);
    reflected=reflection.a*(1-smoothstep(10000,15000,length(eye)));
    return lerp(color,reflection.rgb,reflected);
#endif
}
#endif

[earlydepthstencil]
float4 coastPS(V2P i):SV_Target {
    float3 eye=i.hazeCoord;
    float distance=length(eye);
    float shore=waterBand(i.uv.y,pixels.w>0);
    if(shore<=0 || distance>=15000)discard;
    // Some unrelated materials wrap across this UV range. Check the
    // original unlit atlas colour as well as the interpolated coordinates.
    float3 tile=t0.SampleLevel(s0,i.uv,0).rgb;
    shore*=waterTint(tile);
    float3 up=mul((float3x3)worldToEye,float3(0,0,1));
    if(shore<=0 || dot(eye,up)>=0)discard;
    float4 reflected=reflectedWater(eye,up);
    float fade=(1-smoothstep(9500,15000,distance))*i.fog;
    return float4(reflected.rgb,shore*fade*reflected.a);
}
