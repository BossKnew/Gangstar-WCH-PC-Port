#pragma once
#include "upscale.h"

// Irrlicht stores the left-handed view at CCameraSceneNode::getViewMatrix.
// A column-major GL upload has the same byte layout as a DirectXMath row
// transform. The shader remaps GL clip Z before the D3D depth test.
struct TemporalHistory {
    using Matrix=DirectX::XMFLOAT4X4;
    using Mesh=array<U,6>;
    struct Instance {Matrix world,modelView;bool used=false;};
    map<Mesh,vector<Instance>> previous,current;
    upscale::Camera camera{};
    Matrix lastVP{},previousVP{},previousProjection{};
    bool valid=false,reset=true;
    U lastCamera=0;
    float jitter[2]{};
    static float halton(U i,U base){
        float n=0,scale=1;
        for(;i;i/=base){scale/=base;n+=(i%base)*scale;}
        return n-.5f;
    }
    void begin(bool discard,bool upscale){
        previous.swap(current);current.clear();
        reset=discard || !valid;
        valid=false;
        U phases=U(ceilf(8.f*outputSize.width*outputSize.width/(float(renderSize.width)*renderSize.width)));
        U i=frame%phases+1;
        jitter[0]=upscale?halton(i,2):0;
        jitter[1]=upscale?halton(i,3):0;
    }
    bool capture(const float* projection){
        using namespace DirectX;
        if(valid)return true;
        U manager=w(viewDistance::cameraManager);
        if(!manager)return false;
        U address=w(manager+8);
        if(address<0x1000000 || address>heapEnd-0x23c || projection[11]!=1.f || projection[5]<=0)return false;
        Matrix p,v;
        memcpy(&v,ptr(address+0x1fc),64);
        memcpy(&p,projection,64);
        for(U i=0;i<4;i++)p.m[i][2]=.5f*(p.m[i][2]+p.m[i][3]);
        float n=-p._43/p._33,f=-p._43/(p._33-1.f);
        if(!(n>0 && f>n && isfinite(f)))return false;
        auto view=XMLoadFloat4x4(&v),proj=XMLoadFloat4x4(&p);
        auto inv=XMMatrixInverse(nullptr,view);
        if(XMMatrixIsInfinite(inv) || XMMatrixIsNaN(inv))return false;
        auto vp=view*proj;
        if(address!=lastCamera || !reset && (
            XMVectorGetX(XMVector3Length(inv.r[3]-XMLoadFloat4x4(&camera.inverseView).r[3]))>1500.f ||
            XMVectorGetX(XMVector3Dot(inv.r[2],XMLoadFloat4x4(&camera.inverseView).r[2]))<.7f ||
            fabsf(p._22-camera.projection._22)>.25f*p._22))reset=true;
        lastCamera=address;
        previousVP=lastVP;
        previousProjection=reset?p:camera.projection;
        camera.view=v;camera.projection=p;
        camera.nearPlane=n;camera.farPlane=f;camera.fov=2*atanf(1.f/p._22);
        XMStoreFloat4x4(&camera.inverseView,inv);
        XMStoreFloat4x4(&camera.clipToPrevious,reset?XMMatrixIdentity():
            XMMatrixInverse(nullptr,proj)*inv*XMLoadFloat4x4(&lastVP));
        XMStoreFloat4x4(&lastVP,vp);
        valid=true;return true;
    }
    // Match repeated draws of a shared rigid mesh by nearest unused world
    // transform. Transient world-space batches instead reproject the camera.
    void motion(const Mesh& key,const float* model,Matrix& prevClip){
        using namespace DirectX;
        Matrix mv;memcpy(&mv,model,64);
        auto modelView=XMLoadFloat4x4(&mv);
        auto world=modelView*XMLoadFloat4x4(&camera.inverseView);
        bool batch=memcmp(&mv,&camera.view,64)==0;
        if(!reset){
            XMStoreFloat4x4(&prevClip,world*XMLoadFloat4x4(&previousVP));
        }else XMStoreFloat4x4(&prevClip,modelView*XMLoadFloat4x4(&camera.projection));
        if(batch)return;
        Instance draw{};draw.modelView=mv;
        XMStoreFloat4x4(&draw.world,world);
        current[key].push_back(draw);
        if(reset)return;
        auto it=previous.find(key);
        if(it==previous.end())return;
        Instance* best=nullptr;float distance=600.f*600.f;
        for(auto& item:it->second){
            if(item.used)continue;
            auto delta=XMLoadFloat4x4(&item.world).r[3]-world.r[3];
            float d=XMVectorGetX(XMVector3LengthSq(delta));
            if(d<distance){distance=d;best=&item;}
        }
        if(best){
            best->used=true;
            XMStoreFloat4x4(&prevClip,XMLoadFloat4x4(&best->modelView)*XMLoadFloat4x4(&previousProjection));
        }
    }
};
