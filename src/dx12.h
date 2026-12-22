#pragma once
#include "core.h"
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include "upscale.h"
#include "shader.h"
using Microsoft::WRL::ComPtr;
using Resource=ComPtr<ID3D12Resource>;
#ifdef WCH_WITH_SDK
namespace upscale {
// The executable's directory is set by WinMain. Keep optional libraries
// resident until process exit (the Intel imports use MSVC delay loading).
static HMODULE loadSdk(const wchar_t* name){
    auto dll=fs::absolute(name);
    auto h=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!h)report("Optional runtime %ls unavailable (%u)",name,GetLastError());
    return h;
}
}
#include "fsr3.h"
#include "xess.h"
#include "dlss.h"
#endif
static upscale::Extent renderSize{},outputSize{};
#include "temporal.h"
static constexpr DXGI_FORMAT rgba=DXGI_FORMAT_R8G8B8A8_UNORM, depthFormat=DXGI_FORMAT_D24_UNORM_S8_UINT;
static U sceneDraws,sceneTriangles;
static bool historyReset=true;
static void checked(HRESULT hr,int line){
    if(FAILED(hr))fail("D3D12 failure %08x at line %d",U(hr),line);
}
#define DX(e) checked(e,__LINE__)
struct Arena {
    ComPtr<ID3D12CommandAllocator> commands;
    Resource staging;
    Q done=0;
    U cursor=0;
    B* mapping=nullptr;
    vector<Resource> retired;
    vector<U> ids;
};
struct Pipeline {
    bool packedCity=false;
    U aux=0; // 0 color, 1 motion, 2 preserve motion, 3 HUD opacity
    U type=3,src=1,dst=0,mask=15,cull=1,front=1,depth=0,write=1;
    U stencil=0,readMask=255,writeMask=255,op0=0x1e00,op1=0x1e00,op2=0x1e00;
    int bias=0;
    float slope=0;
    auto operator<=>(const Pipeline&) const=default;
};
static D3D12_BLEND blendMode(U value,bool alpha){
    static D3D12_BLEND modes[]={D3D12_BLEND_SRC_COLOR,D3D12_BLEND_INV_SRC_COLOR,D3D12_BLEND_SRC_ALPHA,
        D3D12_BLEND_INV_SRC_ALPHA,D3D12_BLEND_DEST_ALPHA,D3D12_BLEND_INV_DEST_ALPHA,
        D3D12_BLEND_DEST_COLOR,D3D12_BLEND_INV_DEST_COLOR,D3D12_BLEND_SRC_ALPHA_SAT};
    if(value==0)return D3D12_BLEND_ZERO;
    if(alpha && (value==0x300||value==0x301))value+=2;
    if(alpha && (value==0x306||value==0x307))value-=2;
    if(value>=0x300 && value<=0x308)return modes[value-0x300];
    return D3D12_BLEND_ONE;
}
static D3D12_STENCIL_OP stencilOp(U v){
    switch(v){
    case 0:return D3D12_STENCIL_OP_ZERO;
    case 0x1e01:return D3D12_STENCIL_OP_REPLACE;
    case 0x1e02:return D3D12_STENCIL_OP_INCR_SAT;
    case 0x1e03:return D3D12_STENCIL_OP_DECR_SAT;
    case 0x150a:return D3D12_STENCIL_OP_INVERT;
    case 0x8507:return D3D12_STENCIL_OP_INCR;
    case 0x8508:return D3D12_STENCIL_OP_DECR;
    default:return D3D12_STENCIL_OP_KEEP;
    }
}
struct Renderer {
    static constexpr U buffers=2,uploadBytes=64u<<20;
    // ES sampler bits 0..2 select min/mag/mip filters. Anisotropic samplers
    // only need bits 3..5 (U/V address modes and permission to use mips).
    static constexpr U esSamplerCount=64,afVariants=esSamplerCount>>3;
    static constexpr U samplerCount=esSamplerCount+afVariants*(WorldSettings::anisotropyLevels.size()-1);
    static constexpr U samplerIndex(U bits,U afIndex){
        return afIndex?esSamplerCount+(afIndex-1)*afVariants+(bits>>3):bits;
    }
    ComPtr<ID3D12Device> dev;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<IDXGISwapChain3> swapchain;
    ComPtr<IDXGIFactory6> factory;
    HWND hwnd{};
    UINT swapFlags=0;
    ComPtr<ID3D12Fence> fence;
    HANDLE fenceEvent{};
    Q serial=0;
    Q presentOk=0,occluded=0;
    HANDLE frameTimer=nullptr;
    double presentStart=0, presentEnd=0;
    void pace(){
        pacedWait=0;
        if(!fpsCap)return;
        double start=now(),timeLeft=deadline-start;
        constexpr double guard=.0035;
        if(timeLeft>guard+.0005){
            LARGE_INTEGER due{};
            due.QuadPart=-LONGLONG((timeLeft-guard)*1.e7);
            if(frameTimer && SetWaitableTimer(frameTimer,&due,0,nullptr,nullptr,FALSE))
                WaitForSingleObject(frameTimer,INFINITE);
            else Sleep(DWORD((timeLeft-guard)*1000));
        }
        while(now()<deadline)YieldProcessor();
        double t=now();pacedWait=t-start;
        if(t>deadline+.008)deadline=t;
        deadline+=1.0/fpsCap;
    }
    ComPtr<ID3D12QueryHeap> queries;
    Resource stampBuffer;
    UINT64 frequency=0;
    U stampCapacity=0;
    Arena pool[buffers],*arena=nullptr;
    Resource back[buffers],scene,depth;
    Resource fullScene,hudDepth,motion,depthCopy,resolved,hudless,uiAlpha;
    static constexpr U fullRT=2*buffers+3,motionRT=fullRT+1,depthRT=fullRT+2,uiRT=fullRT+3;
    U depthId=0,sceneId=0,dsvStep=0;
    ComPtr<ID3D12PipelineState> depthPass,restorePass;
    ComPtr<ID3DBlob> motionPS,hudPS;
    ComPtr<ID3D12DescriptorHeap> rtv,dsv,srv,samplers;
    U rtvStep=0,srvStep=0,sampStep=0,backId=0;
    ComPtr<ID3D12RootSignature> signature;
    ComPtr<ID3DBlob> vs,ps;
    map<Pipeline,ComPtr<ID3D12PipelineState>> states;
    vector<U> freeIds;
    U nextId=1;
    bool hud=false;
    double lastTime=0;
    upscale::Native native;
#ifdef WCH_WITH_SDK
    upscale::FidelityFX amd;
    upscale::Streamline nv;
    upscale::Xe xe;
#endif
    upscale::Provider* up=&native;
    TemporalHistory history;
    pcOptions::Advanced settings{};
    upscale::Extent internal{};
    upscale::Frame inputs{};
    bool temporal=false,interpolate=false,needsRefresh=false;
    U evaluated=0,prepared=0;
    float mipBias=0;
    bool tagUI()const{return temporal && settings.generation==1;}
    bool useFullScene()const{return !temporal && fullScene;}
    bool useHudDepth()const{return hudDepth && (hud || useFullScene());}
    D3D12_CPU_DESCRIPTOR_HANDLE colorHandle(U index)const{
        auto h=rtv->GetCPUDescriptorHandleForHeapStart();h.ptr+=rtvStep*index;return h;
    }
    void clearMotion(const D3D12_RECT* rect){
        constexpr float zero[4]{};
        list->ClearRenderTargetView(colorHandle(motionRT),zero,rect?1:0,rect);
    }
    void configure(upscale::Extent size);
    bool createChain(const upscale::Config& c);
    void teardown();
    void createTemporalTargets(D3D12_RESOURCE_DESC rt,D3D12_DEPTH_STENCIL_VIEW_DESC dv,D3D12_CLEAR_VALUE cv);
    void fullscreenPass(ID3D12PipelineState* state,U input,D3D12_CPU_DESCRIPTOR_HANDLE dest,upscale::Extent size);
    void composeTemporal(bool beforeHud);
    void prepareGeneration();
    void disableGeneration();
    void reject(bool fg);
    struct {
        bool enabled=false;
        U frames=0;
        Resource edges,weights,area,search;
        U edgeId=0,weightId=0,colorId=0,linearId=0;
        D3D12_CPU_DESCRIPTOR_HANDLE edgeRT,weightRT,outputRT[buffers];
        D3D12_GPU_DESCRIPTOR_HANDLE color,linearColor,edgeView,weightView,areaView,searchView;
        ComPtr<ID3D12RootSignature> signature;
        ComPtr<ID3D12PipelineState> detect,calculate,blend;
    } smaa;
    void setupSmaa();
    void createSmaaTargets();
    void applySmaa();
    D3D12_CPU_DESCRIPTOR_HANDLE target() const {
        return colorHandle(hud?backId:useFullScene()?fullRT:buffers);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE depthView() const{
        auto h=dsv->GetCPUDescriptorHandleForHeapStart();if(useHudDepth())h.ptr+=dsvStep;return h;
    }
    Resource resource(D3D12_RESOURCE_DESC desc,D3D12_RESOURCE_STATES initial,D3D12_HEAP_TYPE heap=D3D12_HEAP_TYPE_DEFAULT,D3D12_CLEAR_VALUE* cv=nullptr){
        Resource p;
        D3D12_HEAP_PROPERTIES hp{};hp.Type=heap;hp.CreationNodeMask=hp.VisibleNodeMask=1;
        DX(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&desc,initial,cv,IID_PPV_ARGS(&p)));
        return p;
    }
    Resource buffer(U bytes,bool readback=false){
        D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_BUFFER,0,bytes,1,1,1,DXGI_FORMAT_UNKNOWN,{1,0},D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
        return resource(d,readback?D3D12_RESOURCE_STATE_COPY_DEST:D3D12_RESOURCE_STATE_GENERIC_READ,readback?D3D12_HEAP_TYPE_READBACK:D3D12_HEAP_TYPE_UPLOAD);
    }
    void barrier(ID3D12Resource* p,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to){
        auto b=upscale::transition(p,from,to);list->ResourceBarrier(1,&b);
    }
    void createDescriptors(){
        auto make=[&](auto& heap,D3D12_DESCRIPTOR_HEAP_TYPE type,U n,bool visible){
            D3D12_DESCRIPTOR_HEAP_DESC d{type,n,visible?D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE:D3D12_DESCRIPTOR_HEAP_FLAG_NONE};
            DX(dev->CreateDescriptorHeap(&d,IID_PPV_ARGS(&heap)));return dev->GetDescriptorHandleIncrementSize(type);
        };
        rtvStep=make(rtv,D3D12_DESCRIPTOR_HEAP_TYPE_RTV,uiRT+1,false);
        dsvStep=make(dsv,D3D12_DESCRIPTOR_HEAP_TYPE_DSV,2,false);
        srvStep=make(srv,D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,8192,true);
        sampStep=make(samplers,D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER,samplerCount,true);
        D3D12_SHADER_RESOURCE_VIEW_DESC view{};view.Format=rgba;view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Texture2D.MipLevels=1;view.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        dev->CreateShaderResourceView(nullptr,&view,srv->GetCPUDescriptorHandleForHeapStart());
        // All presets are immutable so a live change never overwrites an in-flight descriptor.
        auto makeSampler=[&](U i,U afIndex){
            D3D12_SAMPLER_DESC s{};
            s.Filter=afIndex?D3D12_FILTER_ANISOTROPIC:D3D12_FILTER(((i&1)?16:0)|((i&2)?4:0)|((i&4)?1:0));
            s.AddressU=(i&8)?D3D12_TEXTURE_ADDRESS_MODE_CLAMP:D3D12_TEXTURE_ADDRESS_MODE_WRAP;
            s.AddressV=(i&16)?D3D12_TEXTURE_ADDRESS_MODE_CLAMP:D3D12_TEXTURE_ADDRESS_MODE_WRAP;
            s.AddressW=D3D12_TEXTURE_ADDRESS_MODE_WRAP;
            s.ComparisonFunc=D3D12_COMPARISON_FUNC_NEVER;
            s.MaxAnisotropy=WorldSettings::anisotropyLevels[afIndex];
            s.MaxLOD=(i&32)?D3D12_FLOAT32_MAX:0;
            auto h=samplers->GetCPUDescriptorHandleForHeapStart();
            h.ptr+=samplerIndex(i,afIndex)*sampStep;
            dev->CreateSampler(&s,h);
        };
        for(U i=0;i<esSamplerCount;i++)makeSampler(i,0);
        for(U af=1;af<WorldSettings::anisotropyLevels.size();af++)
            for(U variant=0;variant<afVariants;variant++)makeSampler(variant<<3,af);
    }
    void createShaders(){
        D3D12_ROOT_PARAMETER p[5]{};D3D12_DESCRIPTOR_RANGE ranges[4]{};
        p[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
        for(U i=0;i<4;i++){
            ranges[i]={i<2?D3D12_DESCRIPTOR_RANGE_TYPE_SRV:D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER,1,i%2,0,0};
            p[i+1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
            p[i+1].DescriptorTable={1,&ranges[i]};p[i+1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        }
        D3D12_ROOT_SIGNATURE_DESC rd{5,p,0,nullptr,D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
        ComPtr<ID3DBlob> data,err;
        DX(D3D12SerializeRootSignature(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&data,&err));
        DX(dev->CreateRootSignature(0,data->GetBufferPointer(),data->GetBufferSize(),IID_PPV_ARGS(&signature)));
        auto compile=[&](auto& blob,const char* name,const char* stage){
            auto hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,name,stage,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&err);
            if(err)report("HLSL %s",(char*)err->GetBufferPointer());DX(hr);
        };
        compile(vs,"vsMain","vs_5_1");compile(ps,"psMain","ps_5_1");
        compile(motionPS,"psMotion","ps_5_1");compile(hudPS,"psHud","ps_5_1");
        ComPtr<ID3DBlob> fullVS;
        compile(fullVS,"vsFull","vs_5_1");
        auto pass=[&](const char* name,DXGI_FORMAT format,auto& dest){
            ComPtr<ID3DBlob> pixel;compile(pixel,name,"ps_5_1");
            D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
            d.pRootSignature=signature.Get();d.SampleMask=~0u;d.SampleDesc.Count=1;
            d.VS={fullVS->GetBufferPointer(),fullVS->GetBufferSize()};
            d.PS={pixel->GetBufferPointer(),pixel->GetBufferSize()};
            d.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            d.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;d.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
            d.RasterizerState.DepthClipEnable=TRUE;
            d.NumRenderTargets=1;d.RTVFormats[0]=format;d.BlendState.RenderTarget[0].RenderTargetWriteMask=15;
            DX(dev->CreateGraphicsPipelineState(&d,IID_PPV_ARGS(&dest)));
        };
        pass("psDepth",DXGI_FORMAT_R32_FLOAT,depthPass);pass("psFallback",rgba,restorePass);
    }
    ComPtr<ID3D12InfoQueue> debugQueue;
    void checkDebug(){
        if(!debugQueue)return;
        auto n=debugQueue->GetNumStoredMessagesAllowedByRetrievalFilter();
        for(UINT64 i=0;i<n;i++){
            SIZE_T bytes=0;debugQueue->GetMessage(i,nullptr,&bytes);
            vector<B> storage(bytes);
            auto msg=reinterpret_cast<D3D12_MESSAGE*>(storage.data());
            if(SUCCEEDED(debugQueue->GetMessage(i,msg,&bytes)) && msg->Severity<=D3D12_MESSAGE_SEVERITY_WARNING){
                report("D3D debug severity=%u id=%u %s",U(msg->Severity),U(msg->ID),msg->pDescription);
                if(msg->Severity<=D3D12_MESSAGE_SEVERITY_ERROR)++gpuErrors;
            }
        }
        debugQueue->ClearStoredMessages();
    }
    void init(HWND window,U frames,bool debug,void (*pollWindow)()){
        if(debug){
            ComPtr<ID3D12Debug> layer;
            DX(D3D12GetDebugInterface(IID_PPV_ARGS(&layer)));layer->EnableDebugLayer();
        }
        renderSize=outputSize={pcOptions::width,pcOptions::height()};
        smaa.enabled=pcOptions::smaa && up->backend()==upscale::Backend::Native;
        stampCapacity=min(frames,1000000u);
        hwnd=window;DX(CreateDXGIFactory2(0,IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> adapter;
        DX(factory->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&adapter)));
        DXGI_ADAPTER_DESC1 adapterDesc;adapter->GetDesc1(&adapterDesc);
        DX(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)));
        if(debug)DX(dev.As(&debugQueue));
#ifdef WCH_WITH_SDK
        double probeTime=now();
        nv.probe(dev.Get(),adapterDesc,window!=nullptr,pollWindow);
        if(verbose)report("Streamline probe %.2f ms",1000*(now()-probeTime));
        probeTime=now();
        amd.probe(dev.Get(),adapterDesc,window!=nullptr);
        xe.probe(dev.Get(),adapterDesc,window!=nullptr);
        if(verbose)report("FSR/XeSS probe %.2f ms",1000*(now()-probeTime));
#endif
        auto& caps=pcOptions::caps;
        report("SDK support SR DLSS=%d FSR3=%d XeSS=%d FG max DLSS=%u FSR3=%u XeSS=%u",
            caps.sr[1],caps.sr[2],caps.sr[3],caps.maxFactor[1],caps.maxFactor[2],caps.maxFactor[3]);
        pcOptions::validate();
        report("D3D12 adapter=%ls render=%ux%u output=%ux%u samples=1",adapterDesc.Description,renderSize.width,renderSize.height,outputSize.width,outputSize.height);
        report("D3D12 scene AF=%ux (1x=off)",worldSettings.anisotropy());
        D3D12_COMMAND_QUEUE_DESC qd{};
#ifdef WCH_WITH_SDK
        if(!nv.createQueue(dev.Get(),qd,queue)){
            caps.maxFactor[1]=0;pcOptions::validate();
        }
#endif
        if(!queue)DX(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&queue)));
        DX(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
        if(stampCapacity){
            DX(queue->GetTimestampFrequency(&frequency));
            D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,stampCapacity*2,0};
            DX(dev->CreateQueryHeap(&q,IID_PPV_ARGS(&queries)));
            stampBuffer=buffer(stampCapacity*16,true);
        }
        frameTimer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
        fenceEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(window){
            BOOL tearing=FALSE;
            if(SUCCEEDED(factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&tearing,sizeof tearing)) && tearing)
                swapFlags=DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
        }
        createDescriptors();createShaders();
        for(auto& a:pool){
            DX(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&a.commands)));
            a.staging=buffer(uploadBytes);DX(a.staging->Map(0,nullptr,(void**)&a.mapping));
        }
        DX(dev->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,pool[0].commands.Get(),nullptr,IID_PPV_ARGS(&list)));
        DX(list->Close());
        configure(outputSize);
        report("SMAA 1x %s",smaa.enabled?"enabled (High, luma)":"disabled");
    }
    void createTargets(){
        // Keep sRGB-compatible storage even when starting with AA disabled.
        constexpr auto storage=DXGI_FORMAT_R8G8B8A8_TYPELESS;
        D3D12_RESOURCE_DESC rt{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,outputSize.width,outputSize.height,1,1,storage,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
        D3D12_RENDER_TARGET_VIEW_DESC colorView{rgba,D3D12_RTV_DIMENSION_TEXTURE2D};
        auto dest=rtv->GetCPUDescriptorHandleForHeapStart();
        for(U i=0;i<buffers;i++){
            if(swapchain)DX(swapchain->GetBuffer(i,IID_PPV_ARGS(&back[i])));
            else back[i]=resource(rt,D3D12_RESOURCE_STATE_COMMON);
            dev->CreateRenderTargetView(back[i].Get(),&colorView,dest);dest.ptr+=rtvStep;
        }
        rt.Width=internal.width;rt.Height=internal.height;
        if(settings.superResolution)rt.Format=rgba;
        // The engine clears its scene to opaque black, including the menu.
        D3D12_CLEAR_VALUE sceneClear{};sceneClear.Format=rgba;sceneClear.Color[3]=1.f;
        scene=resource(rt,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_HEAP_TYPE_DEFAULT,&sceneClear);
        dev->CreateRenderTargetView(scene.Get(),&colorView,dest);
        rt.Format=DXGI_FORMAT_R24G8_TYPELESS;rt.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
        D3D12_CLEAR_VALUE cv{};cv.Format=depthFormat;cv.DepthStencil.Depth=1;
        depth=resource(rt,D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_HEAP_TYPE_DEFAULT,&cv);
        D3D12_DEPTH_STENCIL_VIEW_DESC dv{depthFormat,D3D12_DSV_DIMENSION_TEXTURE2D};
        dev->CreateDepthStencilView(depth.Get(),&dv,dsv->GetCPUDescriptorHandleForHeapStart());
        if(settings.superResolution || settings.generation)createTemporalTargets(rt,dv,cv);
    }
    void wait(Q value){
        if(fence->GetCompletedValue()<value){
            DX(fence->SetEventOnCompletion(value,fenceEvent));
            if(WaitForSingleObject(fenceEvent,15000)!=WAIT_OBJECT_0)fail("GPU fence timed out");
        }
        if(fence->GetCompletedValue()==~Q(0))DX(dev->GetDeviceRemovedReason());
    }
    void bind(){
        ID3D12DescriptorHeap* heaps[]={srv.Get(),samplers.Get()};
        list->SetDescriptorHeaps(2,heaps);list->SetGraphicsRootSignature(signature.Get());
        auto z=depthView();
        D3D12_CPU_DESCRIPTOR_HANDLE targets[]={target(),colorHandle(hud?uiRT:motionRT)};
        list->OMSetRenderTargets(temporal && (!hud || tagUI())?2:1,targets,FALSE,&z);
    }
    void begin(bool playing=false){
        checkDebug();
        const upscale::Extent size{pcOptions::width,pcOptions::height()};
        if(size!=outputSize || settings!=pcOptions::advanced)configure(size);
        if(needsRefresh && ram){
            auto panel=pcOptions::widget(pcOptions::menuManager,8);
            if(panel && ram[panel+0x10])pcOptions::refresh(panel);
            needsRefresh=false;
        }
        temporal=playing && (settings.superResolution || settings.generation);
        renderSize=temporal?internal:outputSize;
        if(!temporal)historyReset=true;
        else history.begin(historyReset || now()-lastTime>.2,settings.superResolution!=0);
        interpolate=false;
#ifdef WCH_WITH_SDK
        nv.begin(U(serial+1));xe.begin(U(serial+1));
#endif
        smaa.enabled=pcOptions::smaa && up->backend()==upscale::Backend::Native;
        backId=swapchain?swapchain->GetCurrentBackBufferIndex():frame%buffers;
        arena=&pool[backId];wait(arena->done);
        for(auto i:arena->ids)freeIds.push_back(i);
        arena->ids.clear();arena->retired.clear();arena->cursor=0;
        DX(arena->commands->Reset());DX(list->Reset(arena->commands.Get(),nullptr));
        if(smaa.enabled && !introActive){
            if(!smaa.signature)setupSmaa();
            if(!smaa.edges)createSmaaTargets();
        }
        if(!introActive && frame<stampCapacity)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2*frame);
        barrier(back[backId].Get(),D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);
        if(temporal){
            barrier(motion.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
            clearMotion(nullptr);
            if(tagUI()){
                barrier(uiAlpha.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
                const float clear[4]{};list->ClearRenderTargetView(colorHandle(uiRT),clear,0,nullptr);
            }
        }
        hud=false;bind();
        draws=triangles=sceneDraws=sceneTriangles=0;
    }
    void compose(bool beforeHud){
        if(hud)return;
        sceneDraws=draws;sceneTriangles=triangles;
        if(temporal)composeTemporal(beforeHud);
        else if(smaa.enabled && beforeHud && sceneDraws)applySmaa();
        else native.evaluate({list.Get(),useFullScene()?fullScene.Get():scene.Get(),depth.Get(),back[backId].Get()});
        hud=true;
        if(temporal && hudDepth)list->ClearDepthStencilView(depthView(),D3D12_CLEAR_FLAG_DEPTH|D3D12_CLEAR_FLAG_STENCIL,1,0,0,nullptr);
        bind();
    }
    void finish(const char* capture){
        compose(false);
#ifdef WCH_WITH_SDK
        prepareGeneration();
#endif
        Resource readback;
        auto* image=back[backId].Get();
        if(capture){
            U pitch=outputSize.width*4;
            readback=buffer(pitch*outputSize.height,true);
            barrier(image,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
            D3D12_TEXTURE_COPY_LOCATION from{image,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX},to{readback.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            to.PlacedFootprint.Footprint={rgba,outputSize.width,outputSize.height,1,pitch};
            list->CopyTextureRegion(&to,0,0,0,&from,nullptr);
            barrier(image,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_PRESENT);
        }else barrier(image,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);
        if(!introActive && frame<stampCapacity){
            list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2*frame+1);
            list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2*frame,2,stampBuffer.Get(),16ull*frame);
        }
        DX(list->Close());ID3D12CommandList* submit[]={list.Get()};
#ifdef WCH_WITH_SDK
        nv.mark(sl::PCLMarker::eSimulationEnd);xe.mark(U(serial+1),XELL_SIMULATION_END);
        nv.mark(sl::PCLMarker::eRenderSubmitStart);xe.mark(U(serial+1),XELL_RENDERSUBMIT_START);
#endif
        queue->ExecuteCommandLists(1,submit);
#ifdef WCH_WITH_SDK
        nv.mark(sl::PCLMarker::eRenderSubmitEnd);xe.mark(U(serial+1),XELL_RENDERSUBMIT_END);
#endif
        pace();
        presentStart=now();
        if(swapchain){
            const bool sync=pcOptions::syncEnabled();
#ifdef WCH_WITH_SDK
            nv.mark(sl::PCLMarker::ePresentStart);xe.mark(U(serial+1),XELL_PRESENT_START);
#endif
            auto status=swapchain->Present(sync?1:0,!sync && swapFlags?DXGI_PRESENT_ALLOW_TEARING:0);DX(status);
#ifdef WCH_WITH_SDK
            nv.mark(sl::PCLMarker::ePresentEnd);xe.mark(U(serial+1),XELL_PRESENT_END);
            if(!nv.afterPresent() || !xe.afterPresent())reject(true);
#endif
            if(status==S_OK)++presentOk;
            if(status==DXGI_STATUS_OCCLUDED)++occluded;
        }
        presentEnd=now();
        DX(queue->Signal(fence.Get(),++serial));arena->done=serial;
        if(capture){
            wait(serial);
            B* pixels;DX(readback->Map(0,nullptr,(void**)&pixels));
            FILE* fp=_wfopen((gameRoot/capture).c_str(),L"wb");if(!fp)fail("Cannot create %s",capture);
            U bytes=outputSize.width*outputSize.height*4;
            BITMAPFILEHEADER bf{0x4d42,bytes+54,0,0,54};BITMAPINFOHEADER bi{40,LONG(outputSize.width),-LONG(outputSize.height),1,32};
            fwrite(&bf,1,14,fp);fwrite(&bi,1,40,fp);
            vector<B> bmp(pixels,pixels+bytes);
            for(U i=0;i<bytes;i+=4)swap(bmp[i],bmp[i+2]);
            fwrite(bmp.data(),1,bytes,fp);fclose(fp);readback->Unmap(0,nullptr);
        }
    }
    B* upload(U n,U align,Q* gpu=nullptr,ID3D12Resource** source=nullptr,U* offset=nullptr){
        U pos=(arena->cursor+align-1)&~(align-1);
        if(n>uploadBytes || pos>uploadBytes-n){
            if(!source)fail("Exceeded geometry upload space");
            arena->retired.push_back(buffer(n));
            *source=arena->retired.back().Get();*offset=0;
            B* extra;DX((*source)->Map(0,nullptr,(void**)&extra));return extra;
        }
        if(gpu)*gpu=arena->staging->GetGPUVirtualAddress()+pos;
        if(source)*source=arena->staging.Get();
        if(offset)*offset=pos;
        arena->cursor=pos+n;return arena->mapping+pos;
    }
    U view(ID3D12Resource* texture,DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN,U index=0,
           U mapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING){
        if(!index){
            if(freeIds.empty())index=nextId++;
            else{index=freeIds.back();freeIds.pop_back();}
        }
        if(index>=8192)fail("Exceeded SRV heap");
        auto h=srv->GetCPUDescriptorHandleForHeapStart();h.ptr+=index*srvStep;
        D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
        desc.Format=format;desc.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        desc.Shader4ComponentMapping=mapping;
        desc.Texture2D.MipLevels=UINT(-1);
        dev->CreateShaderResourceView(texture,format==DXGI_FORMAT_UNKNOWN?nullptr:&desc,h);return index;
    }
    D3D12_GPU_DESCRIPTOR_HANDLE textureHandle(U id) const {
        auto h=srv->GetGPUDescriptorHandleForHeapStart();h.ptr+=id*srvStep;
        return h;
    }
    void useTexture(U unit,U id,U sampler,U afIndex=0){
        list->SetGraphicsRootDescriptorTable(1+unit,textureHandle(id));
        auto h=samplers->GetGPUDescriptorHandleForHeapStart();h.ptr+=samplerIndex(sampler,afIndex)*sampStep;
        list->SetGraphicsRootDescriptorTable(3+unit,h);
    }
    ID3D12PipelineState* pipeline(const Pipeline& p){
        auto& cached=states[p];if(cached)return cached.Get();
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature=signature.Get();
        d.VS={vs->GetBufferPointer(),vs->GetBufferSize()};d.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
        if(p.aux){
            auto& pixel=p.aux==3?hudPS:motionPS;
            d.PS={pixel->GetBufferPointer(),pixel->GetBufferSize()};
        }
        D3D12_INPUT_ELEMENT_DESC layout[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0},
            {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,12},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,16},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,28},
            {"TEXCOORD",1,DXGI_FORMAT_R32G32_FLOAT,0,36}};
        if(p.packedCity){
            // The city stream has a padded byte normal before its color.
            // This layout is used only without lighting or a second texture.
            layout[1].AlignedByteOffset=16;
            layout[2].Format=DXGI_FORMAT_R8G8B8A8_SNORM;
            layout[2].AlignedByteOffset=12;
            layout[3].AlignedByteOffset=layout[4].AlignedByteOffset=20;
        }
        d.InputLayout={layout,5};
        d.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE(p.type);
        d.SampleMask=~0u;d.NumRenderTargets=1;d.SampleDesc.Count=1;d.RTVFormats[0]=rgba;d.DSVFormat=depthFormat;
        auto& r=d.RasterizerState;
        r.FillMode=D3D12_FILL_MODE_SOLID;r.CullMode=D3D12_CULL_MODE(p.cull);r.FrontCounterClockwise=p.front;r.DepthClipEnable=TRUE;
        r.DepthBias=p.bias;r.SlopeScaledDepthBias=p.slope;
        auto& z=d.DepthStencilState;
        z.DepthEnable=p.depth!=0;z.DepthWriteMask=D3D12_DEPTH_WRITE_MASK(p.write);z.DepthFunc=D3D12_COMPARISON_FUNC(1+(p.depth&7));
        z.StencilEnable=p.stencil!=0;z.StencilReadMask=B(p.readMask);z.StencilWriteMask=B(p.writeMask);
        z.FrontFace=z.BackFace={stencilOp(p.op0),stencilOp(p.op1),stencilOp(p.op2),D3D12_COMPARISON_FUNC(1+(p.stencil&7))};
        auto& blend=d.BlendState.RenderTarget[0];
        blend.BlendEnable=(p.src!=1||p.dst!=0);blend.RenderTargetWriteMask=B(p.mask);
        blend.SrcBlend=blendMode(p.src,false);blend.DestBlend=blendMode(p.dst,false);blend.BlendOp=D3D12_BLEND_OP_ADD;
        blend.SrcBlendAlpha=blendMode(p.src,true);blend.DestBlendAlpha=blendMode(p.dst,true);blend.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        if(p.aux){
            d.NumRenderTargets=2;d.RTVFormats[1]=p.aux==3?DXGI_FORMAT_R8_UNORM:DXGI_FORMAT_R16G16_FLOAT;
            d.BlendState.IndependentBlendEnable=TRUE;
            auto& aux=d.BlendState.RenderTarget[1];
            aux.RenderTargetWriteMask=p.aux==2?0:(p.aux==3?(p.mask&7?1:0):3);
            aux.BlendEnable=p.aux==3;
            aux.BlendOp=aux.BlendOpAlpha=D3D12_BLEND_OP_ADD;
            aux.SrcBlend=aux.SrcBlendAlpha=D3D12_BLEND_ONE;
            aux.DestBlend=aux.DestBlendAlpha=D3D12_BLEND_INV_SRC_ALPHA;
        }
        DX(dev->CreateGraphicsPipelineState(&d,IID_PPV_ARGS(&cached)));return cached.Get();
    }
    void shutdown(const string& tag){
        wait(serial);
        if(stampBuffer){
            UINT64* stamps;
            DX(stampBuffer->Map(0,nullptr,(void**)&stamps));
            ofstream stats(gameRoot/(tag+"-gpu.csv"));
            stats<<"frame,gpu_ms\n";
            for(U i=0;i<min(frame,stampCapacity);i++)stats<<i<<","<<(stamps[i*2+1]-stamps[i*2])*1000./frequency<<"\n";
            stampBuffer->Unmap(0,nullptr);
        }
        report("SMAA 1x applied frames=%u",smaa.frames);
        report("DXGI S_OK=%llu occluded=%llu",presentOk,occluded);
        teardown();
#ifdef WCH_WITH_SDK
        report("Temporal SR frames=%u FG prepared=%u generated DLSS=%u FSR3=%u XeSS=%u",
            evaluated,prepared,nv.generated,amd.generated.load(),xe.generated);
        nv.close();
#endif
        checkDebug();CloseHandle(fenceEvent);if(frameTimer)CloseHandle(frameTimer);
    }
};
#include "smaa.h"
#include "presentation.h"
static Renderer dx;
static void endScene(){dx.compose(true);}
