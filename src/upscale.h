#pragma once
#include <d3d12.h>
#include <array>
#include <utility>
#include <DirectXMath.h>
namespace upscale {
using DirectX::XMFLOAT4X4;
struct Camera {
    XMFLOAT4X4 view{},projection{},inverseView{},clipToPrevious{};
    float nearPlane=0,farPlane=0,fov=0;
};
struct Extent { UINT width,height; bool operator==(const Extent&) const =default; };
enum class Backend { Native, DLSS, FSR, XeSS };
struct Config {
    ID3D12Device* device;
    ID3D12CommandQueue* queue;
    Extent render,output;
    DXGI_FORMAT colorFormat,depthFormat;
};
struct Frame {
    ID3D12GraphicsCommandList* commands;
    ID3D12Resource *color,*depth,*output;
    ID3D12Resource *motion=nullptr,*exposure=nullptr,*reactive=nullptr;
    UINT64 number=0;
    float dtMilliseconds=0;
    float jitterPixels[2]{},motionToPixels[2]{1,1};
    float nearPlane=0,farPlane=0,verticalFovRadians=0;
    Camera camera{};
    bool resetHistory=true,invertedDepth=false,hdr=false;
    bool temporalReady() const {
        return motion && color && depth && output && nearPlane>0 && farPlane>nearPlane &&
            verticalFovRadians>0 && dtMilliseconds>0;
    }
};
// Temporal inputs are NON_PIXEL_SHADER_RESOURCE, the separate output is UAV.
// Native copy keeps both targets in RENDER_TARGET. No HUD is in color.
// Providers never submit/reset the host list. Presentation belongs to FG.
struct Provider {
    virtual Backend backend() const=0;
    virtual Extent selectSize(Extent output,UINT quality){return output;}
    virtual bool setup(const Config&)=0;
    virtual bool evaluate(const Frame&)=0;
    virtual void shutdown()=0;
    virtual ~Provider()=default;
};
inline D3D12_RESOURCE_BARRIER transition(ID3D12Resource* resource,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to){
    D3D12_RESOURCE_BARRIER b{};
    b.Transition={resource,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,from,to};
    return b;
}
struct Native final:Provider {
    Backend backend() const override{return Backend::Native;}
    bool setup(const Config& c) override{return c.render==c.output;}
    bool evaluate(const Frame& f) override{
        auto barriers=std::array{
            transition(f.color,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE),
            transition(f.output,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_DEST)};
        f.commands->ResourceBarrier(2,barriers.data());
        f.commands->CopyResource(f.output,f.color);
        for(auto& b:barriers)std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
        f.commands->ResourceBarrier(2,barriers.data());
        return true;
    }
    void shutdown() override{}
};
}
