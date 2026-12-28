#pragma once
#include <xess/xess_d3d12.h>

namespace upscale {
struct Xe final:Provider {
    xess_context_handle_t sr{};
    xess_d3d12_init_params_t init{};
    Config config{};
    ID3D12Device* device{};
    static bool ok(int result,const char* action){
        if(result<0)report("XeSS %s failed code=%d",action,result);
        return result>=0;
    }
    void probe(ID3D12Device* dev){
        device=dev;
        if(loadSdk(L"libxess.dll") && ok(xessD3D12CreateContext(dev,&sr),"SR probe")){
            pcOptions::xeSupported=true;
            shutdown();
        }
    }
    Extent selectSize(Extent out,UINT mode)override{
        // Our presets define the scale. Select a matching XeSS operating
        // range, then supply the actual input size on every execute.
        UINT tenths;
        switch(mode){
        case pcOptions::Quality:     tenths=15;init.qualitySetting=XESS_QUALITY_SETTING_QUALITY;break;
        case pcOptions::Balanced:    tenths=17;init.qualitySetting=XESS_QUALITY_SETTING_BALANCED;break;
        case pcOptions::Performance: tenths=20;init.qualitySetting=XESS_QUALITY_SETTING_PERFORMANCE;break;
        default:return {};
        }
        if(!ok(xessD3D12CreateContext(device,&sr),"SR context") ||
           !ok(xessForceLegacyScaleFactors(sr,true),"legacy scale factors"))return {};
        init.outputResolution={out.width,out.height};
        init.initFlags=XESS_INIT_FLAG_LDR_INPUT_COLOR;
        xess_2d_t optimal{},low{},high{};
        if(!ok(xessGetOptimalInputResolution(sr,&init.outputResolution,init.qualitySetting,
                &optimal,&low,&high),"input resolution"))return {};
        // Fractional dimensions must round up to meet the XeSS minimum.
        auto scaled=[&](UINT pixels){return (pixels*10+tenths-1)/tenths;};
        Extent input{scaled(out.width),scaled(out.height)};
        if(input.width<low.x || input.width>high.x || input.height<low.y || input.height>high.y){
            report("XeSS input %ux%u outside supported range %ux%u..%ux%u",
                   input.width,input.height,low.x,low.y,high.x,high.y);
            return {};
        }
        return input;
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
};
}
