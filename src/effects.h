#pragma once
// Effects operate on the current world target before transparency, temporal
// reconstruction, SMAA and the HUD. No history or second scene render.
inline void Renderer::resetEffects(){
    fx.ao=fx.reflection=fx.gi=false;
    fx.linear.Reset();fx.raw.Reset();fx.filtered.Reset();fx.color.Reset();
    fx.diffuse.Reset();fx.guide.Reset();fx.bounce.Reset();fx.indirect.Reset();
    fx.receiver.Reset();fx.visibility.Reset();
}
inline void Renderer::beginEffects(){
    fx.prepared=fx.tried=false;fx.constants=0;fx.sky=0;
    fx.terrain.clear();
    bool ao=fx.visualize?fx.visualize<=2:pcOptions::shadows;
    // The menu controls both passes. Only bounded diagnostic replays can
    // isolate one of them or override the normal visualisation path.
    bool sunlight=sun.mode || (ao && !fx.visualize && !sun.disabledForTest);
    bool reflection=pcOptions::reflect && !fx.visualize;
    bool gi=fx.visualize?fx.visualize>=3:pcOptions::ssgi;
    if(fx.ao==ao && fx.reflection==reflection && fx.gi==gi &&
       bool(sun.depth)==sunlight && (!sunlight || fx.visibility))return;
    // Descriptor slots are stable across mode switches. Retire old work
    // before writing those slots, without resetting the chain or SDK.
    wait(serial);
    resetEffects();
    if(!sunlight && sun.depth)releaseSun();
    fx.ao=ao;fx.reflection=reflection;fx.gi=gi;
    report("FX settings GTAO=%d reflections=%d SSGI=%d size=%ux%u sun=%d",
           ao,reflection,gi,internal.width,internal.height,sunlight);
    if(!ao && !reflection && !gi && !sunlight)return;
    if(sunlight && !sun.depth)setupSun();
    using namespace sceneShaders;
    if(!fx.unpack)fullscreenShader(fx.unpack,code(unpackDepth),DXGI_FORMAT_R32_FLOAT);
    if(ao && !fx.integrate){
        fullscreenShader(fx.reduce,code(reduceDepth),DXGI_FORMAT_R32_FLOAT);
        fullscreenShader(fx.integrate,code(gtao),DXGI_FORMAT_R8G8_UNORM);
        fullscreenShader(fx.denoise,code(denoiseAO),DXGI_FORMAT_R8_UNORM);
        fullscreenShader(fx.multiply,code(applyAO),rgba,Composite::multiply);
        fullscreenShader(fx.inspect,code(inspectDepth),rgba);
    }
    constexpr auto normalDepth=DXGI_FORMAT_R16G16B16A16_FLOAT,light=DXGI_FORMAT_R11G11B10_FLOAT;
    if(gi && !fx.gather){
        fullscreenShader(fx.normals,code(guideGI),normalDepth);
        fullscreenShader(fx.gather,code(gatherGI),light);
        fullscreenShader(fx.filterGI,code(filterGI),light);
        fullscreenShader(fx.addGI,code(resolveGI),rgba,Composite::add);
        fullscreenShader(fx.inspectGI,code(resolveGI),rgba);
    }
    if(gi && sunlight && !fx.gatherSun)fullscreenShader(fx.gatherSun,code(gatherSunGI),light);
    auto desc=scene->GetDesc();
    constexpr auto read=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    Q bytes=0;
    auto make=[&](Resource& texture,U& id,DXGI_FORMAT format,U slot,U levels=1){
        desc.Format=format;desc.MipLevels=UINT16(levels);
        desc.Flags=slot?D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET:D3D12_RESOURCE_FLAG_NONE;
        D3D12_CLEAR_VALUE clear{};clear.Format=format;
        texture=(slot==diffuseRT || slot==receiverRT)
            ? resource(desc,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_HEAP_TYPE_DEFAULT,&clear)
            : resource(desc,read);
        id=view(texture.Get(),format,id);
        bytes+=dev->GetResourceAllocationInfo(0,1,&desc).SizeInBytes;
        if(!slot)return;
        for(U mip=0;mip<levels;mip++){
            D3D12_RENDER_TARGET_VIEW_DESC d{format,D3D12_RTV_DIMENSION_TEXTURE2D};
            d.Texture2D.MipSlice=mip;
            dev->CreateRenderTargetView(texture.Get(),&d,colorHandle(slot+mip));
            if(levels>1)fx.mipId[mip]=view(texture.Get(),format,fx.mipId[mip],
                                           D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,mip,1);
        }
    };
    make(fx.linear,fx.linearId,DXGI_FORMAT_R32_FLOAT,fxRT,ao?5:1);
    if(ao){
        make(fx.raw,fx.rawId,DXGI_FORMAT_R8G8_UNORM,fxRT+5);
        make(fx.filtered,fx.filteredId,DXGI_FORMAT_R8_UNORM,fxRT+6);
    }
    if(reflection){
        make(fx.color,fx.colorId,rgba,0);
    }
    if(sunlight){
        make(fx.receiver,fx.receiverId,receiverFormat,receiverRT);
        make(fx.visibility,fx.visibilityId,DXGI_FORMAT_R8_UNORM,visibilityRT);
    }
    if(gi){
        make(fx.diffuse,fx.diffuseId,rgba,diffuseRT);
        fx.half={(internal.width+1)/2,(internal.height+1)/2};
        desc.Width=fx.half.width;desc.Height=fx.half.height;
        make(fx.guide,fx.guideId,normalDepth,guideRT);
        make(fx.bounce,fx.bounceId,light,bounceRT);
        make(fx.indirect,fx.indirectId,light,filteredRT);
    }
    report("FX textures %.2f MiB (D3D12 allocation)",double(bytes)/1048576);
}

