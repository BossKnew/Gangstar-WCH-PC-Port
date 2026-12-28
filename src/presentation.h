#pragma once
inline void Renderer::createChain(){
    if(!hwnd)return;
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Flags=swapFlags;
    sd.Width=outputSize.width;sd.Height=outputSize.height;sd.Format=rgba;sd.SampleDesc.Count=1;
    sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.BufferCount=buffers;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<IDXGISwapChain1> chain;
    DX(factory->CreateSwapChainForHwnd(queue.Get(),hwnd,&sd,nullptr,nullptr,&chain));
    DX(chain.As(&swapchain));
    factory->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
}
inline void Renderer::teardown(){
    wait(serial);
    up->shutdown();
    resetEffects();
    for(auto& image:back)image.Reset();
    swapchain.Reset();
    scene.Reset();depth.Reset();smaa.edges.Reset();smaa.weights.Reset();
    fullScene.Reset();hudDepth.Reset();motion.Reset();depthCopy.Reset();
    resolved.Reset();
    history={};historyReset=true;temporal=false;
}
inline void Renderer::rejectUpscaler(){
    report("Disabled XeSS after SDK failure (mode %u)",U(xeMode));
    pcOptions::xeSupported=false;
    pcOptions::validate();
    needsRefresh=true;
}
inline void Renderer::configure(upscale::Extent size){
    if(back[0])teardown();
    renderSize=outputSize=size;
    for(;;){
        xeMode=pcOptions::xeMode;
        up=&native;
#ifdef WCH_WITH_SDK
        if(xeMode)up=&xe;
#endif
        internal=up->selectSize(size,xeMode);
        upscale::Config c{internal,size};
        if(internal.width && internal.height && internal.width<=size.width && internal.height<=size.height && up->setup(c))break;
        if(!xeMode)fail("Invalid native size");
        rejectUpscaler();
        teardown();
    }
    createChain();
    smaa.enabled=pcOptions::smaa && !xeMode;
    mipBias=log2f(float(internal.width)/size.width);
    createTargets();
    report("D3D12 resize render=%ux%u output=%ux%u XeSS=%u",
        internal.width,internal.height,size.width,size.height,U(xeMode));
}
inline void Renderer::createTemporalTargets(D3D12_RESOURCE_DESC rt,D3D12_DEPTH_STENCIL_VIEW_DESC dv,D3D12_CLEAR_VALUE cv){
    constexpr auto read=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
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
    upscale::Frame f{list.Get(),scene.Get(),depthCopy.Get(),resolved.Get(),motion.Get()};
    double t=now();
    f.resetHistory=history.reset || t-lastTime>.2;
    lastTime=t;
    f.jitterPixels[0]=history.jitter[0];f.jitterPixels[1]=history.jitter[1];
    const bool ready=beforeHud && sceneDraws && history.valid && f.temporalReady();
    barrier(scene.Get(),rt,read);
    const bool success=ready && up->evaluate(f);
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
        if(ready)rejectUpscaler();
        barrier(scene.Get(),read,pixel);
        fullscreenPass(restorePass.Get(),sceneId,colorHandle(backId),outputSize);
        barrier(scene.Get(),pixel,rt);
    }
    historyReset=!success;
}
