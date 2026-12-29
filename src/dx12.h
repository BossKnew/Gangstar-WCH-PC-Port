#pragma once
#include "core.h"
#include <dxgi1_6.h>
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
#include "xess.h"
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
    bool diffuse=false; // Additional unreflected colour and SSGI weight.
    bool receiver=false; // Material response to direct sunlight.
    U surface=0; // fixed function, vehicle, transparent water, terrain water
    U aux=0; // 0 color, 1 motion, 2 preserve motion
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
    ComPtr<IDXGIAdapter3> memoryStats;
    Q peakLocal=0;
    // Queries 11..13 are resolved only for a complete sun pass.
    static constexpr U stampsPerFrame=14;
    vector<B> effectSamples;
    void stamp(U slot){
        if(frame<stampCapacity)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,stampsPerFrame*frame+slot);
    }
    Arena pool[buffers],*arena=nullptr;
    Resource back[buffers],scene,depth;
    Resource fullScene,hudDepth,motion,depthCopy,resolved;
    static constexpr U fullRT=2*buffers+3,motionRT=fullRT+1,depthRT=fullRT+2;
    static constexpr U fxRT=depthRT+1;
    static constexpr U diffuseRT=fxRT+7,guideRT=diffuseRT+1,bounceRT=guideRT+1,filteredRT=bounceRT+1;
    static constexpr U receiverRT=filteredRT+1,visibilityRT=receiverRT+1;
    static constexpr auto receiverFormat=DXGI_FORMAT_R8G8_UNORM;
    // Single-texture triangle lists can reuse this frame's uploaded geometry.
    struct SceneDraw {
        Pipeline pipeline;
        D3D12_VERTEX_BUFFER_VIEW vertices;
        D3D12_INDEX_BUFFER_VIEW indices;
        D3D12_VIEWPORT viewport;
        D3D12_RECT rect;
        Q constants;
        U count,texture,sampler;
        int base;
        U af=0;
    };
    vector<SceneDraw> cutoutEdges;
    struct {
        bool ao=false,reflection=false,gi=false,prepared=false,tried=false;
        bool runGI=false,inspectLinearGI=false;
        vector<SceneDraw> terrain;
        Q constants=0;
        U sky=0,visualize=0;
        Resource linear,raw,filtered,color;
        Resource diffuse,guide,bounce,indirect;
        Resource receiver,visibility;
        U receiverId=0,visibilityId=0;
        U diffuseId=0,guideId=0,bounceId=0,indirectId=0;
        upscale::Extent half{};
        ComPtr<ID3D12PipelineState> normals,gather,gatherSun,filterGI,addGI,inspectGI;
        U linearId=0,mipId[5]{},rawId=0,filteredId=0,colorId=0;
        ComPtr<ID3D12PipelineState> unpack,reduce,integrate,denoise,multiply,inspect;
        U frames=0,carDraws=0,waterDraws=0,coastDraws=0,invalid=0;
    } fx;
    struct {
        static constexpr U size=2048,levels=3;
        U mode=0,id=0,eye=0,peakUpload=0,peakFrame=0;
        bool staticOnly=false,disabledForTest=false;
        DirectX::XMFLOAT4X4 inverseView{};
        Q constants=0;
        Resource depth,city;
        ComPtr<ID3D12PipelineState> opaque,cutout,actor,apply,applyAO,visibility,test,showDepth,showMask,showSplits;
        shadowScene::Grid grid{};
        vector<shadowScene::Source> sources;
        struct Range {U texture,first,count;float x0,y0,x1,y1;};
        vector<Range> ranges;
        vector<shadowScene::Corner> solid,crowns;
        // Frame-local ES allocations. The vertex stream is immutable even
        // when another character reuses the guest's skinning scratch space.
        struct Actor {
            D3D12_VERTEX_BUFFER_VIEW vertices;
            D3D12_INDEX_BUFFER_VIEW indices;
            Q model;
            U count;
            int base;
            bool person;
            U bodyStream,bodyIndices;
        };
        vector<Actor> actors;
        struct Stats {
            double cpu;
            U palms,people,cars,extraBodies,actorBytes,upload;
            bool rebuild;
            int cellX[levels],cellY[levels];
            float glow[3];
            U cityVertices[levels];
        };
        vector<Stats> samples;
    } sun;
    void setupSun();
    void releaseSun();
    bool cacheSunCity(const shadowScene::Grid& grid,DirectX::FXMMATRIX basis);
    void drawSun();
    void applySun(bool inspect);
    void resetEffects();
    void beginEffects();
    bool captureEffects(const float* projection,float minZ,float maxZ);
    void prepareEffects();
    bool writingMaterials()const{return fx.constants && !fx.prepared && !hud && !useFullScene();}
    void bindReflection();
    void drawCoast();
    U depthId=0,sceneId=0,dsvStep=0;
    ComPtr<ID3D12PipelineState> depthPass,restorePass;
    ComPtr<ID3D12DescriptorHeap> rtv,dsv,srv,samplers;
    U rtvStep=0,srvStep=0,sampStep=0,backId=0;
    ComPtr<ID3D12RootSignature> signature;
    map<Pipeline,ComPtr<ID3D12PipelineState>> states;
    vector<U> freeIds;
    U nextId=1;
    bool hud=false;
    double lastTime=0;
    upscale::Native native;
