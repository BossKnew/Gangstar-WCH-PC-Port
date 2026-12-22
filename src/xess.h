#pragma once
#include <xess/xess_d3d12.h>
#include <xess_fg/xefg_swapchain_d3d12.h>
#include <xell/xell_d3d12.h>

namespace upscale {
struct Xe final:Provider {
    xess_context_handle_t sr{};
    xefg_swapchain_handle_t fg{};
    xell_context_handle_t ll{};
    xess_d3d12_init_params_t init{};
    Config config{};
    ID3D12Device* device{};
    bool active=false,initialized=false;
    U generated=0;
    Backend backend()const override{return Backend::XeSS;}
    static bool ok(int result,const char* action){
        if(result<0)report("XeSS %s failed code=%d",action,result);
        return result>=0;
    }
    bool openFG(){
        return ok(xellD3D12CreateContext(device,&ll),"XeLL context") &&
            ok(xefgSwapChainD3D12CreateContext(device,&fg),"FG context") &&
            ok(xefgSwapChainSetLatencyReduction(fg,ll),"latency reduction");
    }
    void probe(ID3D12Device* dev,const DXGI_ADAPTER_DESC1& gpu,bool window){
        device=dev;
        if(loadSdk(L"libxess.dll") && ok(xessD3D12CreateContext(dev,&sr),"SR probe")){
            pcOptions::caps.sr[3]=true;
            shutdown();
        }
        if(!window || !loadSdk(L"libxell.dll") || !loadSdk(L"libxess_fg.dll"))return;
        xefg_swapchain_properties_t p{};
        if(openFG() && ok(xefgSwapChainGetProperties(fg,&p),"FG properties") && p.maxSupportedInterpolations)
            pcOptions::caps.maxFactor[3]=1+min(gpu.VendorId==0x8086?3u:1u,p.maxSupportedInterpolations);
        releaseChain();
    }
    Extent selectSize(Extent out,UINT quality)override{
        if(!ok(xessD3D12CreateContext(device,&sr),"SR context") ||
           !ok(xessForceLegacyScaleFactors(sr,true),"legacy scale factors"))return {};
        constexpr xess_quality_settings_t modes[]={XESS_QUALITY_SETTING_PERFORMANCE,
            XESS_QUALITY_SETTING_BALANCED,XESS_QUALITY_SETTING_QUALITY};
        init.outputResolution={out.width,out.height};
        init.qualitySetting=modes[quality];init.initFlags=XESS_INIT_FLAG_LDR_INPUT_COLOR;
        xess_2d_t optimal{},low{},high{};
        if(!ok(xessGetOptimalInputResolution(sr,&init.outputResolution,init.qualitySetting,
                &optimal,&low,&high),"input resolution"))return {};
        return {optimal.x,optimal.y};
    }
    bool setup(const Config& c)override{
        config=c;
        return ok(xessD3D12Init(sr,&init),"SR init");
    }
    bool evaluate(const Frame& f)override{
        xess_d3d12_execute_params_t d{};
        d.pColorTexture=f.color;d.pVelocityTexture=f.motion;d.pDepthTexture=f.depth;d.pOutputTexture=f.output;
        d.jitterOffsetX=f.jitterPixels[0];d.jitterOffsetY=f.jitterPixels[1];
        d.exposureScale=1;d.inputWidth=config.render.width;d.inputHeight=config.render.height;
        d.resetHistory=f.resetHistory;
        return ok(xessD3D12Execute(sr,f.commands,&d),"execute");
    }
    void shutdown()override{
        if(sr)ok(xessDestroyContext(sr),"SR destroy");
        sr=nullptr;
    }
    bool createChain(const Config& c,HWND window,IDXGIFactory2* factory,DXGI_SWAP_CHAIN_DESC1& sd,
                     ComPtr<IDXGISwapChain3>& out,UINT multiplier){
        config=c;
        if(!openFG())return false;
        xefg_swapchain_d3d12_init_params_t p{};
        p.maxInterpolatedFrames=XEFG_SWAPCHAIN_USE_MAX_SUPPORTED_INTERPOLATED_FRAMES;
        p.uiMode=XEFG_SWAPCHAIN_UI_MODE_BACKBUFFER_HUDLESS;
        if(!ok(xefgSwapChainD3D12InitFromSwapChainDesc(fg,window,&sd,nullptr,c.queue,factory,&p),"FG init"))return false;
        initialized=true;
        xell_sleep_params_t sleep{};sleep.bLowLatencyMode=1;
        return ok(xefgSwapChainD3D12GetSwapChainPtr(fg,IID_PPV_ARGS(&out)),"swap chain") &&
            ok(xefgSwapChainD3D12GetInitializationParameters(fg,&p),"FG limits") &&
            multiplier-1<=p.maxInterpolatedFrames &&
            ok(xefgSwapChainSetNumInterpolatedFrames(fg,multiplier-1),"FG multiplier") &&
            ok(xellSetSleepMode(ll,&sleep),"XeLL sleep mode") &&
            ok(xefgSwapChainSetEnabled(fg,false),"FG initial state");
    }
    void begin(U id){
        if(!initialized)return;
        xellSleep(ll,id);
        xellAddMarkerData(ll,id,XELL_SIMULATION_START);
        xellAddMarkerData(ll,id,XELL_INPUT_SAMPLE);
    }
    void mark(U id,xell_latency_marker_type_t marker){
        if(initialized)xellAddMarkerData(ll,id,marker);
    }
    bool enable(bool on){
        if(!initialized || on==active)return true;
        if(!ok(xefgSwapChainSetEnabled(fg,on),"enable FG"))return false;
        active=on;return true;
    }
    bool prepare(const Frame& f,ID3D12Resource* hudless){
        if(!enable(true))return false;
        U id=U(f.number);
        auto tag=[&](xefg_swapchain_resource_type_t type,ID3D12Resource* res,Extent size){
            xefg_swapchain_d3d12_resource_data_t data{};
            data.type=type;data.pResource=res;data.resourceSize={size.width,size.height};
            data.validity=XEFG_SWAPCHAIN_RV_UNTIL_NEXT_PRESENT;
            data.incomingState=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
            return ok(xefgSwapChainD3D12TagFrameResource(fg,nullptr,id,&data),"tag");
        };
        xefg_swapchain_frame_constant_data_t d{};
        memcpy(d.viewMatrix,&f.camera.view,64);memcpy(d.projectionMatrix,&f.camera.projection,64);
        d.resetHistory=f.resetHistory;d.frameRenderTime=f.dtMilliseconds;
        d.motionVectorScaleX=d.motionVectorScaleY=1;
        d.jitterOffsetX=f.jitterPixels[0];d.jitterOffsetY=f.jitterPixels[1];
        return tag(XEFG_SWAPCHAIN_RES_HUDLESS_COLOR,hudless,config.output) &&
            tag(XEFG_SWAPCHAIN_RES_MOTION_VECTOR,f.motion,config.render) &&
            tag(XEFG_SWAPCHAIN_RES_DEPTH,f.depth,config.render) &&
            ok(xefgSwapChainTagFrameConstants(fg,id,&d),"constants") &&
            ok(xefgSwapChainSetPresentId(fg,id),"present ID");
    }
    bool afterPresent(){
        if(!initialized)return true;
        xefg_swapchain_present_status_t status{};
        if(!ok(xefgSwapChainGetLastPresentStatus(fg,&status),"present status"))return false;
        if(!active)return true;
        if(status.framesPresented>1)generated+=status.framesPresented-1;
        return ok(status.frameGenResult,"interpolation");
    }
    void releaseChain(){
        if(fg)ok(xefgSwapChainDestroy(fg),"FG destroy");
        if(ll)ok(xellDestroyContext(ll),"XeLL destroy");
        fg=nullptr;ll=nullptr;initialized=active=false;
    }
};
}
