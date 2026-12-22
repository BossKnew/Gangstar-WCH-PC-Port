#pragma once
#include <api/include/ffx_api_loader.h>
#include <api/include/dx12/ffx_api_dx12.h>
#include <upscalers/include/ffx_upscale.h>
#include <framegeneration/include/ffx_framegeneration.h>
#include <framegeneration/include/dx12/ffx_api_framegeneration_dx12.h>
#include <atomic>

namespace upscale {
struct FidelityFX final:Provider {
    ffxFunctions api{};
    ffxContext sr{},fg{},chain{};
    IDXGISwapChain4* proxy=nullptr; // owned by the swapchain context
    uint64_t srId{},fgId{},chainId{};
    ID3D12Device* device{};
    Config config{};
    bool generating=false;
    atomic_uint generated{},callbackError{};
    Backend backend()const override{return Backend::FSR;}
    static bool ok(ffxReturnCode_t r,const char* action){
        if(r)report("FSR 3 %s failed code=%u",action,r);
        return !r;
    }
    uint64_t findV3(uint64_t type){
        uint64_t count=0;
        ffxQueryDescGetVersions query{{FFX_API_QUERY_DESC_TYPE_GET_VERSIONS},type,device,&count};
        if(api.Query(nullptr,&query.header) || !count)return 0;
        vector<uint64_t> ids(count);vector<const char*> names(count);
        query.versionIds=ids.data();query.versionNames=names.data();
        if(api.Query(nullptr,&query.header))return 0;
        // The same 2.4 loader can also expose FSR 2 and 4. Never pick the
        // default implementation by accident on an ML-capable adapter.
        for(size_t i=0;i<count;i++){
            if(!names[i])continue;
            report("FidelityFX provider %s id=%llx",names[i],ids[i]);
            if(strstr(names[i],"3.1."))return ids[i];
        }
        return 0;
    }
    void probe(ID3D12Device* dev,const DXGI_ADAPTER_DESC1& gpu,bool window){
        device=dev;
        auto mod=loadSdk(L"amd_fidelityfx_loader_dx12.dll");
        if(!mod || (gpu.Flags&DXGI_ADAPTER_FLAG_SOFTWARE))return;
        ffxLoadFunctions(&api,mod);
        if(!api.Query || !api.CreateContext || !api.DestroyContext || !api.Dispatch || !api.Configure)return;
        D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_2};
        if(FAILED(dev->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof sm)) ||
           sm.HighestShaderModel<D3D_SHADER_MODEL_6_2)return;
        srId=findV3(FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE);
        pcOptions::caps.sr[2]=srId!=0;
        if(!window)return;
        fgId=findV3(FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION);
        chainId=findV3(FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_FOR_HWND_DX12);
        // FSR 3.1 FG exposes one interpolated frame. AMD's supported GeForce
        // range starts at RTX 20. RDNA supports wave32, unlike older GCN.
        D3D12_FEATURE_DATA_D3D12_OPTIONS1 wave{};
        bool wave32=SUCCEEDED(dev->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS1,&wave,sizeof wave)) &&
            wave.WaveOps && wave.WaveLaneCountMin<=32;
        if(fgId && chainId && wave32 && (gpu.VendorId!=0x10de || wcsstr(gpu.Description,L"RTX")))
            pcOptions::caps.maxFactor[2]=2;
    }
    Extent selectSize(Extent out,UINT quality)override{
        Extent result{};
        ffxOverrideVersion version{{FFX_API_DESC_TYPE_OVERRIDE_VERSION},srId};
        ffxCreateBackendDX12Desc dx{{FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12},device};
        version.header.pNext=&dx.header;
        ffxQueryDescUpscaleGetRenderResolutionFromQualityMode query{
            {FFX_API_QUERY_DESC_TYPE_UPSCALE_GETRENDERRESOLUTIONFROMQUALITYMODE,&version.header},
            out.width,out.height,FFX_UPSCALE_QUALITY_MODE_PERFORMANCE-quality,&result.width,&result.height};
        if(!ok(api.Query(nullptr,&query.header),"render resolution"))return {};
        return result;
    }
    bool setup(const Config& c)override{
        config=c;
        ffxOverrideVersion version{{FFX_API_DESC_TYPE_OVERRIDE_VERSION},srId};
        ffxCreateContextDescUpscaleVersion abi{{FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION,&version.header},FFX_UPSCALER_VERSION};
        ffxCreateBackendDX12Desc dx{{FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12,&abi.header},c.device};
        ffxCreateContextDescUpscale desc{{FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE,&dx.header}};
        desc.flags=FFX_UPSCALE_ENABLE_NON_LINEAR_COLORSPACE;
        desc.maxRenderSize={c.render.width,c.render.height};
        desc.maxUpscaleSize={c.output.width,c.output.height};
        return ok(api.CreateContext(&sr,&desc.header,nullptr),"upscale setup");
    }
    template<class T>void inputs(T& d,const Frame& f){
        d.commandList=f.commands;
        d.renderSize={config.render.width,config.render.height};
        d.depth=ffxApiGetResourceDX12(f.depth);
        d.motionVectors=ffxApiGetResourceDX12(f.motion);
        d.motionVectorScale={1,1};d.jitterOffset={f.jitterPixels[0],f.jitterPixels[1]};
        d.frameTimeDelta=f.dtMilliseconds;d.reset=f.resetHistory;
        d.cameraNear=f.nearPlane;d.cameraFar=f.farPlane;
        d.cameraFovAngleVertical=f.verticalFovRadians;d.viewSpaceToMetersFactor=.01f;
    }
    bool evaluate(const Frame& f)override{
        ffxDispatchDescUpscale d{{FFX_API_DISPATCH_DESC_TYPE_UPSCALE}};
        inputs(d,f);
        d.color=ffxApiGetResourceDX12(f.color);
        d.output=ffxApiGetResourceDX12(f.output,FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        d.upscaleSize={config.output.width,config.output.height};
        d.preExposure=1;d.flags=FFX_UPSCALE_FLAG_NON_LINEAR_COLOR_SRGB;
        return ok(api.Dispatch(&sr,&d.header),"upscale dispatch");
    }
    void shutdown()override{
        if(sr)api.DestroyContext(&sr,nullptr);
        sr=nullptr;
    }
    bool createChain(const Config& c,HWND window,IDXGIFactory2* factory,DXGI_SWAP_CHAIN_DESC1& sd,ComPtr<IDXGISwapChain3>& out){
        config=c;
        ffxCreateContextDescFrameGenerationSwapChainVersionDX12 abi{
            {FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_VERSION_DX12},FFX_FRAMEGENERATION_SWAPCHAIN_DX12_VERSION};
        ffxOverrideVersion versionChain{{FFX_API_DESC_TYPE_OVERRIDE_VERSION},chainId};
        abi.header.pNext=&versionChain.header;
        DXGI_SWAP_CHAIN_FULLSCREEN_DESC full{};full.Windowed=TRUE;
        IDXGISwapChain4* swap=nullptr;
        ffxCreateContextDescFrameGenerationSwapChainForHwndDX12 desc{
            {FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_FOR_HWND_DX12,&abi.header},
            &swap,window,&sd,&full,factory,c.queue};
        if(!ok(api.CreateContext(&chain,&desc.header,nullptr),"swap chain"))return false;
        out.Attach(swap);
        proxy=swap;
        ffxOverrideVersion version{{FFX_API_DESC_TYPE_OVERRIDE_VERSION},fgId};
        auto format=ffxApiGetSurfaceFormatDX12(sd.Format);
        ffxCreateContextDescFrameGenerationHudless hud{{FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION_HUDLESS,&version.header},format};
        ffxCreateContextDescFrameGenerationVersion fgAbi{{FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION_VERSION,&hud.header},FFX_FRAMEGENERATION_VERSION};
        ffxCreateBackendDX12Desc dx{{FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12,&fgAbi.header},c.device};
        ffxCreateContextDescFrameGeneration g{{FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION,&dx.header}};
        g.displaySize={sd.Width,sd.Height};g.maxRenderSize={c.render.width,c.render.height};
        g.backBufferFormat=format;
        return ok(api.CreateContext(&fg,&g.header,nullptr),"FG setup");
    }
    static ffxReturnCode_t interpolate(ffxDispatchDescFrameGeneration* params,void* user){
        auto& self=*static_cast<FidelityFX*>(user);
        auto result=self.api.Dispatch(&self.fg,&params->header);
        if(result)self.callbackError=result;
        else self.generated+=params->numGeneratedFrames;
        return result;
    }
    bool prepare(const Frame* f,ID3D12Resource* hudless){
        if(!fg || (!f && !generating))return true;
        ffxConfigureDescFrameGeneration desc{{FFX_API_CONFIGURE_DESC_TYPE_FRAMEGENERATION}};
        desc.swapChain=proxy;
        desc.frameGenerationEnabled=f!=nullptr;
        desc.generationRect={0,0,int(config.output.width),int(config.output.height)};
        if(f){
            desc.frameGenerationCallback=interpolate;desc.frameGenerationCallbackUserContext=this;
            desc.frameID=f->number;desc.HUDLessColor=ffxApiGetResourceDX12(hudless);
        }
        if(!ok(api.Configure(&fg,&desc.header),"FG configure"))return false;
        generating=f!=nullptr;
        if(!f)return true;
        if(!ok(callbackError.exchange(0),"interpolation"))return false;
        ffxDispatchDescFrameGenerationPrepareV2 d{{FFX_API_DISPATCH_DESC_TYPE_FRAMEGENERATION_PREPARE_V2}};
        inputs(d,*f);d.frameID=f->number;
        auto& m=f->camera.inverseView;
        memcpy(d.cameraPosition,m.m[3],12);memcpy(d.cameraRight,m.m[0],12);
        memcpy(d.cameraUp,m.m[1],12);memcpy(d.cameraForward,m.m[2],12);
        return ok(api.Dispatch(&fg,&d.header),"FG prepare");
    }
    void drain(){
        if(!chain)return;
        prepare(nullptr,nullptr);
        ffxDispatchDescFrameGenerationSwapChainWaitForPresentsDX12 d{{FFX_API_DISPATCH_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_WAIT_FOR_PRESENTS_DX12}};
        ok(api.Dispatch(&chain,&d.header),"wait for presents");
        if(fg)api.DestroyContext(&fg,nullptr);
        fg=nullptr;
    }
    void releaseChain(){
        if(chain)api.DestroyContext(&chain,nullptr);
        chain=nullptr;proxy=nullptr;
    }
};
}