#ifdef WCH_WITH_SDK
    upscale::Xe xe;
#endif
    upscale::Provider* up=&native;
    TemporalHistory history;
    pcOptions::XeMode xeMode=pcOptions::Native;
    upscale::Extent internal{};
    bool temporal=false,needsRefresh=false;
    U evaluated=0;
    float mipBias=0;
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
    void createChain();
    void teardown();
    void createTemporalTargets(D3D12_RESOURCE_DESC rt,D3D12_DEPTH_STENCIL_VIEW_DESC dv,D3D12_CLEAR_VALUE cv);
    void fullscreenPass(ID3D12PipelineState* state,U input,D3D12_CPU_DESCRIPTOR_HANDLE dest,upscale::Extent size);
    void composeTemporal(bool beforeHud);
    void rejectUpscaler();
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
        rtvStep=make(rtv,D3D12_DESCRIPTOR_HEAP_TYPE_RTV,visibilityRT+1,false);
        dsvStep=make(dsv,D3D12_DESCRIPTOR_HEAP_TYPE_DSV,3,false);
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
        D3D12_ROOT_PARAMETER p[9]{};D3D12_DESCRIPTOR_RANGE ranges[7]{};
        p[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
        for(U i=0;i<4;i++){
            ranges[i]={i<2?D3D12_DESCRIPTOR_RANGE_TYPE_SRV:D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER,1,i%2,0,0};
            p[i+1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
            p[i+1].DescriptorTable={1,&ranges[i]};p[i+1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        }
        // Additional SRVs for linear depth, opaque colour and the game's sky.
        for(U i=4;i<7;i++){
            ranges[i]={D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,i-2,0,0};
            p[i+1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
            p[i+1].DescriptorTable={1,&ranges[i]};p[i+1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        }
        p[8].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;p[8].Descriptor.ShaderRegister=1;
        D3D12_STATIC_SAMPLER_DESC clampSampler{};
        clampSampler.Filter=D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        clampSampler.AddressU=clampSampler.AddressV=clampSampler.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        clampSampler.ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;
        clampSampler.MaxLOD=0;clampSampler.ShaderRegister=2;
        clampSampler.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_STATIC_SAMPLER_DESC fixed[]={clampSampler,clampSampler};
        fixed[1].ShaderRegister=3;
        fixed[1].Filter=D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        fixed[1].ComparisonFunc=D3D12_COMPARISON_FUNC_LESS_EQUAL;
        D3D12_ROOT_SIGNATURE_DESC rd{9,p,2,fixed,D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
        ComPtr<ID3DBlob> data,err;
        DX(D3D12SerializeRootSignature(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&data,&err));
        DX(dev->CreateRootSignature(0,data->GetBufferPointer(),data->GetBufferSize(),IID_PPV_ARGS(&signature)));
        using namespace sceneShaders;
        fullscreenShader(depthPass,code(psDepth),DXGI_FORMAT_R32_FLOAT);
        fullscreenShader(restorePass,code(psFallback),rgba);
    }
    enum class Composite { replace,multiply,add };
    void fullscreenShader(ComPtr<ID3D12PipelineState>& dest,D3D12_SHADER_BYTECODE pixel,
                          DXGI_FORMAT format,Composite op=Composite::replace){
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature=signature.Get();d.SampleMask=~0u;d.SampleDesc.Count=1;
        d.VS=sceneShaders::code(sceneShaders::vsFull);d.PS=pixel;
        d.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
        d.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;d.RasterizerState.DepthClipEnable=TRUE;
        d.NumRenderTargets=1;d.RTVFormats[0]=format;
        auto& b=d.BlendState.RenderTarget[0];b.RenderTargetWriteMask=15;
        if(op!=Composite::replace){
            b.BlendEnable=TRUE;b.RenderTargetWriteMask=7;
            b.SrcBlend=op==Composite::add?D3D12_BLEND_ONE:D3D12_BLEND_ZERO;
            b.DestBlend=op==Composite::add?D3D12_BLEND_ONE:D3D12_BLEND_SRC_COLOR;
            b.SrcBlendAlpha=D3D12_BLEND_ZERO;b.DestBlendAlpha=D3D12_BLEND_ONE;
            b.BlendOp=b.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        }
        DX(dev->CreateGraphicsPipelineState(&d,IID_PPV_ARGS(&dest)));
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
    void init(HWND window,U frames,bool debug){
        if(debug){
            ComPtr<ID3D12Debug> layer;
            DX(D3D12GetDebugInterface(IID_PPV_ARGS(&layer)));layer->EnableDebugLayer();
        }
        renderSize=outputSize={pcOptions::width,pcOptions::height()};
        stampCapacity=min(frames,1000000u);
        hwnd=window;DX(CreateDXGIFactory2(0,IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> adapter;
        DX(factory->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&adapter)));
        DXGI_ADAPTER_DESC1 adapterDesc;adapter->GetDesc1(&adapterDesc);
        DX(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)));
        if(debug)DX(dev.As(&debugQueue));
#ifdef WCH_WITH_SDK
        double probeTime=now();
        xe.probe(dev.Get());
        if(verbose)report("XeSS probe %.2f ms",1000*(now()-probeTime));
#endif
        report("SDK support XeSS=%d",pcOptions::xeSupported);
        pcOptions::validate();
        report("D3D12 adapter=%ls render=%ux%u output=%ux%u samples=1",adapterDesc.Description,renderSize.width,renderSize.height,outputSize.width,outputSize.height);
        report("D3D12 scene AF=%ux (1x=off)",worldSettings.anisotropy());
        D3D12_COMMAND_QUEUE_DESC qd{};
        DX(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&queue)));
        DX(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
        if(stampCapacity){
            DX(queue->GetTimestampFrequency(&frequency));
            adapter.As(&memoryStats);effectSamples.resize(stampCapacity);
            D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,stampCapacity*stampsPerFrame,0};
            DX(dev->CreateQueryHeap(&q,IID_PPV_ARGS(&queries)));
            stampBuffer=buffer(stampCapacity*stampsPerFrame*8,true);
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
        if(xeMode)rt.Format=rgba;
        // The engine clears its scene to opaque black, including the menu.
        D3D12_CLEAR_VALUE sceneClear{};sceneClear.Format=rgba;sceneClear.Color[3]=1.f;
        scene=resource(rt,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_HEAP_TYPE_DEFAULT,&sceneClear);
        dev->CreateRenderTargetView(scene.Get(),&colorView,dest);
        rt.Format=DXGI_FORMAT_R24G8_TYPELESS;rt.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
        D3D12_CLEAR_VALUE cv{};cv.Format=depthFormat;cv.DepthStencil.Depth=1;
        depth=resource(rt,D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_HEAP_TYPE_DEFAULT,&cv);
        D3D12_DEPTH_STENCIL_VIEW_DESC dv{depthFormat,D3D12_DSV_DIMENSION_TEXTURE2D};
        dev->CreateDepthStencilView(depth.Get(),&dv,dsv->GetCPUDescriptorHandleForHeapStart());
        depthId=view(depth.Get(),DXGI_FORMAT_R24_UNORM_X8_TYPELESS,depthId);
        if(xeMode)createTemporalTargets(rt,dv,cv);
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
        D3D12_CPU_DESCRIPTOR_HANDLE targets[4]={target()};
        U count=1;
        if(temporal && !hud)targets[count++]=colorHandle(motionRT);
        if(writingMaterials()){
            if(fx.runGI)targets[count++]=colorHandle(diffuseRT);
            if(sun.eye)targets[count++]=colorHandle(receiverRT);
        }
        list->OMSetRenderTargets(count,targets,FALSE,&z);
    }
    void begin(bool playing=false){
        checkDebug();
        const upscale::Extent size{pcOptions::width,pcOptions::height()};
        if(size!=outputSize || xeMode!=pcOptions::xeMode)configure(size);
        if(needsRefresh && ram){
            auto panel=pcOptions::widget(guest::menus,8);
            if(panel && ram[panel+0x10])pcOptions::refresh(panel);
            needsRefresh=false;
        }
        temporal=playing && xeMode;
        renderSize=temporal?internal:outputSize;
        if(!temporal)historyReset=true;
        else history.begin(historyReset || now()-lastTime>.2);
        smaa.enabled=pcOptions::smaa && !xeMode;
        backId=swapchain?swapchain->GetCurrentBackBufferIndex():frame%buffers;
        arena=&pool[backId];wait(arena->done);
        for(auto i:arena->ids)freeIds.push_back(i);
        arena->ids.clear();arena->retired.clear();arena->cursor=0;
        DX(arena->commands->Reset());DX(list->Reset(arena->commands.Get(),nullptr));
        shadowScene::camera=0;sun.constants=0;sun.eye=0;
        beginEffects();
        // Keep the GI resources across pauses, but leave the 3D menu unlit.
        fx.runGI=fx.gi && (playing || fx.visualize);
        shadowScene::active=playing && sun.depth;
        if(smaa.enabled){
            if(!smaa.signature)setupSmaa();
            if(!smaa.edges)createSmaaTargets();
        }
        stamp(0);
        barrier(back[backId].Get(),D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);
        if(temporal){
            barrier(motion.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
            clearMotion(nullptr);
        }
        hud=false;bind();
        draws=triangles=sceneDraws=sceneTriangles=0;
    }
    void compose(bool beforeHud){
        if(hud)return;
        flushCutoutEdges();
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
        if(sun.mode>1 && sun.constants && fx.prepared)applySun(true);
        if(sun.depth){
            sun.actors.clear();
            if(arena->cursor>sun.peakUpload){
                sun.peakUpload=arena->cursor;sun.peakFrame=frame;
            }
            if(frame<sun.samples.size())sun.samples[frame].upload=arena->cursor;
            if(!sun.constants && sun.city){
                arena->retired.push_back(move(sun.city));
                sun.grid={};sun.sources.clear();sun.ranges.clear();
            }
        }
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
        if(frame<stampCapacity){
            stamp(1);
            effectSamples[frame]=fx.prepared?1+2*fx.ao+4*fx.reflection+8*fx.runGI+(sun.constants?16:0):0;
            U start=stampsPerFrame*frame;
            list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,start,
                fx.prepared?(sun.constants?stampsPerFrame:11):2,stampBuffer.Get(),8ull*start);
            if(memoryStats && !(frame%30)){
                DXGI_QUERY_VIDEO_MEMORY_INFO info{};
                if(SUCCEEDED(memoryStats->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info)))
                    peakLocal=max(peakLocal,info.CurrentUsage);
            }
        }
        DX(list->Close());ID3D12CommandList* submit[]={list.Get()};
        queue->ExecuteCommandLists(1,submit);
        pace();
        presentStart=now();
        if(swapchain){
            const bool sync=pcOptions::verticalSync;
            auto status=swapchain->Present(sync?1:0,!sync && swapFlags?DXGI_PRESENT_ALLOW_TEARING:0);DX(status);
            if(status==S_OK)++presentOk;
            if(status==DXGI_STATUS_OCCLUDED)++occluded;
        }
        presentEnd=now();
        DX(queue->Signal(fence.Get(),++serial));arena->done=serial;
        if(capture){
            wait(serial);
            B* pixels;DX(readback->Map(0,nullptr,(void**)&pixels));
            U bytes=outputSize.width*outputSize.height*4;
            vector<B> bmp(pixels,pixels+bytes);
            for(U i=0;i<bytes;i+=4)swap(bmp[i],bmp[i+2]);
            saveBitmap(capture,outputSize.width,outputSize.height,bmp.data());
            readback->Unmap(0,nullptr);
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
           U mapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,U mip=0,U levels=UINT(-1)){
        if(!index){
            if(freeIds.empty())index=nextId++;
            else{index=freeIds.back();freeIds.pop_back();}
        }
        if(index>=8192)fail("Exceeded SRV heap");
        auto h=srv->GetCPUDescriptorHandleForHeapStart();h.ptr+=index*srvStep;
        D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
        desc.Format=format;desc.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        desc.Shader4ComponentMapping=mapping;
        desc.Texture2D.MostDetailedMip=mip;desc.Texture2D.MipLevels=levels;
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
    void replay(const SceneDraw& draw){
        list->SetPipelineState(pipeline(draw.pipeline));
        list->SetGraphicsRootConstantBufferView(0,draw.constants);
        useTexture(0,draw.texture,draw.sampler,draw.af);
        list->RSSetViewports(1,&draw.viewport);list->RSSetScissorRects(1,&draw.rect);
        list->IASetVertexBuffers(0,1,&draw.vertices);list->IASetIndexBuffer(&draw.indices);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        list->DrawIndexedInstanced(draw.count,1,0,draw.base,0);
    }
    void flushCutoutEdges(){
        for(const auto& edge:cutoutEdges)replay(edge);
        cutoutEdges.clear();
    }
    ID3D12PipelineState* pipeline(const Pipeline& p){
        auto& cached=states[p];if(cached)return cached.Get();
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature=signature.Get();
        using namespace sceneShaders;
        const auto& material=p.receiver
            ? (p.diffuse?diffuseReceiverMaterials:receiverMaterials)[p.surface]
            : (p.diffuse?diffuseMaterials:materials)[p.surface];
        d.VS=material.vs;d.PS=p.aux?material.motion:material.ps;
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
            d.NumRenderTargets=2;d.RTVFormats[1]=DXGI_FORMAT_R16G16_FLOAT;
            d.BlendState.IndependentBlendEnable=TRUE;
            auto& aux=d.BlendState.RenderTarget[1];
            aux.RenderTargetWriteMask=p.aux==2?0:3;
            aux.BlendOp=aux.BlendOpAlpha=D3D12_BLEND_OP_ADD;
            aux.SrcBlend=aux.SrcBlendAlpha=D3D12_BLEND_ONE;
            aux.DestBlend=aux.DestBlendAlpha=D3D12_BLEND_INV_SRC_ALPHA;
        }
        auto extra=[&](DXGI_FORMAT format,B mask){
            U index=d.NumRenderTargets++;
            d.RTVFormats[index]=format;
            d.BlendState.IndependentBlendEnable=TRUE;
            auto& source=d.BlendState.RenderTarget[index];
            source.RenderTargetWriteMask=p.depth && p.write?mask:0;
        };
        if(p.diffuse)extra(rgba,15);
        if(p.receiver)extra(receiverFormat,3);
        DX(dev->CreateGraphicsPipelineState(&d,IID_PPV_ARGS(&cached)));return cached.Get();
    }
    void shutdown(const string& tag){
        wait(serial);
        if(stampBuffer){
            UINT64* stamps;
            DX(stampBuffer->Map(0,nullptr,(void**)&stamps));
            ofstream stats(gameRoot/(tag+"-gpu.csv"));
            stats<<"frame,gpu_ms\n";
            ofstream effects(gameRoot/(tag+"-effects.csv"));
            ofstream shadows;
            if(!sun.samples.empty()){
                shadows.open(gameRoot/(tag+"-sun.csv"));
                shadows<<"frame,depth_ms,apply_ms,cpu_ms,palms,rebuild,cell_x,cell_y,glow_dx,glow_dy,glow_dz,"
                         "people,cars,actor_bytes,upload_bytes,near_x,near_y,mid_x,mid_y,near_vertices,mid_vertices,far_vertices,extra_bodies\n";
                report("Sun peak upload %u of %u bytes at frame %u",sun.peakUpload,uploadBytes,sun.peakFrame);
            }
            effects<<"frame,linear_ms,gtao_ms,snapshot_ms,terrain_water_ms,gi_gather_ms,gi_filter_ms,gi_resolve_ms\n";
            for(U i=0;i<min(frame,stampCapacity);i++){
                auto t=stamps+i*stampsPerFrame;
                auto elapsed=[&](U j){return (t[j+1]-t[j])*1000./frequency;};
                stats<<i<<","<<elapsed(0)<<"\n";
                B mask=effectSamples[i];if(!mask)continue;
                U aoEnd=4;
                if(mask&16){
                    auto& s=sun.samples[i];
                    shadows<<i<<","<<elapsed(11)<<","<<(t[4]-t[13])*1000./frequency<<","
                           <<s.cpu<<","<<s.palms<<","<<s.rebuild<<","<<s.cellX[2]<<","<<s.cellY[2]<<","
                           <<s.glow[0]<<","<<s.glow[1]<<","<<s.glow[2]<<","<<s.people<<","<<s.cars<<","
                           <<s.actorBytes<<","<<s.upload<<","<<s.cellX[0]<<","<<s.cellY[0]<<","
                           <<s.cellX[1]<<","<<s.cellY[1]<<","<<s.cityVertices[0]<<","
                           <<s.cityVertices[1]<<","<<s.cityVertices[2]<<","<<s.extraBodies<<"\n";
                    aoEnd=13;
                }
                effects<<i<<","<<elapsed(2)<<","<<(mask&2?(t[aoEnd]-t[3])*1000./frequency:0)<<","
                       <<(mask&4?elapsed(7):0)<<","<<(mask&4?elapsed(9):0)<<","
                       <<(mask&8?elapsed(4):0)<<","<<(mask&8?elapsed(5):0)<<","<<(mask&8?elapsed(6):0)<<"\n";
            }
            if(peakLocal)report("DXGI peak local usage %.2f MiB (sampled every 30 frames)",peakLocal/1048576.);
            stampBuffer->Unmap(0,nullptr);
        }
        report("SMAA 1x applied frames=%u",smaa.frames);
        if(fx.frames || fx.invalid)report("FX prepared=%u vehicleDraws=%u waterDraws=%u terrainReplays=%u invalid=%u",
            fx.frames,fx.carDraws,fx.waterDraws,fx.coastDraws,fx.invalid);
        report("DXGI S_OK=%llu occluded=%llu",presentOk,occluded);
        teardown();
#ifdef WCH_WITH_SDK
        report("Temporal SR frames=%u",evaluated);
#endif
        checkDebug();CloseHandle(fenceEvent);if(frameTimer)CloseHandle(frameTimer);
    }
};
#include "smaa.h"
#include "presentation.h"
#include "effects.h"
static Renderer dx;
static void endScene(){dx.compose(true);}
