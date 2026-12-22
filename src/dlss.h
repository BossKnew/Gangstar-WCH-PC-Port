#pragma once
#include <sl.h>
#include <sl_dlss.h>
#include <sl_dlss_g.h>
#include <sl_reflex.h>
#include <sl_pcl.h>
#include <sl_security.h>
#include <future>

// The inline feature helpers use this single core export. Resolve it only
// after verifying the production interposer. DXGI/D3D12 stay linked to Windows.
static PFun_slGetFeatureFunction* getSlFeature{};
extern "C" sl::Result slGetFeatureFunction(sl::Feature feature,const char* name,void*& fn){
    return getSlFeature(feature,name,fn);
}

namespace upscale {
struct Streamline final:Provider {
    PFun_slInit* init{};
    PFun_slShutdown* stop{};
    PFun_slSetD3DDevice* setDevice{};
    PFun_slGetNewFrameToken* newToken{};
    PFun_slIsFeatureSupported* supported{};
    PFun_slSetConstants* constants{};
    PFun_slSetTagForFrame* setTags{};
    PFun_slEvaluateFeature* evaluateFeature{};
    PFun_slFreeResources* freeResources{};
    PFun_slUpgradeInterface* upgrade{};
    PFun_slGetNativeInterface* getNative{};
    PFun_slGetFeatureRequirements* requirements{};
    PFun_slSetFeatureLoaded* loadFeature{};
    PFun_slDLSSGGetState* fgState{};
    PFun_slDLSSGSetOptions* fgOptions{};
    sl::FrameToken* token{};
    sl::ViewportHandle viewport{0};
    sl::DLSSOptions options{};
    sl::DLSSGOptions generation{};
    Config config{};
    bool ready=false,hasSR=false,loadedFG=false,reflex=false,active=false;
    U generated=0,ping=0;
    ComPtr<ID3D12CommandQueue> proxyQueue;
    Backend backend()const override{return Backend::DLSS;}
    static bool ok(sl::Result result,const char* step){
        if(result!=sl::Result::eOk)report("Streamline %s code=%u",step,U(result));
        return result==sl::Result::eOk;
    }
    template<class T>bool resolve(HMODULE mod,T*& ptr,const char* name){
        ptr=reinterpret_cast<T*>(GetProcAddress(mod,name));return ptr!=nullptr;
    }
    bool resolveFG(){
        return ok(getSlFeature(sl::kFeatureDLSS_G,"slDLSSGGetState",reinterpret_cast<void*&>(fgState)),"FG state export") &&
               ok(getSlFeature(sl::kFeatureDLSS_G,"slDLSSGSetOptions",reinterpret_cast<void*&>(fgOptions)),"FG options export");
    }
    void probe(ID3D12Device* dev,DXGI_ADAPTER_DESC1& gpu,bool window,void (*pollWindow)()){
        if(gpu.VendorId!=0x10de || !window)return; // SL requires a DXGI Present for each frame
        double start=now();
        const auto file=fs::absolute(L"sl.interposer.dll");
        if(!fs::exists(file) || !sl::security::verifyEmbeddedSignature(file.c_str())){
            report("Streamline interposer missing or signature verification failed");return;
        }
        HMODULE mod=loadSdk(L"sl.interposer.dll");
        if(verbose)report("Streamline verify and load %.2f ms",1000*(now()-start));
        if(!mod || !resolve(mod,init,"slInit") || !resolve(mod,stop,"slShutdown") ||
           !resolve(mod,getSlFeature,"slGetFeatureFunction") || !resolve(mod,supported,"slIsFeatureSupported") ||
           !resolve(mod,setDevice,"slSetD3DDevice") || !resolve(mod,newToken,"slGetNewFrameToken") ||
           !resolve(mod,constants,"slSetConstants") || !resolve(mod,setTags,"slSetTagForFrame") ||
           !resolve(mod,evaluateFeature,"slEvaluateFeature") || !resolve(mod,freeResources,"slFreeResources") ||
           !resolve(mod,getNative,"slGetNativeInterface") || !resolve(mod,requirements,"slGetFeatureRequirements") ||
           !resolve(mod,upgrade,"slUpgradeInterface") || !resolve(mod,loadFeature,"slSetFeatureLoaded"))return;
        sl::Preferences p{};
        const sl::Feature features[]={sl::kFeatureDLSS,sl::kFeatureDLSS_G,sl::kFeatureReflex,sl::kFeaturePCL};
        p.featuresToLoad=features;p.numFeaturesToLoad=UINT(size(features));
        p.engine=sl::EngineType::eCustom;p.engineVersion="3.1.2";
        p.projectId="c3241152-aeb6-47fc-b003-f88243451143";
        p.renderAPI=sl::RenderAPI::eD3D12;
        p.flags=sl::PreferenceFlags::eUseManualHooking|sl::PreferenceFlags::eDisableCLStateTracking|
            sl::PreferenceFlags::eUseDXGIFactoryProxy|sl::PreferenceFlags::eUseFrameBasedResourceTagging;
        auto root=fs::current_path();const wchar_t* path=root.c_str();
        p.pathsToPlugins=&path;p.numPathsToPlugins=1;
        // Driver discovery can take several seconds. Keep the window responsive
        // but finish both calls before any queue, swap chain or other SL call.
        auto loading=async(launch::async,[&]{
            auto result=init(p,sl::kSDKVersion);
            if(result!=sl::Result::eOk)return result;
            result=setDevice(dev);
            if(result!=sl::Result::eOk)stop();
            return result;
        });
        while(loading.wait_for(chrono::milliseconds(16))!=future_status::ready)pollWindow();
        if(!ok(loading.get(),"initialize device"))return;
        ready=true;
        sl::AdapterInfo adapter{};
        adapter.deviceLUID=(uint8_t*)&gpu.AdapterLuid;adapter.deviceLUIDSizeInBytes=sizeof(gpu.AdapterLuid);
        auto& caps=pcOptions::caps;
        caps.sr[1]=ok(supported(sl::kFeatureDLSS,adapter),"SR support");
        sl::DLSSGState g{};sl::ReflexState r{};
        sl::FeatureRequirements req{};
        if(ok(supported(sl::kFeatureDLSS_G,adapter),"FG support") &&
           ok(requirements(sl::kFeatureDLSS_G,req),"FG requirements") &&
           (U(req.flags)&U(sl::FeatureRequirementFlags::eD3D12Supported)) && req.maxNumViewports &&
           ok(supported(sl::kFeatureReflex,adapter),"Reflex support") &&
           ok(supported(sl::kFeaturePCL,adapter),"PCL support") && resolveFG() &&
           ok(slReflexGetState(r),"Reflex state") && r.lowLatencyAvailable &&
           ok(fgState(viewport,g,nullptr),"FG state") && g.numFramesToGenerateMax){
            caps.maxFactor[1]=1+min(3u,g.numFramesToGenerateMax);
            caps.dlssMinimum=g.minWidthOrHeight;
            caps.dlssVsync=g.bIsVsyncSupportAvailable==sl::Boolean::eTrue &&
                !(U(req.flags)&U(sl::FeatureRequirementFlags::eVSyncOffRequired));
            ping=r.statsWindowMessage;
            loadedFG=true;
        }
    }
    bool createQueue(ID3D12Device* device,const D3D12_COMMAND_QUEUE_DESC& desc,ComPtr<ID3D12CommandQueue>& native){
        if(!loadedFG)return false;
        ComPtr<ID3D12Device> owner=device;
        if(!proxy(owner) || FAILED(owner->CreateCommandQueue(&desc,IID_PPV_ARGS(&proxyQueue))))return false;
        return ok(getNative(proxyQueue.Get(),reinterpret_cast<void**>(native.GetAddressOf())),"native queue");
    }
    bool selectFG(bool on,const Config& c,UINT multiplier){
        config=c;
        if(on!=loadedFG){
            if(!ok(loadFeature(sl::kFeatureDLSS_G,on),"load FG"))return false;
            loadedFG=on;
        }
        if(!on)return true;
        // Feature pointers change when a plugin is reloaded.
        if(!resolveFG())return false;
        sl::ReflexOptions r{};r.mode=sl::ReflexMode::eLowLatency;
        if(!ok(slReflexSetOptions(r),"Reflex enable"))return false;
        reflex=true;
        generation.numFramesToGenerate=multiplier-1;
        generation.mvecDepthWidth=c.render.width;generation.mvecDepthHeight=c.render.height;
        generation.colorWidth=c.output.width;generation.colorHeight=c.output.height;
        generation.mvecBufferFormat=DXGI_FORMAT_R16G16_FLOAT;generation.depthBufferFormat=DXGI_FORMAT_R32_FLOAT;
        generation.colorBufferFormat=generation.hudLessBufferFormat=c.colorFormat;
        generation.uiBufferFormat=DXGI_FORMAT_R8_UNORM;
        return true;
    }
    template<class T>bool proxy(ComPtr<T>& obj){
        // SL takes its own AddRef on the native object. Release the host's
        // original reference or DXGI will refuse the next flip chain on HWND.
        void* wrapped=obj.Get();
        if(!ok(upgrade(&wrapped),"upgrade interface"))return false;
        if(wrapped!=obj.Get())obj.Attach(static_cast<T*>(wrapped));
        return true;
    }
    Extent selectSize(Extent out,UINT quality)override{
        constexpr sl::DLSSMode modes[]={sl::DLSSMode::eMaxPerformance,sl::DLSSMode::eBalanced,sl::DLSSMode::eMaxQuality};
        options.mode=modes[quality];options.outputWidth=out.width;options.outputHeight=out.height;
        options.colorBuffersHDR=sl::Boolean::eFalse;options.useAutoExposure=sl::Boolean::eTrue;
        sl::DLSSOptimalSettings s{};
        if(!ok(slDLSSGetOptimalSettings(options,s),"optimal resolution"))return {};
        // DLSS Balanced defaults to 58%. Prefer 1/1.7 where the runtime
        // allows that input size. Keep SDK-only fixed resolutions valid.
        if(quality==1){
            Extent requested{out.width*10/17,out.height*10/17};
            if(requested.width>=s.renderWidthMin && requested.width<=s.renderWidthMax &&
               requested.height>=s.renderHeightMin && requested.height<=s.renderHeightMax)return requested;
        }
        return {s.optimalRenderWidth,s.optimalRenderHeight};
    }
    bool setup(const Config& c)override{
        config=c;hasSR=ok(slDLSSSetOptions(viewport,options),"SR setup");
        return hasSR;
    }
    void begin(U id){
        token=nullptr;
        if(!ready || (!hasSR && !reflex))return;
        if(!ok(newToken(token,&id),"frame token"))return;
        if(reflex){
            slReflexSleep(*token);
            mark(sl::PCLMarker::eSimulationStart);
            mark(sl::PCLMarker::eControllerInputSample);
        }
    }
    void mark(sl::PCLMarker marker){
        if(reflex && token)slPCLSetMarker(marker,*token);
    }
    bool common(const Frame& f){
        using namespace DirectX;
        if(!token)return false;
        sl::Constants c{};
        auto store=[](sl::float4x4& out,FXMMATRIX m){
            XMFLOAT4X4 v;XMStoreFloat4x4(&v,m);memcpy(&out,&v,sizeof v);
        };
        auto p=XMLoadFloat4x4(&f.camera.projection),prev=XMLoadFloat4x4(&f.camera.clipToPrevious);
        store(c.cameraViewToClip,p);store(c.clipToCameraView,XMMatrixInverse(nullptr,p));
        store(c.clipToLensClip,XMMatrixIdentity());
        store(c.clipToPrevClip,prev);store(c.prevClipToClip,XMMatrixInverse(nullptr,prev));
        const auto& m=f.camera.inverseView;
        auto row=[&](U i){return sl::float3(m.m[i][0],m.m[i][1],m.m[i][2]);};
        c.cameraPos=row(3);c.cameraFwd=row(2);c.cameraRight=row(0);c.cameraUp=row(1);
        c.cameraNear=f.nearPlane;c.cameraFar=f.farPlane;c.cameraFOV=f.verticalFovRadians;
        c.cameraAspectRatio=float(config.output.width)/config.output.height;
        c.cameraPinholeOffset={0,0};c.jitterOffset={f.jitterPixels[0],f.jitterPixels[1]};
        c.mvecScale={1.f/config.render.width,1.f/config.render.height};
        c.depthInverted=c.motionVectors3D=sl::Boolean::eFalse;
        c.cameraMotionIncluded=sl::Boolean::eTrue;c.motionVectorsInvalidValue=-65504.f;
        c.reset=f.resetHistory?sl::Boolean::eTrue:sl::Boolean::eFalse;
        return ok(constants(c,*token,viewport),"camera");
    }
    static sl::Resource texture(ID3D12Resource* p,UINT state=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE){
        return {sl::ResourceType::eTex2d,p,state};
    }
    bool evaluate(const Frame& f)override{
        auto color=texture(f.color),depth=texture(f.depth),motion=texture(f.motion);
        auto output=texture(f.output,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        sl::ResourceTag tags[]={{&color,sl::kBufferTypeScalingInputColor,sl::eValidUntilEvaluate},
            {&output,sl::kBufferTypeScalingOutputColor,sl::eValidUntilEvaluate},
            {&depth,sl::kBufferTypeDepth,sl::eValidUntilEvaluate},
            {&motion,sl::kBufferTypeMotionVectors,sl::eValidUntilEvaluate}};
        const sl::BaseStructure* inputs[]={&viewport};
        return token && ok(setTags(*token,viewport,tags,UINT(size(tags)),f.commands),"SR tags") &&
            ok(evaluateFeature(sl::kFeatureDLSS,*token,inputs,1,f.commands),"SR evaluate");
    }
    bool enable(bool on){
        if(active==on)return true;
        generation.mode=on?sl::DLSSGMode::eOn:sl::DLSSGMode::eOff;
        if(!ok(fgOptions(viewport,generation),"FG mode"))return false;
        active=on;return true;
    }
    bool prepare(const Frame& f,ID3D12Resource* hudless,ID3D12Resource* uiAlpha){
        auto depth=texture(f.depth),motion=texture(f.motion),color=texture(hudless),ui=texture(uiAlpha);
        sl::ResourceTag tags[]={{&depth,sl::kBufferTypeDepth,sl::eValidUntilPresent},
            {&motion,sl::kBufferTypeMotionVectors,sl::eValidUntilPresent},
            {&color,sl::kBufferTypeHUDLessColor,sl::eValidUntilPresent},
            {&ui,sl::kBufferTypeUIAlpha,sl::eValidUntilPresent}};
        return token && enable(true) && ok(setTags(*token,viewport,tags,UINT(size(tags)),f.commands),"FG tags");
    }
    bool afterPresent(){
        if(!active)return true;
        sl::DLSSGState g{};
        if(!ok(fgState(viewport,g,nullptr),"FG present state"))return false;
        if(g.numFramesActuallyPresented>1)generated+=g.numFramesActuallyPresented-1;
        if(g.status!=sl::DLSSGStatus::eOk)report("DLSS FG status=%u",U(g.status));
        return g.status==sl::DLSSGStatus::eOk;
    }
    void drain(){
        enable(false);
        if(reflex){
            slReflexSetOptions(sl::ReflexOptions{});
            reflex=false;
        }
    }
    void shutdown()override{
        if(hasSR){
            options.mode=sl::DLSSMode::eOff;
            slDLSSSetOptions(viewport,options);
            freeResources(sl::kFeatureDLSS,viewport);
            hasSR=false;
        }
    }
    void close(){
        proxyQueue.Reset();
        if(ready)stop();
        ready=false;
    }
};
}
