#pragma once
#include <d3d12.h>
#include <array>
#include <utility>
namespace upscale {
struct Extent { UINT width,height; bool operator==(const Extent&) const =default; };
struct Config {
    Extent render,output;
};
struct Frame {
    ID3D12GraphicsCommandList* commands;
    ID3D12Resource *color,*depth,*output;
    ID3D12Resource *motion=nullptr;
    float jitterPixels[2]{};
    bool resetHistory=true;
    bool temporalReady() const {
        return motion && color && depth && output;
    }
};
// Temporal inputs are NON_PIXEL_SHADER_RESOURCE, the separate output is UAV.
// Native copy keeps both targets in RENDER_TARGET. No HUD is in color.
// The host owns the command list and swap chain.
struct Provider {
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
