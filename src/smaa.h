#pragma once
// Included after Renderer. Shader bytecode and lookup tables live in the EXE.
#include "smaaRoot.h"
#include "edgesVS.h"
#include "edgesPS.h"
#include "weightsVS.h"
#include "weightsPS.h"
#include "blendVS.h"
#include "blendPS.h"
#include "../third_party/smaa/Textures/AreaTex.h"
#include "../third_party/smaa/Textures/SearchTex.h"

inline void Renderer::setupSmaa(){
    constexpr auto srgb=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    constexpr auto rg=DXGI_FORMAT_R8G8_UNORM;
    DX(dev->CreateRootSignature(0,smaaRoot,sizeof smaaRoot,IID_PPV_ARGS(&smaa.signature)));
    auto makePass=[&](auto& state,const auto& vertex,const auto& pixel,DXGI_FORMAT format){
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature=smaa.signature.Get();
        d.VS={vertex,sizeof vertex};d.PS={pixel,sizeof pixel};
        d.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.SampleMask=~0u;d.SampleDesc.Count=1;
        d.NumRenderTargets=1;d.RTVFormats[0]=format;
        d.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
        d.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
        d.RasterizerState.DepthClipEnable=TRUE;
        d.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
        DX(dev->CreateGraphicsPipelineState(&d,IID_PPV_ARGS(&state)));
    };
    makePass(smaa.detect,edgesVS,edgesPS,rg);
    makePass(smaa.calculate,weightsVS,weightsPS,rgba);
    makePass(smaa.blend,blendVS,blendPS,srgb);

    // Record both uploads once in the first game frame. Its arena survives until the fence.
    auto uploadLut=[&](Resource& image,DXGI_FORMAT format,U width,U height,U rowBytes,const B* data){
        D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,1,format,{1,0}};
        image=resource(d,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION from{nullptr,D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        D3D12_TEXTURE_COPY_LOCATION to{image.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        dev->GetCopyableFootprints(&d,0,1,0,&from.PlacedFootprint,nullptr,nullptr,nullptr);
        U pitch=from.PlacedFootprint.Footprint.RowPitch,offset;
        B* dst=upload(pitch*height,D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT,nullptr,&from.pResource,&offset);
        from.PlacedFootprint.Offset=offset;
        for(U y=0;y<height;y++)memcpy(dst+y*pitch,data+y*rowBytes,rowBytes);
        list->CopyTextureRegion(&to,0,0,0,&from,nullptr);
        barrier(image.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        return textureHandle(view(image.Get()));
    };
    static_assert(sizeof areaTexBytes==AREATEX_SIZE && sizeof searchTexBytes==SEARCHTEX_SIZE);
    smaa.areaView=uploadLut(smaa.area,rg,AREATEX_WIDTH,AREATEX_HEIGHT,AREATEX_PITCH,areaTexBytes);
    smaa.searchView=uploadLut(smaa.search,DXGI_FORMAT_R8_UNORM,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,SEARCHTEX_PITCH,searchTexBytes);
}

inline void Renderer::createSmaaTargets(){
    constexpr auto srgb=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    constexpr auto rg=DXGI_FORMAT_R8G8_UNORM;
    // Reserve the RTVs after the game's back buffers and scene.
    auto dest=rtv->GetCPUDescriptorHandleForHeapStart();
    dest.ptr+=(buffers+1)*rtvStep;
    auto makeTarget=[&](Resource& image,DXGI_FORMAT format,D3D12_CPU_DESCRIPTOR_HANDLE& handle,U& id){
        D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,renderSize.width,renderSize.height,
            1,1,format,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
        D3D12_CLEAR_VALUE clear{};clear.Format=format;
        image=resource(d,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_HEAP_TYPE_DEFAULT,&clear);
        handle=dest;dest.ptr+=rtvStep;
        dev->CreateRenderTargetView(image.Get(),nullptr,handle);
        id=view(image.Get(),DXGI_FORMAT_UNKNOWN,id);
        return textureHandle(id);
    };
    smaa.edgeView=makeTarget(smaa.edges,rg,smaa.edgeRT,smaa.edgeId);
    smaa.weightView=makeTarget(smaa.weights,rgba,smaa.weightRT,smaa.weightId);
    smaa.colorId=view(scene.Get(),rgba,smaa.colorId);
    smaa.color=textureHandle(smaa.colorId);
    smaa.linearId=view(scene.Get(),srgb,smaa.linearId);
    smaa.linearColor=textureHandle(smaa.linearId);
    D3D12_RENDER_TARGET_VIEW_DESC outputView{srgb,D3D12_RTV_DIMENSION_TEXTURE2D};
    for(U i=0;i<buffers;i++){
        smaa.outputRT[i]=dest;dest.ptr+=rtvStep;
        dev->CreateRenderTargetView(back[i].Get(),&outputView,smaa.outputRT[i]);
    }
}

inline void Renderer::applySmaa(){
    constexpr auto rt=D3D12_RESOURCE_STATE_RENDER_TARGET,read=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    const float width=float(renderSize.width),height=float(renderSize.height);
    const float metrics[]={1.f/width,1.f/height,width,height},zero[4]{};
    D3D12_VIEWPORT viewport{0,0,width,height,0,1};
    D3D12_RECT rect{0,0,LONG(renderSize.width),LONG(renderSize.height)};
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->SetGraphicsRootSignature(smaa.signature.Get());
    list->SetGraphicsRoot32BitConstants(0,4,metrics,0);
    list->SetGraphicsRootDescriptorTable(3,smaa.searchView);
    auto pass=[&](ID3D12PipelineState* state,D3D12_CPU_DESCRIPTOR_HANDLE target,
                  D3D12_GPU_DESCRIPTOR_HANDLE source,D3D12_GPU_DESCRIPTOR_HANDLE auxiliary){
        list->OMSetRenderTargets(1,&target,FALSE,nullptr);
        list->SetPipelineState(state);
        list->SetGraphicsRootDescriptorTable(1,source);
        list->SetGraphicsRootDescriptorTable(2,auxiliary);
        list->DrawInstanced(3,1,0,0);
    };

    // The edge shader discards non-edges. Never carry weights across frames.
    list->ClearRenderTargetView(smaa.edgeRT,zero,0,nullptr);
    list->ClearRenderTargetView(smaa.weightRT,zero,0,nullptr);
    barrier(scene.Get(),rt,read);
    pass(smaa.detect.Get(),smaa.edgeRT,smaa.color,smaa.areaView);
    barrier(smaa.edges.Get(),rt,read);
    pass(smaa.calculate.Get(),smaa.weightRT,smaa.edgeView,smaa.areaView);
    barrier(smaa.weights.Get(),rt,read);
    pass(smaa.blend.Get(),smaa.outputRT[backId],smaa.linearColor,smaa.weightView);
    D3D12_RESOURCE_BARRIER restore[]={upscale::transition(scene.Get(),read,rt),
        upscale::transition(smaa.edges.Get(),read,rt),upscale::transition(smaa.weights.Get(),read,rt)};
    list->ResourceBarrier(3,restore);
    ++smaa.frames;
}
