#pragma once
// One owner of interpolation at a time. Intel and AMD receive native DXGI
// objects. A Streamline SR-only proxy forwards Present to the chosen owner.
inline bool Renderer::createChain(const upscale::Config& c){
    if(!hwnd)return true;
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Flags=swapFlags;
    sd.Width=outputSize.width;sd.Height=outputSize.height;sd.Format=rgba;sd.SampleDesc.Count=1;
    sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.BufferCount=buffers;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<IDXGIFactory2> owner=factory;
    auto presentQueue=queue.Get();
#ifdef WCH_WITH_SDK
    if(!nv.selectFG(settings.generation==1,c,settings.multiplier))return false;
    if(settings.generation==2){
        if(!amd.createChain(c,hwnd,factory.Get(),sd,swapchain))return false;
    }else if(settings.generation==3){
        if(!xe.createChain(c,hwnd,factory.Get(),sd,swapchain,settings.multiplier))return false;
    }else if(settings.generation==1){
        if(!nv.proxy(owner))return false;
        presentQueue=nv.proxyQueue.Get();
        nv.generation.numBackBuffers=buffers;
    }
#endif
    if(!swapchain){
        ComPtr<IDXGISwapChain1> chain;
        HRESULT hr=owner->CreateSwapChainForHwnd(presentQueue,hwnd,&sd,nullptr,nullptr,&chain);
        if(FAILED(hr)){report("DXGI create swap chain %08x",U(hr));return false;}
        if(FAILED(chain.As(&swapchain)))return false;
    }
#ifdef WCH_WITH_SDK
    if(settings.superResolution==1 && settings.generation!=1 && !nv.proxy(swapchain))return false;
#endif
    factory->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
    return true;
}
inline void Renderer::disableGeneration(){
#ifdef WCH_WITH_SDK
    nv.enable(false);xe.enable(false);
    amd.prepare(nullptr,nullptr);
#endif
    historyReset=true;
}
inline void Renderer::teardown(){
    wait(serial);
#ifdef WCH_WITH_SDK
    nv.drain();xe.enable(false);amd.drain();
#endif
    up->shutdown();
    for(auto& image:back)image.Reset();
#ifdef WCH_WITH_SDK
    amd.releaseChain();
#endif
    swapchain.Reset();
#ifdef WCH_WITH_SDK
    xe.releaseChain();
#endif
    scene.Reset();depth.Reset();smaa.edges.Reset();smaa.weights.Reset();
    fullScene.Reset();hudDepth.Reset();motion.Reset();depthCopy.Reset();
    resolved.Reset();hudless.Reset();uiAlpha.Reset();
    history={};historyReset=true;temporal=false;inputs={};
}
inline void Renderer::reject(bool fg){
    auto id=fg?settings.generation:settings.superResolution;
    if(!id)return;
    report("Disabled %s backend=%u after SDK failure",fg?"FG":"SR",id);
    if(fg)pcOptions::caps.maxFactor[id]=0;
    else pcOptions::caps.sr[id]=false;
    pcOptions::validate();
    needsRefresh=true;
}
inline void Renderer::configure(upscale::Extent size){
    if(back[0])teardown();
    renderSize=outputSize=size;
    for(;;){
        settings=pcOptions::advanced;
#ifdef WCH_WITH_SDK
        upscale::Provider* providers[]={&native,&nv,&amd,&xe};
        up=providers[settings.superResolution];
#endif
        internal=up->selectSize(size,settings.qualityMode);
        upscale::Config c{dev.Get(),queue.Get(),internal,size,rgba,DXGI_FORMAT_R32_FLOAT};
        if(!internal.width || !internal.height || internal.width>size.width || internal.height>size.height || !up->setup(c)){
            if(!settings.superResolution)fail("Invalid native size");
            reject(false);teardown();continue;
        }
        if(createChain(c))break;
        if(!settings.generation && !settings.superResolution)fail("DXGI swap chain unavailable");
        reject(settings.generation!=0);teardown();
    }
    smaa.enabled=pcOptions::smaa && !settings.superResolution;
    mipBias=log2f(float(internal.width)/size.width)-(settings.superResolution==2?1.f:0.f);
    createTargets();
    report("D3D12 resize render=%ux%u output=%ux%u SR=%u quality=%u FG=%u factor=%u",
        internal.width,internal.height,size.width,size.height,settings.superResolution,
        settings.qualityMode,settings.generation,settings.multiplier);
}
inline void Renderer::createTemporalTargets(D3D12_RESOURCE_DESC rt,D3D12_DEPTH_STENCIL_VIEW_DESC dv,D3D12_CLEAR_VALUE cv){
    constexpr auto read=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    depthId=view(depth.Get(),DXGI_FORMAT_R24_UNORM_X8_TYPELESS,depthId);
    auto makeRT=[&](Resource& image,U slot,DXGI_FORMAT format,D3D12_RESOURCE_STATES state){
        rt.Format=format;rt.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        D3D12_CLEAR_VALUE clear{};clear.Format=format;
        if(slot==fullRT)clear.Color[3]=1.f;
        image=resource(rt,state,D3D12_HEAP_TYPE_DEFAULT,&clear);
        dev->CreateRenderTargetView(image.Get(),nullptr,colorHandle(slot));
    };
    makeRT(motion,motionRT,DXGI_FORMAT_R16G16_FLOAT,read);
    makeRT(depthCopy,depthRT,DXGI_FORMAT_R32_FLOAT,read);
    rt.Width=outputSize.width;rt.Height=outputSize.height;
    if(settings.superResolution){
        // Preserve native menu/video rendering and isolate depth/stencil from
        // the temporally sampled world. DXGI backbuffers are never SDK UAVs.
        sceneId=view(scene.Get(),rgba,sceneId);
        makeRT(fullScene,fullRT,rgba,D3D12_RESOURCE_STATE_RENDER_TARGET);
        rt.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;rt.Format=DXGI_FORMAT_R24G8_TYPELESS;
        hudDepth=resource(rt,D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_HEAP_TYPE_DEFAULT,&cv);
        auto h=dsv->GetCPUDescriptorHandleForHeapStart();h.ptr+=dsvStep;
        dev->CreateDepthStencilView(hudDepth.Get(),&dv,h);
        rt.Format=rgba;rt.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        resolved=resource(rt,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    }
    if(settings.generation){
        rt.Format=rgba;rt.Flags=D3D12_RESOURCE_FLAG_NONE;
        hudless=resource(rt,read);
        if(settings.generation==1)makeRT(uiAlpha,uiRT,DXGI_FORMAT_R8_UNORM,read);
    }
}
inline void Renderer::fullscreenPass(ID3D12PipelineState* state,U input,D3D12_CPU_DESCRIPTOR_HANDLE dest,upscale::Extent size){
    ID3D12DescriptorHeap* heaps[]={srv.Get(),samplers.Get()};
    list->SetDescriptorHeaps(2,heaps);list->SetGraphicsRootSignature(signature.Get());
    list->OMSetRenderTargets(1,&dest,FALSE,nullptr);
    D3D12_VIEWPORT vp{0,0,float(size.width),float(size.height),0,1};
    D3D12_RECT rect{0,0,LONG(size.width),LONG(size.height)};
    list->RSSetViewports(1,&vp);list->RSSetScissorRects(1,&rect);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->SetPipelineState(state);useTexture(0,input,27);
    list->DrawInstanced(3,1,0,0);
}
inline void Renderer::composeTemporal(bool beforeHud){
    constexpr auto read=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,rt=D3D12_RESOURCE_STATE_RENDER_TARGET,
        pixel=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,z=D3D12_RESOURCE_STATE_DEPTH_WRITE,
        uav=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,src=D3D12_RESOURCE_STATE_COPY_SOURCE,dst=D3D12_RESOURCE_STATE_COPY_DEST;
    auto image=back[backId].Get();
    list->OMSetRenderTargets(0,nullptr,FALSE,nullptr);
    barrier(motion.Get(),rt,read);
    // Copy actual hardware depth including slope bias and partial clears.
    // This also makes it safe to use the original depth again for a native HUD.
    barrier(depth.Get(),z,pixel);barrier(depthCopy.Get(),read,rt);
    fullscreenPass(depthPass.Get(),depthId,colorHandle(depthRT),internal);
    barrier(depthCopy.Get(),rt,read);barrier(depth.Get(),pixel,z);
    inputs={list.Get(),scene.Get(),depthCopy.Get(),resolved?resolved.Get():image,motion.Get()};
    auto& f=inputs;
    double t=now();f.number=serial+1;f.dtMilliseconds=lastTime?float((t-lastTime)*1000):16.667f;
    f.resetHistory=history.reset || f.dtMilliseconds>200;
    if(f.resetHistory)f.dtMilliseconds=1000.f/(fpsCap?fpsCap:defaultFps);
    lastTime=t;
    f.camera=history.camera;f.nearPlane=f.camera.nearPlane;f.farPlane=f.camera.farPlane;
    f.verticalFovRadians=f.camera.fov;f.jitterPixels[0]=history.jitter[0];f.jitterPixels[1]=history.jitter[1];
    bool ready=beforeHud && sceneDraws && history.valid && f.temporalReady();
#ifdef WCH_WITH_SDK
    if(ready && (settings.superResolution==1 || settings.generation==1) && !nv.common(f)){
        reject(settings.superResolution!=1);ready=false;
    }
#endif
    if(settings.superResolution){
        barrier(scene.Get(),rt,read);
        bool success=ready && up->evaluate(f);
        // XeSS can leave compute tables bound with STATIC_WHILE_SET data.
        // Drop all SDK bindings before reusing UAVs or drawing the HUD.
        list->ClearState(nullptr);
        if(success){
            ++evaluated;
            barrier(resolved.Get(),uav,src);barrier(image,rt,dst);
            list->CopyResource(image,resolved.Get());
            barrier(image,dst,rt);barrier(resolved.Get(),src,uav);
            barrier(scene.Get(),read,rt);
        }else{
            // A missing scene callback or failed SDK call cannot be sent to
            // CopyResource at different sizes. Recover this one frame only.
            if(ready)reject(false);
            ready=false;
            barrier(scene.Get(),read,pixel);
            fullscreenPass(restorePass.Get(),sceneId,colorHandle(backId),outputSize);
            barrier(scene.Get(),pixel,rt);
        }
    }else if(smaa.enabled && beforeHud && sceneDraws)applySmaa();
    else native.evaluate({list.Get(),scene.Get(),depth.Get(),image});
    historyReset=!ready;
    interpolate=ready && settings.generation && settings==pcOptions::advanced;
    if(interpolate){
        barrier(image,rt,src);barrier(hudless.Get(),read,dst);
        list->CopyResource(hudless.Get(),image);
        barrier(image,src,rt);barrier(hudless.Get(),dst,read);
    }
}
#ifdef WCH_WITH_SDK
inline void Renderer::prepareGeneration(){
    if(tagUI())barrier(uiAlpha.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    if(!settings.generation)return;
    if(!interpolate){disableGeneration();return;}
    bool success=false;
    switch(settings.generation){
    case 1:success=nv.prepare(inputs,hudless.Get(),uiAlpha.Get());break;
    case 2:success=amd.prepare(&inputs,hudless.Get());break;
    case 3:success=xe.prepare(inputs,hudless.Get());break;
    }
    if(success)++prepared;
    else{reject(true);disableGeneration();}
}
#endif
