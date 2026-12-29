// Three equal D16 tiles, left to right. The ray includes the same jitter
// as the main view. Distances are radial in eye space, in centimetres.
cbuffer Sun : register(b0) {
    float4x4 eyeToSun[3];
    float4 settings; // inverse tile size, inverse range, output aspect, reserved
};
cbuffer View : register(b1) {
    float4 depthRange,ray,sizeTime;
};
SamplerState linearClamp:register(s0);
Texture2D<float2> material:register(t1);
Texture2D<float> sceneZ:register(t2);
Texture2D<float> sunlight:register(t3);
SamplerComparisonState compareZ:register(s3);

float3 weights(float distanceCm){
    float a=smoothstep(1600,1950,distanceCm);
    float b=smoothstep(4300,5000,distanceCm);
    float fade=smoothstep(.8,1,distanceCm*settings.y);
    return float3(1-a,a-b,b-fade);
}
float3 receiver(float2 uv){
    float z=sceneZ.Load(int3(int2(uv*sizeTime.xy),0));
    return float3(uv*ray.xy+ray.zw,1)*z;
}
// At grazing angles a hard comparison against the car's own roof or
// fender projects each 2 cm shadow texel into a stripe across the paint.
// Soften the first 14 cm of depth separation on the near body only.
// The separable weights reach zero at the edge of the 8x8 footprint,
// keeping the result continuous when the footprint moves by one texel.
float bodyVisibility(float2 uv,float depth){
    float2 texel=clamp(uv/settings.x,4,1/settings.x-4)-.5;
    float2 center=floor(texel)+1;
    float2 fraction=frac(texel);
    float sum=0,total=0;
    [unroll] for(int y=-3;y<=3;y+=2)
        [unroll] for(int x=-3;x<=3;x+=2){
            float2 tc=(center+float2(x,y))*settings.x*float2(1./3,1);
            float4 z=sunlight.GatherRed(linearClamp,tc);
            float2 dx=x+float2(0,1)-fraction.x;
            float2 dy=y+float2(0,1)-fraction.y;
            float2 wx=1-dx*dx/16,wy=1-dy*dy/16;
            // Gather order is bottom left, bottom right, top right, top left.
            float4 weight=wx.xyyx*wy.yyxx;
            weight*=weight;
            sum+=dot(weight,smoothstep(-14,0,(z-depth)*65536));
            total+=dot(weight,1);
        }
    return sum/total;
}
float sampleCascade(float3 eye,int level,bool body){
    float3 p=mul(eyeToSun[level],float4(eye,1)).xyz;
    if(p.z<=0 || p.z>=1 || any(abs(p.xy)>1))return 1;
    float2 uv=p.xy*float2(.5,-.5)+.5;
    [branch] if(level==0 && body)return bodyVisibility(uv,p.z);
    // Reserve the complete 2x2 comparison footprint on both sides of
    // each tap. Even at tile boundaries no sample can cross to a neighbour.
    float2 tileScale=float2(1./3,1);
    float2 stepUV=settings.x*tileScale;
    float2 st=(clamp(uv,2*settings.x,1-2*settings.x)+float2(level,0))*tileScale;
    float lit=0;
    [unroll] for(int y=-1;y<=1;y+=2)
        [unroll] for(int x=-1;x<=1;x+=2)
            lit+=sunlight.SampleCmpLevelZero(compareZ,st+float2(x,y)*(.5*stepUV),p.z);
    return lit*.25;
}
float visibility(float2 uv){
    float3 eye=receiver(uv);
    if(eye.z<=0 || eye.z*settings.y>=1)return 1;
    float3 w=weights(length(eye));
    bool body=material.Load(int3(int2(uv*sizeTime.xy),0)).g>0;
    float shadow=0;
    [unroll] for(int i=0;i<3;i++)
        [branch] if(w[i]>0)shadow+=w[i]*(1-sampleCascade(eye,i,body));
    return saturate(1-shadow);
}
float4 sunMask(float4 pos:SV_Position,float2 uv:TEXCOORD0):SV_Target {
    return float4(visibility(uv).xxx,1);
}
float4 sunSplits(float4 pos:SV_Position,float2 uv:TEXCOORD0):SV_Target {
    return float4(weights(length(receiver(uv))),1);
}
float4 sunDepth(float4 pos:SV_Position,float2 uv:TEXCOORD0):SV_Target {
    // Far tile for orbit registration. Includes off-camera casters.
    uv.x=(uv.x-.5)*settings.z+.5;
    if(abs(uv.x-.5)>.5)return float4(.07,.07,.07,1);
    uv.x=(2+clamp(uv.x,.5*settings.x,1-.5*settings.x))/3;
    float z=sunlight.SampleLevel(linearClamp,uv,0);
    float c=z>=1?0:saturate(.5+(.625-z)*1.25);
    return float4(c,c,c,1);
}
