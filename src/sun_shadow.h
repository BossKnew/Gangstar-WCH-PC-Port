#pragma once
// Cascaded shadows, after es::tex is defined. A GL name can
// change its SRV when an atlas is uploaded again, so resolve it at draw time.
static U sunAtlas(U name){
    auto t=es::tex.find(name);
    return t!=es::tex.end() && t->second.atlas==es::Texture::cutout?t->second.view:0;
}
inline void Renderer::releaseSun(){
    // beginEffects has waited for all in-flight frames. Keep the stable
    // descriptor indices, immutable pipelines and any timing samples.
    sun.depth.Reset();sun.city.Reset();sun.grid={};
    sun.sources.clear();sun.ranges.clear();sun.actors.clear();
    sun.solid.clear();sun.crowns.clear();
    report("Sun targets released");
}
inline void Renderer::setupSun(){
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,sun.size*sun.levels,sun.size,1,1,
        DXGI_FORMAT_R16_TYPELESS,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL};
    D3D12_CLEAR_VALUE clear{DXGI_FORMAT_D16_UNORM};clear.DepthStencil.Depth=1;
    sun.depth=resource(desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_HEAP_TYPE_DEFAULT,&clear);
    sun.id=view(sun.depth.Get(),DXGI_FORMAT_R16_UNORM,sun.id);
    auto handle=dsv->GetCPUDescriptorHandleForHeapStart();handle.ptr+=2*dsvStep;
    D3D12_DEPTH_STENCIL_VIEW_DESC dv{clear.Format,D3D12_DSV_DIMENSION_TEXTURE2D};
    dev->CreateDepthStencilView(sun.depth.Get(),&dv,handle);
    if(stampCapacity && sun.samples.empty())sun.samples.resize(stampCapacity);
    report("Sun depth %u x %ux%u D16 %.2f MiB",sun.levels,sun.size,sun.size,
           dev->GetResourceAllocationInfo(0,1,&desc).SizeInBytes/1048576.);
    if(sun.opaque)return;
    using namespace sceneShaders;
    D3D12_INPUT_ELEMENT_DESC layout[]={
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,12,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
    p.pRootSignature=signature.Get();p.SampleMask=~0u;p.SampleDesc.Count=1;
    p.VS=code(sunVS);p.InputLayout={layout,2};
    p.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    auto& r=p.RasterizerState;
    r.FillMode=D3D12_FILL_MODE_SOLID;r.CullMode=D3D12_CULL_MODE_NONE;r.DepthClipEnable=TRUE;
    // Two centimetres of constant offset and a slope term for roads,
    // sloped ground and walls. The depth range spans 65536 cm at D16.
    r.DepthBias=2;r.SlopeScaledDepthBias=1.65f;r.DepthBiasClamp=.002f;
    p.DSVFormat=clear.Format;
    p.DepthStencilState.DepthEnable=TRUE;p.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ALL;
    p.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_LESS;
    DX(dev->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&sun.opaque)));
    p.PS={};p.VS=code(sunActorVS);p.InputLayout.NumElements=1;
    DX(dev->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&sun.actor)));
    // Alpha cards are not opaque receivers. Keep thin, double-sided leaves
    // and rails attached, even for a card grazing the light direction.
    r.DepthBias=1;r.SlopeScaledDepthBias=1;r.DepthBiasClamp=.00035f;
    p.VS=code(sunVS);p.PS=code(sunCutout);p.InputLayout.NumElements=2;
    DX(dev->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&sun.cutout)));
    fullscreenShader(sun.showSplits,code(sunSplits),rgba);
    fullscreenShader(sun.apply,code(sunApply),rgba,Composite::multiply);
    fullscreenShader(sun.applyAO,code(sunApplyAO),rgba,Composite::multiply);
    fullscreenShader(sun.visibility,code(sunMask),DXGI_FORMAT_R8_UNORM);
    fullscreenShader(sun.test,code(testSun),DXGI_FORMAT_R8_UNORM);
    fullscreenShader(sun.showDepth,code(sunDepth),rgba);
    fullscreenShader(sun.showMask,code(sunMask),rgba);
}
inline bool Renderer::cacheSunCity(const shadowScene::Grid& g,DirectX::FXMMATRIX basis){
    using namespace DirectX;
    using namespace shadowScene;
    // Revalidate buffer ownership on every pass. Only the immutable city mesh
    // is cached. A different grid or a break in world rendering invalidates it.
    bool stale=sun.grid!=g;
    sun.sources.resize(g.count);
    for(U j=0;j<g.count;j++){
        Source part;
        if(!source(g.records+j*40,g.total,part)){sun.grid={};return false;}
        if(part!=sun.sources[j])stale=true;
        sun.sources[j]=part;
    }
    if(!stale)return true;
    sun.grid={};
    // Batches are sorted by material. In the stock city, segment 953
    // belongs to the very last batch. Check coverage independent of order.
    vector<B> covered(g.total);
    for(auto& s:sun.sources)
        for(U i=s.first;i<s.end;i++)if(exchange(covered[i],1))return false;
    if(find(covered.begin(),covered.end(),0)!=covered.end())return false;
    // Build one immutable vertex buffer for this grid. Retain per-segment
    // bounds in the light's XY plane, independent of the camera frustum.
    // A building beyond 150 m can cast into a much closer receiver tile.
    map<U,vector<Source>> groups;
    U vertices=0;
    for(auto& s:sun.sources){
        if(s.material && (s.material!=14 || !sunAtlas(s.name)))continue;
        U count=word(g.segments+(s.end-1)*28+8);
        if(count>1000000-vertices)return false;
        vertices+=count;
        groups[s.material?s.name:0].push_back(s);
    }
    if(!vertices || groups[0].empty())return false;
    static_assert(sizeof(Corner)==20);
    U bytes=vertices*sizeof(Corner),start;
    ID3D12Resource* staging;
    auto dst=upload(bytes,16,nullptr,&staging,&start);
    sun.ranges.clear();
    U first=0;
    for(auto& [name,sources]:groups)for(auto& s:sources){
        if(!visitBatch(s,g.segments,[&](U,const Bounds& box,U,const uint16_t* ids,U count){
            if(count>vertices-first)return false;
            auto low=XMVectorReplicate(1e10f),high=XMVectorNegate(low);
            for(U i=0;i<8;i++){
                auto corner=XMVectorSet((i&1?box.high:box.low)[0],(i&2?box.high:box.low)[1],
                                        (i&4?box.high:box.low)[2],1);
                auto v=XMVector3TransformCoord(corner,basis);
                low=XMVectorMin(low,v);high=XMVectorMax(high,v);
            }
            sun.ranges.push_back({name,first,count,XMVectorGetX(low),XMVectorGetY(low),
                                  XMVectorGetX(high),XMVectorGetY(high)});
            for(U i=0;i<count;i++){
                U p=s.pos+ids[i]*s.stride;
                Corner c{{number(p),number(p+4),number(p+8)}};
                if(name){c.u=number(p+20);c.v=number(p+24);}
                memcpy(dst+(first+i)*sizeof(Corner),&c,sizeof c);
            }
            first+=count;
            return true;
        }))return false;
    }
    if(first!=vertices)return false;
    D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_BUFFER,0,bytes,1,1,1,DXGI_FORMAT_UNKNOWN,
        {1,0},D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
    if(sun.city)arena->retired.push_back(move(sun.city));
    // A buffer is promoted from COMMON to COPY_DEST by CopyBufferRegion.
    sun.city=resource(desc,D3D12_RESOURCE_STATE_COMMON);
    list->CopyBufferRegion(sun.city.Get(),0,staging,start,bytes);
    barrier(sun.city.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    sun.grid=g;
    report("Sun city %u vertices, %zu ranges, %.2f MiB",vertices,sun.ranges.size(),bytes/1048576.);
    return true;
}
inline void Renderer::drawSun(){
    using namespace DirectX;
    using namespace shadowScene;
    double start=now();
    auto inverseView=XMLoadFloat4x4(&sun.inverseView);
    // The original glow has a stable horizontal offset (-621,-781) cm.
    // Its near-horizon elevation gives very long shadows. Use a fixed
    // daylight elevation for this prototype, leaving the guest sky intact.
    constexpr float x=-.621f,y=-.781f;
    auto light=XMVector3Normalize(XMVectorSet(x,y,.75f,0));
    auto basis=XMMatrixLookToLH(XMVectorZero(),XMVectorNegate(light),XMVectorSet(0,0,1,0));
    auto center=XMVector3TransformCoord(inverseView.r[3],basis);
    // 2, 5 and 15 cm per sample. Each tile keeps a guard band beyond
    // its blend interval. Depth is snapped too, with extra room sunward.
    constexpr float steps[]={2,5,15};
    static_assert(size(steps)==sun.levels);
    float cz=roundf(XMVectorGetZ(center));
    struct Light {XMFLOAT4X4 world,eye;};
    struct View {XMFLOAT4X4 eye[sun.levels];XMFLOAT4 settings;} v;
    v.settings={1.f/sun.size,1.f/15000,float(outputSize.width)/outputSize.height,0};
    Grid g{};
    U atlas=0;
    bool valid=true;
    sun.crowns.clear();sun.solid.clear();
    bool found=walk(shadowScene::manager,shadowScene::camera,[&](U node,U type){
        if(type==0x495d84){
            if(g.node || !gridInfo(node,g))valid=false;
        }
        if(type!=0x4998d4)return;
        Palm palm;
        if(!palmMesh(node,palm))return;
        // These are Y-axis-facing billboards in a Z-up world. Preserve
        // translation and scale, but orient them to the sun, not the eye.
        float world[16];memcpy(world,ptr(palm.child+0x24),64);
        float sx=hypotf(world[0],world[1]),sy=hypotf(world[4],world[5]);
        if(!(sx>0 && sy>0 && world[10]>0))return;
        float norm=hypotf(x,y);
        world[0]=-y/norm*sx;world[1]=x/norm*sx;world[4]=-x/norm*sy;world[5]=-y/norm*sy;
        Corner corners[6];
        U tx;
        if(!palmPart(palm,0,world,tx,corners))return;
        U name=word(tx+0x4c);
        if(atlas && name!=atlas)return;
        atlas=name;
        sun.crowns.insert(sun.crowns.end(),corners,corners+6);
        if(palmPart(palm,1,world,tx,corners))sun.solid.insert(sun.solid.end(),corners,corners+6);
    });
    auto old=sun.city.Get();
    if(!found || !valid || !g.node || !cacheSunCity(g,basis)){
        sun.grid={};return;
    }
    // The caster can leave the screen before the receiver. Let the light
    // tiles clip the geometry and the receiver shader apply its 150 m fade.
    // No old poses survive a camera cut, despawn or reuse of a pool slot.
    U extraBodies=0,treeVertices=U(sun.solid.size());
    if(!sun.staticOnly)vehicleBodies(w(guest::objectManager),[&](U node,U name,U stream,U pos,U indices,U count){
        auto texture=es::tex.find(name);
        if(texture==es::tex.end() || texture->second.atlas!=es::Texture::vehicles)return;
        // Several cars can share indices. During door animation the engine
        // temporarily replaces the instance stream with skinning scratch.
        for(auto& a:sun.actors)if(stream?a.bodyStream==stream:a.bodyIndices==indices)return;
        float world[16];memcpy(world,ptr(node+0x24),sizeof world);
        auto ids=reinterpret_cast<const uint16_t*>(ptr(indices));
        auto first=sun.solid.size();
        for(U i=0;i<count;i++){
            if(ids[i]>=count){sun.solid.resize(first);return;}
            U p=pos+32*ids[i];
            Point v=transform(world,{number(p),number(p+4),number(p+8)});
            if(!sane(v)){sun.solid.resize(first);return;}
            sun.solid.push_back({v});
        }
        ++extraBodies;
    });
    auto cornerBuffer=[&](const vector<Corner>& data){
        D3D12_VERTEX_BUFFER_VIEW vb{0,U(data.size()*sizeof(Corner)),sizeof(Corner)};
        if(!data.empty())memcpy(upload(vb.SizeInBytes,16,&vb.BufferLocation),data.data(),vb.SizeInBytes);
        return vb;
    };
    auto solid=cornerBuffer(sun.solid),crowns=cornerBuffer(sun.crowns);
    auto* stats=frame<sun.samples.size()?&sun.samples[frame]:nullptr;
    constexpr auto read=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,z=D3D12_RESOURCE_STATE_DEPTH_WRITE;
    auto handle=dsv->GetCPUDescriptorHandleForHeapStart();handle.ptr+=2*dsvStep;
    stamp(11);
    barrier(sun.depth.Get(),read,z);
    list->OMSetRenderTargets(0,nullptr,FALSE,&handle);
    list->ClearDepthStencilView(handle,D3D12_CLEAR_FLAG_DEPTH,1,0,0,nullptr);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    auto draw=[&](U name,U first,U n){
        if(!n)return;
        if(name){
            U id=sunAtlas(name);
            if(!id)return;
            useTexture(0,id,3);
        }
        list->SetPipelineState(name?sun.cutout.Get():sun.opaque.Get());
        list->DrawInstanced(n,1,first,0);
    };
    D3D12_VERTEX_BUFFER_VIEW city{sun.city->GetGPUVirtualAddress(),U(sun.city->GetDesc().Width),sizeof(Corner)};
    for(U i=0;i<sun.levels;i++){
        float step=steps[i],half=step*sun.size*.5f;
        float cx=roundf(XMVectorGetX(center)/step)*step,cy=roundf(XMVectorGetY(center)/step)*step;
        auto projection=basis*XMMatrixTranslation(-cx,-cy,40960-cz)*
                        XMMatrixOrthographicLH(half*2,half*2,0,65536);
        Light cascade;
        XMStoreFloat4x4(&cascade.world,projection);
        XMStoreFloat4x4(&cascade.eye,inverseView*projection);
        v.eye[i]=cascade.eye;
        Q address;
        memcpy(upload(sizeof cascade,256,&address),&cascade,sizeof cascade);
        list->SetGraphicsRootConstantBufferView(0,address);
        D3D12_VIEWPORT viewport{float(i*sun.size),0,float(sun.size),float(sun.size),0,1};
        D3D12_RECT rect{LONG(i*sun.size),0,LONG((i+1)*sun.size),LONG(sun.size)};
        list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
        list->IASetVertexBuffers(0,1,&city);
        U texture=0,first=0,count=0,vertices=0;
        for(auto& r:sun.ranges){
            if(r.x1<cx-half || r.x0>cx+half || r.y1<cy-half || r.y0>cy+half)continue;
            if(r.texture!=texture || first+count!=r.first){
                draw(texture,first,count);
                first=r.first;count=0;texture=r.texture;
            }
            count+=r.count;vertices+=r.count;
        }
        draw(texture,first,count);
        if(solid.SizeInBytes){
            list->IASetVertexBuffers(0,1,&solid);
            draw(0,0,U(sun.solid.size()));
        }
        if(crowns.SizeInBytes){
            list->IASetVertexBuffers(0,1,&crowns);
            draw(atlas,0,U(sun.crowns.size()));
        }
        list->SetPipelineState(sun.actor.Get());
        for(auto& actor:sun.actors){
            list->IASetVertexBuffers(0,1,&actor.vertices);
            list->IASetIndexBuffer(&actor.indices);
            list->SetGraphicsRootConstantBufferView(8,actor.model);
            list->DrawIndexedInstanced(actor.count,1,0,actor.base,0);
        }
        if(stats){
            stats->cellX[i]=int(cx/step);stats->cellY[i]=int(cy/step);
            stats->cityVertices[i]=vertices;
        }
    }
    list->OMSetRenderTargets(0,nullptr,FALSE,nullptr);
    barrier(sun.depth.Get(),z,read);
    stamp(12);
    memcpy(upload(sizeof v,256,&sun.constants),&v,sizeof v);
    if(stats){
        auto& s=*stats;
        s.cpu=1000*(now()-start);s.palms=U(sun.crowns.size()/6);s.rebuild=old!=sun.city.Get();
        s.extraBodies=extraBodies;s.cars=extraBodies;s.actorBytes=(U(sun.solid.size())-treeVertices)*sizeof(Corner);
        for(auto& actor:sun.actors){
            if(actor.person)++s.people;else ++s.cars;
            s.actorBytes+=actor.vertices.SizeInBytes+actor.indices.SizeInBytes;
        }
        // Diagnostic only. This is the glow's position field, not the
        // scene-node transform. Never drive the shadow matrix from the flare.
        U glow=w(0x4a3b80);
        if(readable(glow,0x64) && word(glow)==0x476d98)
            for(U i=0;i<3;i++)s.glow[i]=number(glow+0x58+4*i)-XMVectorGetByIndex(inverseView.r[3],i);
    }

}
inline void Renderer::applySun(bool inspect){
    constexpr auto read=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,rt=D3D12_RESOURCE_STATE_RENDER_TARGET;
    list->SetGraphicsRootConstantBufferView(0,sun.constants);
    list->SetGraphicsRootConstantBufferView(8,fx.constants);
    barrier(fx.receiver.Get(),rt,read);
    list->SetGraphicsRootDescriptorTable(2,textureHandle(fx.receiverId));
    list->SetGraphicsRootDescriptorTable(5,textureHandle(fx.linearId));
    list->SetGraphicsRootDescriptorTable(6,textureHandle(sun.id));
    if(inspect){
        auto* state=sun.mode==2?sun.showDepth.Get():sun.mode==3?sun.showMask.Get():sun.showSplits.Get();
        fullscreenPass(state,0,target(),outputSize);
    }else{
        // Share the same filtered visibility with GI, including odd-sized XeSS inputs.
        barrier(fx.visibility.Get(),read,rt);
        fullscreenPass(fx.visualize>=5?sun.test.Get():sun.visibility.Get(),0,colorHandle(visibilityRT),internal);
        barrier(fx.visibility.Get(),rt,read);
        if(!fx.visualize){
            if(fx.ao)list->SetGraphicsRootDescriptorTable(6,textureHandle(fx.filteredId));
            fullscreenPass(fx.ao?sun.applyAO.Get():sun.apply.Get(),fx.visibilityId,target(),internal);
        }
    }
    barrier(fx.receiver.Get(),read,rt);
}