inline bool Renderer::captureEffects(const float* p,float minZ,float maxZ){
    using namespace DirectX;
    fx.tried=true;
    struct View {
        float depth[4],ray[4],sizeTime[4];
        XMFLOAT4X4 view;
    };
    if(!(p[11]==1 && p[0]>0 && p[5]>0 && maxZ>minZ))return false;
    if(sun.depth && (!isfinite(minZ) || !isfinite(maxZ) ||
       !all_of(p,p+16,[](float v){return isfinite(v);})))return false;
    float x=temporal?2*history.jitter[0]/internal.width:0;
    float y=temporal?-2*history.jitter[1]/internal.height:0;
    // All wave speeds are multiples of 0.05 rad/s. Wrap at a whole
    // period to preserve sub-frame precision on long-running systems.
    float time=float(fmod(w(guest::worldTime)*.001,40*3.141592653589793));
    View v{{.5f*(p[10]+p[11]),.5f*(p[14]+p[15]),minZ,maxZ},
           {2/p[0],-2/p[5],(-1-x-p[8])/p[0],(1-y-p[9])/p[5]},
           {float(internal.width),float(internal.height),time,fx.inspectLinearGI?-float(fx.visualize):float(fx.visualize)}};
    U eye=TemporalHistory::readView(v.view);
    if(!eye || !(v.depth[0]>1 && v.depth[1]<0))return false;
    auto inv=XMMatrixInverse(nullptr,XMLoadFloat4x4(&v.view));
    if(XMMatrixIsInfinite(inv) || XMMatrixIsNaN(inv))return false;
    memcpy(upload(sizeof v,256,&fx.constants),&v,sizeof v);
    if(eye==shadowScene::camera && shadowScene::active){
        sun.eye=eye;
        XMStoreFloat4x4(&sun.inverseView,inv);
    }
    if(fx.runGI || sun.eye){
        constexpr float empty[4]{};
        if(fx.runGI)list->ClearRenderTargetView(colorHandle(diffuseRT),empty,0,nullptr);
        if(sun.eye)list->ClearRenderTargetView(colorHandle(receiverRT),empty,0,nullptr);
        bind();
    }
    return true;
}
inline void Renderer::prepareEffects(){
    constexpr auto read=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,rt=D3D12_RESOURCE_STATE_RENDER_TARGET,
        z=D3D12_RESOURCE_STATE_DEPTH_WRITE,src=D3D12_RESOURCE_STATE_COPY_SOURCE,dst=D3D12_RESOURCE_STATE_COPY_DEST;
    // The opaque ES draws have now supplied this frame's skinning and wheel
    // transforms. No need to defer the main view or replay its colour passes.
    if(sun.eye && sun.eye==shadowScene::camera)drawSun();
    fx.prepared=true;++fx.frames;
    stamp(2);
    list->OMSetRenderTargets(0,nullptr,FALSE,nullptr);
    list->SetGraphicsRootConstantBufferView(8,fx.constants);
    barrier(depth.Get(),z,read);
    auto change=[&](U mip,auto from,auto to){
        auto b=upscale::transition(fx.linear.Get(),from,to);
        b.Transition.Subresource=mip;list->ResourceBarrier(1,&b);
    };
    change(0,read,rt);
    fullscreenPass(fx.unpack.Get(),depthId,colorHandle(fxRT),internal);
    change(0,rt,read);
    barrier(depth.Get(),read,z);
    stamp(3);
    if(fx.ao && !fx.visualize){
        for(U i=1;i<5;i++){
            change(i,read,rt);
            fullscreenPass(fx.reduce.Get(),fx.mipId[i-1],colorHandle(fxRT+i),
                           {internal.width>>i,internal.height>>i});
            change(i,rt,read);
        }
        list->SetGraphicsRootDescriptorTable(5,textureHandle(fx.linearId));
        barrier(fx.raw.Get(),read,rt);
        fullscreenPass(fx.integrate.Get(),0,colorHandle(fxRT+5),internal);
        barrier(fx.raw.Get(),rt,read);barrier(fx.filtered.Get(),read,rt);
        fullscreenPass(fx.denoise.Get(),fx.rawId,colorHandle(fxRT+6),internal);
        barrier(fx.filtered.Get(),rt,read);
        if(!sun.constants)fullscreenPass(fx.multiply.Get(),fx.filteredId,target(),internal);
    }
    if(sun.constants){
        stamp(13);
        applySun(false);
    }
    if(fx.visualize && fx.ao){
        list->SetGraphicsRootDescriptorTable(5,textureHandle(fx.linearId));
        fullscreenPass(fx.inspect.Get(),0,target(),internal);
    }
    stamp(4);
    if(fx.runGI){
        // Reuse the depth reconstruction even when GTAO is disabled. t3 is
        // free until the water pass, which samples the *lit* scene later.
        barrier(fx.diffuse.Get(),rt,read);
        list->SetGraphicsRootDescriptorTable(5,textureHandle(fx.linearId));
        list->SetGraphicsRootDescriptorTable(6,textureHandle(fx.diffuseId));
        barrier(fx.guide.Get(),read,rt);
        fullscreenPass(fx.normals.Get(),0,colorHandle(guideRT),fx.half);
        barrier(fx.guide.Get(),rt,read);
        list->SetGraphicsRootDescriptorTable(2,textureHandle(fx.guideId));
        barrier(fx.bounce.Get(),read,rt);
        fullscreenPass(sun.constants?fx.gatherSun.Get():fx.gather.Get(),sun.constants?fx.visibilityId:0,
                       colorHandle(bounceRT),fx.half);
        barrier(fx.bounce.Get(),rt,read);
        stamp(5);
        // Linear energy captures bypass the brightness-dependent denoiser.
        if(!fx.inspectLinearGI){
            barrier(fx.indirect.Get(),read,rt);
            fullscreenPass(fx.filterGI.Get(),fx.bounceId,colorHandle(filteredRT),fx.half);
            barrier(fx.indirect.Get(),rt,read);
        }
        stamp(6);
        fullscreenPass(fx.visualize?fx.inspectGI.Get():fx.addGI.Get(),
                       fx.inspectLinearGI?fx.bounceId:fx.indirectId,target(),internal);
        barrier(fx.diffuse.Get(),read,rt);
    }else{stamp(5);stamp(6);}
    stamp(7);
    if(fx.reflection && fx.sky){
        // Snapshot now, before the sky and even the first non-water
        // transparent draw. Clear-depth pixels are never valid SSR hits.
        list->OMSetRenderTargets(0,nullptr,FALSE,nullptr);
        barrier(scene.Get(),rt,src);barrier(fx.color.Get(),read,dst);
        list->CopyResource(fx.color.Get(),scene.Get());
        barrier(fx.color.Get(),dst,read);barrier(scene.Get(),src,rt);
    }
    stamp(8);
    bind();
}
inline void Renderer::bindReflection(){
    list->SetGraphicsRootConstantBufferView(8,fx.constants);
    list->SetGraphicsRootDescriptorTable(7,textureHandle(fx.sky));
    if(fx.prepared){
        list->SetGraphicsRootDescriptorTable(5,textureHandle(fx.linearId));
        list->SetGraphicsRootDescriptorTable(6,textureHandle(fx.colorId));
    }
}

// The ocean and ponds share opaque terrain batches with the adjacent
// beach. Replay the existing geometry at EQUAL depth to restrict expensive
// work to visible water, without guessing an elevation from collision data.
inline void Renderer::drawCoast(){
    if(fx.terrain.empty() || !fx.sky)return;
    auto dest=target(),z=depthView();
    list->OMSetRenderTargets(1,&dest,FALSE,&z);
    bindReflection();
    for(auto& draw:fx.terrain){
        replay(draw);
        ++fx.coastDraws;
    }
    bind();
}
