#pragma once
#include "dx12.h"
#include <GL/gl.h> // enum values only. No OpenGL driver calls.
namespace es {
struct Matrix {
    float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    Matrix operator*(const Matrix& b)const{
        Matrix p;
        for(U j=0;j<4;j++)for(U i=0;i<4;i++){
            float v=0;for(U k=0;k<4;k++)v+=m[i+4*k]*b.m[k+4*j];p.m[i+4*j]=v;
        }
        return p;
    }
};
using Vec=array<float,4>;
static Vec transform(const Matrix& a,Vec b){
    Vec p{};for(U i=0;i<4;i++)for(U j=0;j<4;j++)p[i]+=a.m[i+4*j]*b[j];return p;
}
struct Light{Vec position{0,0,1,0},diffuse{},ambient{},atten{1,0,0,0};};
struct Constants {
    Matrix model,projection,texture[2];
    Vec ambient{.2f,.2f,.2f,1},emission{},diffuse{.8f,.8f,.8f,1},global{.2f,.2f,.2f,1};
    Vec fogColor{},fog{0,1,1,0},opts{},control{};
    Light lights[8];
    WorldSettings::HazeCurve haze{};
    TemporalHistory::Matrix previousClip{};
    Vec jitterBias{},pixels{};
} constants;
static_assert(sizeof(Constants)==1008);
struct Vertex{float xyz[3];U color;float norm[3],uv[2],uv1[2];};
static_assert(sizeof(Vertex)==44);
static map<U,vector<B>> vbos;
struct Array {
    U size=4,type=GL_FLOAT,stride=0,address=0,vbo=0;
    bool enabled=false;
    size_t bytes()const{return type==GL_FLOAT||type==0x140c?4:type==GL_SHORT||type==GL_UNSIGNED_SHORT?2:1;}
    size_t pitch()const{return stride?stride:bytes()*size;}
    const B* data(U hi)const{
        if(!enabled)return nullptr;
        if(!size || size>4)fail("Vertex component count %u",size);
        // Keep the range check and the per-vertex offsets in host address width.
        const size_t end=address+hi*pitch()+bytes()*size;
        if(!vbo){
            if(end>(Q(1)<<32))fail("Vertex array exceeds guest address space");
            return ptr(address);
        }
        auto& buf=vbos[vbo];
        if(end>buf.size())fail("VBO %u range %u/%zu",vbo,hi,buf.size());
        return buf.data()+address;
    }
    void read(float* dest,const B* p,U i,U n,bool normalize=false)const{
        p+=i*pitch();n=min(n,size);
        if(type==GL_FLOAT){memcpy(dest,p,4*n);return;}
        for(U j=0;j<n;j++){
            switch(type){
            case GL_SHORT:dest[j]=((short*)p)[j]*(normalize?1.f/32767:1);break;
            case GL_BYTE:dest[j]=((int8_t*)p)[j]*(normalize?1.f/127:1);break;
            case GL_UNSIGNED_BYTE:dest[j]=p[j]*(normalize?1.f/255:1);break;
            case 0x140c:dest[j]=((int*)p)[j]/65536.f;break;
            default:fail("vertex type %x",type);
            }
        }
    }
};
struct Texture {
    enum Atlas {other,vehicles,props,ground00,ground03,cutout,characters} atlas=other;
    // GL names change on a reload. Identify the decoded 3.1.2 atlases,
    // then further restrict by vertex layout, draw state and UV region.
    static Atlas identify(const B* rgba,U width,U height,U pitch){
        if(width!=height || (width!=512 && width!=1024))return other;
        U hash=2166136261u;
        for(U i=0;i<128;i++){
            U pos=(i*15485863u)%(width*height),pixel;
            memcpy(&pixel,rgba+(pos/width)*pitch+(pos%width)*4,4);
            hash=(hash^pixel)*16777619u;
        }
        if(width==512){
            if(hash==0xdda593f3)return cutout; // props_alpha_01
            return hash==0x159e15ac?props:other; // props_alpha_02 includes water and shadows
        }
        switch(hash){
        case 0xf7934be4:return cutout; // props_alpha, including rails and shrubs
        case 0x29e6bef7:return characters; // char_all
        case 0xb191579f:return ground00;
        case 0xe7b3922f:return ground03;
        case 0x2f8bf5d4:case 0x19dcee3b:case 0xd3eb0d1c:case 0x25b3433c:case 0x7a80cca3:return vehicles;
        default:return other;
        }
    }
    Resource gpu;
    U width=0,height=0,levels=0,view=0;
    U glyphCache=0,glyphScale=0;
    U minFilter=GL_NEAREST_MIPMAP_LINEAR,magFilter=GL_LINEAR,wrapS=GL_REPEAT,wrapT=GL_REPEAT;
    U sampler()const{
        return (minFilter&1)|((magFilter&1)<<1)|((minFilter>=0x2702)?4:0)|
            (wrapS!=GL_REPEAT?8:0)|(wrapT!=GL_REPEAT?16:0)|(minFilter>=0x2700?32:0);
    }
    void retire(){
        atlas=other;
        if(gpu){dx.arena->retired.push_back(move(gpu));dx.arena->ids.push_back(view);view=0;}
        glyphCache=glyphScale=0;
    }
    // 2/3/4/6 texels per logical pixel, about 1.6 per output pixel. Integer
    // factors keep each cache cell and its gutter aligned at all four sizes.
    static U fontScale(){return clamp(outputSize.width/640,1u,6u);}
    void copyRegion(ID3D12Resource* staging,U start,DXGI_FORMAT format,U level,
                    U x,U y,U wid,U h,U pitch){
        auto* tex=gpu.Get();
        dx.barrier(tex,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION src{staging,D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT},
            dst{tex,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        src.PlacedFootprint={start,{format,wid,h,1,pitch}};dst.SubresourceIndex=level;
        dx.list->CopyTextureRegion(&dst,x,y,0,&src,nullptr);
        dx.barrier(tex,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    void uploadGlyphs(U cache,glyphs::Atlas& a){
        U scale=fontScale();
        auto rect=glyphs::render(a,scale);
        U pitch=a.width*scale,h=a.height*scale;
        if(glyphScale!=scale || glyphCache!=cache){
            retire();
            glyphScale=scale;glyphCache=cache;
            D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,pitch,h,1,1,DXGI_FORMAT_R8_UNORM,
                {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN};
            gpu=dx.resource(desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            constexpr U one=D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1;
            view=dx.view(gpu.Get(),desc.Format,0,D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(one,one,one,0));
            rect={0,0,pitch,h};
        }
        if(rect.x>=rect.right || rect.y>=rect.bottom)return;
        U wid=rect.right-rect.x,rows=rect.bottom-rect.y,rowPitch=(wid+255)&~255u;
        ID3D12Resource* staging;U start;
        auto pixels=dx.upload(rowPitch*rows,512,nullptr,&staging,&start);
        for(U y=0;y<rows;++y)
            memcpy(pixels+y*rowPitch,a.alpha.data()+(y+rect.y)*pitch+rect.x,wid);
        copyRegion(staging,start,DXGI_FORMAT_R8_UNORM,0,rect.x,rect.y,wid,rows,rowPitch);
    }
    void image(U level,U x,U y,U wid,U h,U format,U type,U address,bool sub){
        if(!wid||!h)return;
        dx.flushCutoutEdges();
        if(type!=GL_UNSIGNED_BYTE || (format!=GL_RGBA && format!=GL_ALPHA && format!=GL_RGB && format!=GL_LUMINANCE && format!=GL_LUMINANCE_ALPHA))
            fail("Unsupported texture %x / %x",format,type);
        // Only a full unlock of the exact alpha buffer recorded by gameswf.
        // Leave other GL_ALPHA textures (including bitmap UI) untouched.
        if(!level && !x && !y && format==GL_ALPHA && sub && wid==width && h==height){
            for(auto& [key,a]:glyphs::atlases){
                if(address==a.address && wid==a.width && h==a.height){
                    uploadGlyphs(key,a);
                    return;
                }
            }
        }
        U fw=wid<<level,fh=h<<level;
        if(glyphCache || (!sub && (!gpu || max(1u,width>>level)!=wid || max(1u,height>>level)!=h))){
            if(sub){fw=width;fh=height;}
            retire();width=fw;height=fh;levels=bit_width(max(width,height));
            D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,UINT16(levels),rgba,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN};
            gpu=dx.resource(desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);view=dx.view(gpu.Get());++textures;
        }
        if(!gpu || level>=levels || x+wid>max(1u,width>>level) || y+h>max(1u,height>>level))fail("Bad texture region %ux%u",wid,h);
        U pitch=(wid*4+255)&~255;
        ID3D12Resource* staging;U start;
        auto pixels=dx.upload(pitch*h,512,nullptr,&staging,&start);
        const B* src=ptr(address);
        for(U j=0;j<h;j++){
            U* dst=(U*)(pixels+j*pitch);
            if(!src){memset(dst,0,wid*4);continue;}
            if(format==GL_RGBA){memcpy(dst,src,wid*4);src+=wid*4;continue;}
            for(U i=0;i<wid;i++){
                if(format==GL_ALPHA)dst[i]=0xffffff|(U(*src++)<<24);
                else if(format==GL_RGB){dst[i]=src[0]|(src[1]<<8)|(src[2]<<16)|0xff000000;src+=3;}
                else{dst[i]=0x010101*(*src++);dst[i]|=format==GL_LUMINANCE_ALPHA?(U(*src++)<<24):0xff000000;}
            }
        }
        if(!level){
            if(sub)atlas=other;
            else if(format==GL_RGBA && address)atlas=identify(ptr(address),wid,h,wid*4);
            else atlas=identify(pixels,wid,h,pitch);
        }
        copyRegion(staging,start,rgba,level,x,y,wid,h,pitch);
    }
};
static map<U,Texture> tex;
static U nextTexture=0,nextBuffer=0,bound[2]{},active=0,client=0,vbo=0,ibo=0;
static U env[2]={GL_MODULATE,GL_MODULATE};
static bool textured[2]{},cap[65536]{};
static Array pos,col,norm,uv[2];
// Most of the city is already a single D3D-compatible interleaved stream.
// Check all attributes per draw. The guest also reuses these addresses for
// dynamic meshes, so upload the current bytes instead of caching by pointer.
static constexpr U cityStride=28;
static bool packedCityLayout(){
    auto field=[](const Array& a,U offset,U size,U type){
        return a.enabled && a.type==type && a.size==size && a.pitch()==cityStride &&
               a.vbo==pos.vbo && a.address==pos.address+offset;
    };
    return !cap[GL_LIGHTING] && !textured[1] && !uv[1].enabled &&
        field(pos,0,3,GL_FLOAT) && field(norm,12,3,GL_BYTE) &&
        field(col,16,4,GL_UNSIGNED_BYTE) && field(uv[0],20,2,GL_FLOAT);
}
static U mat=GL_MODELVIEW,rgbaColor=0xffffffff,alphaFunc=GL_ALWAYS,fogMode=GL_EXP,ref=0;
static vector<Matrix> matrixStacks[4];
static Matrix& matrix(){
    return mat==GL_PROJECTION?constants.projection:mat==GL_TEXTURE?constants.texture[active]:constants.model;
}
static auto& stackM(){return matrixStacks[mat==GL_PROJECTION?1:mat==GL_TEXTURE?2+active:0];}
static Vec clearColor{},normal{0,0,1,0};
static float clearDepth=1;
static U clearStencil=0;
static Pipeline pipeState;
static array<int,4> viewport={0,0,1024,600},scissor=viewport;
static float minZ=0,maxZ=1;
static D3D12_RECT clip(){
    auto s=dx.hud?outputSize:renderSize;
    if(!cap[GL_SCISSOR_TEST])return {0,0,LONG(s.width),LONG(s.height)};
    auto [x,y,w,h]=scissor;
    auto X=[&](int v){return LONG(clamp(v,0,1024)*s.width/1024);};
    auto Y=[&](int v){return LONG(clamp(600-v,0,600)*s.height/600);};
    return {X(x),Y(y+h),X(x+w),Y(y)};
}
static map<array<U,3>,Q> stats;
static void record(U id,U a=0,U b=0){++stats[{id,a,b}];}
static bool waterMesh(const B* stream,U num,U stride){
    // A horizontal surface within the water tile of props_alpha_02.
    // Other atlas regions include decals, fences, tree foliage and shadows.
    for(U i=0;i<num;i++){
        float st[2];memcpy(st,stream+i*stride+(stride==cityStride?20:28),8);
        if(st[0]<.38f || st[0]>.618f || st[1]<.017f || st[1]>.246f)return false;
        if(stride==cityStride){
            if(int8_t(stream[i*stride+14])<125)return false;
        }else if(reinterpret_cast<const Vertex*>(stream)[i].norm[2]<.98f)return false;
    }
    return num>=3;
}
static void saveStats(const fs::path& p){
    FILE* f=_wfopen(p.c_str(),L"wb");if(!f)return;
    fprintf(f,"operation,arg0,arg1,count\n");
    const char* extra[]={"drawMinMag","drawWrapST","drawEnabled","drawTextureMode","drawPrimitive","drawViewport","passTriangles","drawFogRange","drawHaze","drawAnisotropy"};
    for(auto& [k,v]:stats)fprintf(f,"%s,0x%x,0x%x,%llu\n",k[0]<I_count?importNames[k[0]]:extra[k[0]-I_count],k[1],k[2],v);
    fclose(f);
}
static void draw(U mode,U first,U count,U indexType,U indices){
    if(!count || !pos.enabled)return;
    D3D12_RECT rect=clip();
    if(rect.right<=rect.left || rect.bottom<=rect.top)return;
    if(count>2000000)fail("Index count %u",count);
    if(!indexType && first>UINT32_MAX-count)fail("Vertex range %u + %u",first,count);
    Pipeline p=pipeState;
    if(!cap[GL_BLEND]){p.src=1;p.dst=0;}
    if(!cap[GL_CULL_FACE])p.cull=1;
    if(!cap[GL_DEPTH_TEST])p.depth=0;
    if(!cap[GL_STENCIL_TEST])p.stencil=0;
    if(!cap[GL_POLYGON_OFFSET_FILL])p.bias=0,p.slope=0;
    bool fan=mode==GL_TRIANGLE_FAN,loop=mode==GL_LINE_LOOP;
    if(fan && count<3)return;
    U n=fan?(count-2)*3:loop?count+1:count;
    D3D12_PRIMITIVE_TOPOLOGY topology;
    switch(mode){
    case GL_POINTS:p.type=1;topology=D3D_PRIMITIVE_TOPOLOGY_POINTLIST;break;
    case GL_LINES:p.type=2;topology=D3D_PRIMITIVE_TOPOLOGY_LINELIST;break;
    case GL_LINE_LOOP:case GL_LINE_STRIP:p.type=2;topology=D3D_PRIMITIVE_TOPOLOGY_LINESTRIP;break;
    case GL_TRIANGLE_STRIP:topology=D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;break;
    default:topology=D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;break;
    }
    const B* idx=nullptr;
    if(indexType){
        if(ibo){
            auto& buf=vbos[ibo];if(Q(indices)+count*(indexType==GL_UNSIGNED_BYTE?1:2)>buf.size())fail("IBO bounds");
            idx=buf.data()+indices;
        }else idx=ptr(indices);
        if(!idx || (indexType!=GL_UNSIGNED_BYTE && indexType!=GL_UNSIGNED_SHORT))fail("Index format %x",indexType);
    }
    U lo=~0u,hi=0;Q ia,va,ca;
    const bool shortIndices=indexType==GL_UNSIGNED_SHORT && !fan && !loop;
    if(shortIndices){
        const auto* src=reinterpret_cast<const uint16_t*>(idx);
        auto [minIndex,maxIndex]=minmax_element(src,src+n);
        lo=*minIndex;hi=*maxIndex;
        memcpy(dx.upload(n*2,4,&ia),src,n*2);
    }else{
        auto at=[&](U j)->U{return idx?(indexType==GL_UNSIGNED_SHORT?((uint16_t*)idx)[j]:idx[j]):first+j;};
        auto* ii=(U*)dx.upload(n*4,4,&ia);
        for(U j=0;j<n;j++){
            U k=fan?(j%3?j/3+j%3:0):(loop && j==count?0:j);
            U i=at(k);lo=min(i,lo);hi=max(i,hi);ii[j]=i;
        }
    }
    U num=hi-lo+1;
    auto* vp=pos.data(hi);auto* cp=col.data(hi);auto* np=norm.data(hi);
    auto* uvp=uv[0].data(hi);auto* uvq=uv[1].data(hi);
    if(!vp)fail("Null vertex array");
    p.packedCity=packedCityLayout();
    const U stride=p.packedCity?cityStride:sizeof(Vertex);
    const size_t vertexBytes=size_t(num)*stride;
    if(vertexBytes>Renderer::uploadBytes)fail("Vertex upload too large: %zu",vertexBytes);
    auto* stream=dx.upload(U(vertexBytes),16,&va);
    if(p.packedCity){
        memcpy(stream,vp+size_t(lo)*stride,vertexBytes);
    }else for(U i=lo;i<=hi;i++){
        Vertex v{};v.color=rgbaColor;
        pos.read(v.xyz,vp,i,3);
        if(cp){
            if(col.type==GL_UNSIGNED_BYTE)v.color=*(U*)(cp+i*col.pitch());
            else{
                float color[4]={1,1,1,1};col.read(color,cp,i,4,true);v.color=0;
                for(U k=0;k<4;k++)v.color|=U(clamp(color[k],0.f,1.f)*255+.5f)<<(8*k);
            }
        }
        if(np)norm.read(v.norm,np,i,3,true);else memcpy(v.norm,normal.data(),12);
        if(uvp)uv[0].read(v.uv,uvp,i,2);
        if(uvq)uv[1].read(v.uv1,uvq,i,2);
        reinterpret_cast<Vertex*>(stream)[i-lo]=v;
    }
    auto cmd=dx.list.Get();
    // The game sorts whole batches. At the pond both the near and far
    // railings are in one batch, with shrubs between them in another.
    constexpr U combineMode=0x8570; // GL_COMBINE uses the texture's alpha here.
    const bool cutout=!dx.hud && mode==GL_TRIANGLES && constants.projection.m[11]==1 &&
        p.depth==GL_LEQUAL && !p.write && !p.stencil && (p.mask&7)==7 &&
        p.src==GL_SRC_ALPHA && p.dst==GL_ONE_MINUS_SRC_ALPHA && !cap[GL_ALPHA_TEST] &&
        textured[0] && uvp && !textured[1] && env[0]==combineMode && tex[bound[0]].atlas==Texture::cutout;
#ifdef WCH_SHADOW_AUDIT
    if(!dx.hud && mode==GL_TRIANGLES && constants.projection.m[11]==1 && shortIndices)
        shadowAudit::draw(pos.address,ibo?0:indices,p.packedCity,cutout,bound[0],(const uint16_t*)idx,n,
                          (const Vertex*)stream,lo,constants.model.m,constants.projection.m,dx.fx.prepared);
#endif
    if(!cutout)dx.flushCutoutEdges();
    bool coast=false,terrain=false;
    auto& fx=dx.fx;
    if((fx.ao || fx.reflection || fx.runGI || shadowScene::active) && !dx.hud && !dx.useFullScene() && constants.projection.m[11]==1 &&
       viewport==array<int,4>{0,0,1024,600} && p.type==3){
        if(!fx.tried && p.depth && p.write && maxZ>minZ){
            if(!dx.captureEffects(constants.projection.m,minZ,maxZ)){
                if(!fx.invalid++)report("FX invalid camera or depth range, skipping frame");
            }else if(fx.reflection){
                auto sky=tex.find(viewDistance::skyName());
                if(sky!=tex.end())fx.sky=sky->second.view;
            }
        }
        if(fx.constants && textured[0]){
            auto& t=tex[bound[0]];
            if(!fx.prepared && !p.write && !cap[GL_BLEND] && viewDistance::skyTexture(bound[0])){
                fx.sky=t.view;
                dx.prepareEffects();
                coast=true;
            }else if(fx.reflection && fx.sky && t.view && np && uvp){
                if(!fx.prepared && p.depth && p.write && p.packedCity && mode==GL_TRIANGLES &&
                   (t.atlas==Texture::ground00 || t.atlas==Texture::ground03)){
                    terrain=true;
                }else if(!fx.prepared && p.depth && p.write && !p.packedCity && num==n &&
                   t.atlas==Texture::vehicles && !cap[GL_BLEND]){
                    p.surface=1;++fx.carDraws;
                }else if(fx.prepared && !p.write && p.src==GL_SRC_ALPHA && p.dst==GL_ONE_MINUS_SRC_ALPHA &&
                         t.atlas==Texture::props &&
                         waterMesh(p.packedCity?vp+size_t(lo)*stride:stream,num,stride)){
                    p.surface=2;++fx.waterDraws;
                }
                if(p.surface)dx.bindReflection();
            }
        }
    }
    // Only perspective geometry. Orthographic overlays can precede the HUD hook.
    const U sceneAf=(!dx.hud && constants.projection.m[11]!=0.f)?worldSettings.anisotropyIndex():0;
    U primaryAf=0;
    for(U i=0;i<2;i++){
        auto& t=tex[bound[i]];
        bool use=textured[i] && t.view;
        constants.opts[i]=use?float(env[i]):0;
        // A resize doesn't necessarily cause a new glyph upload.
        if(use && t.glyphCache && t.glyphScale!=Texture::fontScale()){
            auto it=glyphs::atlases.find(t.glyphCache);
            if(it!=glyphs::atlases.end())t.uploadGlyphs(it->first,it->second);
        }
        const U sampler=t.sampler();
        const U af=use && (sampler&3)==3?sceneAf:0; // preserve point min or mag filtering
        if(!i)primaryAf=af;
        dx.useTexture(i,use?t.view:0,sampler,af);
        if(verbose && use){
            record(I_count,t.minFilter,t.magFilter);record(I_count+1,t.wrapS,t.wrapT);
            record(I_count+3,i,env[i]);
            record(I_count+9,WorldSettings::anisotropyLevels[af],dx.hud);
        }
    }
    constants.opts[2]=cap[GL_LIGHTING];constants.control[0]=cap[GL_COLOR_MATERIAL];
    constants.control[1]=cap[GL_ALPHA_TEST]?float(alphaFunc):0;
    constants.fog[3]=cap[GL_FOG]?float(fogMode):0;
    for(U i=0;i<8;i++)constants.lights[i].atten[3]=cap[GL_LIGHT0+i];
    const float fogEnd=cap[GL_FOG] && fogMode==GL_LINEAR ? viewDistance::fogEnd(constants.fog[1]) : constants.fog[1];
    // Only the world and its painted skyline receive additional haze.
    constants.haze={};
    constants.control[2]=constants.control[3]=0;
    const auto& haze=worldSettings.effectiveHaze().curve;
    if(haze.opacity>0 && viewDistance::camera && !dx.hud){
        const bool city=cap[GL_FOG] && fogMode==GL_LINEAR && constants.fog[1]==28000.f;
        const bool sky=!cap[GL_FOG] && !p.write && !cap[GL_BLEND] && textured[0] && viewDistance::skyTexture(bound[0]);
        if(city || sky){
            constants.haze=haze;
            constants.control[2]=p.dst==GL_ONE; // additive light
            constants.control[3]=sky;
        }
    }
    Constants params=constants;
    params.fog[1]=fogEnd;
    if(cutout){
        // The rails use alpha just below 1. Depth and motion follow their
        // solid interiors. Keep the guest's alpha test and depth mask intact.
        params.opts[3]=.9f;
        params.control[1]=GL_GEQUAL;
        p.write=1;
    }
    if(dx.temporal && !dx.hud){
        p.aux=2; // keep the underlying vectors on translucent and 2D draws
        if(constants.projection.m[11]!=0 && dx.history.capture(constants.projection.m)){
            auto& h=dx.history;
            const float width=float(renderSize.width),height=float(renderSize.height);
            params.jitterBias={2*h.jitter[0]/width,-2*h.jitter[1]/height,dx.mipBias,0};
            if((p.depth && p.write) || viewDistance::skyTexture(bound[0])){
                p.aux=1;
                params.pixels={width*.5f,-height*.5f,0,0};
                h.motion({pos.vbo,pos.address,lo,num,bound[0],count},constants.model.m,params.previousClip);
            }
        }
    }
    p.diffuse=fx.runGI && dx.writingMaterials();
    p.receiver=dx.sun.eye && dx.writingMaterials();
    if(p.diffuse || p.receiver){
        // Match the actual depth winner, including excluded materials. A
        // zero weight prevents the surface behind it from leaking light.
        float kind=0;
        if(p.depth && p.write && p.type==3 && constants.projection.m[11]==1 && !cap[GL_BLEND] &&
           textured[0] && uvp && np && (p.mask&7)==7){
            auto& t=tex[bound[0]];
            if(t.view && !t.glyphCache && !viewDistance::skyTexture(bound[0])){
                kind=1;
                if(t.atlas==Texture::vehicles)kind=(!p.packedCity && num==n)?2.f:3.f;
                else if(t.atlas==Texture::ground00)kind=4;
                else if(t.atlas==Texture::ground03)kind=5;
            }
        }
        params.pixels[2]=kind;
    }
    if(verbose){
        record(I_count+4,mode,dx.hud);
        record(I_count+5,viewport[2],viewport[3]);
        for(U k:{GL_ALPHA_TEST,GL_BLEND,GL_CULL_FACE,GL_DEPTH_TEST,GL_STENCIL_TEST,GL_LIGHTING,GL_FOG,GL_LINE_SMOOTH,GL_POINT_SMOOTH,0x809D,GL_POLYGON_OFFSET_FILL,GL_SCISSOR_TEST})
            if(cap[k])record(I_count+2,k,dx.hud);
        if(cap[GL_FOG])record(I_count+7,U(constants.fog[0]),U(fogEnd));
        if(constants.haze.opacity>0)
            record(I_count+8,U(lroundf(haze.opacity*100)),constants.control[3]>0);
    }
    auto [x,y,width,height]=viewport;
    auto size=dx.hud?outputSize:renderSize;
    float sx=float(size.width)/1024,sy=float(size.height)/600;
    D3D12_VIEWPORT screen{x*sx,(600-y-height)*sy,width*sx,height*sy,minZ,maxZ};
    if(terrain)params.pixels[3]=tex[bound[0]].atlas==Texture::ground03?1.f:0.f;
    memcpy(dx.upload(sizeof(params),256,&ca),&params,sizeof(params));
    cmd->RSSetViewports(1,&screen);cmd->RSSetScissorRects(1,&rect);
    cmd->SetPipelineState(dx.pipeline(p));cmd->OMSetStencilRef(ref);
    cmd->SetGraphicsRootConstantBufferView(0,ca);
    D3D12_VERTEX_BUFFER_VIEW vb{va,U(vertexBytes),stride};
    D3D12_INDEX_BUFFER_VIEW ib{ia,n*(shortIndices?2u:4u),shortIndices?DXGI_FORMAT_R16_UINT:DXGI_FORMAT_R32_UINT};
    if(dx.sun.eye && !fx.prepared && !dx.sun.staticOnly && !dx.hud && mode==GL_TRIANGLES &&
       shortIndices && !p.packedCity && p.depth==GL_LEQUAL && p.write && !p.stencil && (p.mask&7)==7 &&
       !cap[GL_BLEND] && !cap[GL_ALPHA_TEST] && textured[0] && uvp && constants.projection.m[11]==1 &&
       viewport==array<int,4>{0,0,1024,600}){
        const auto atlas=tex[bound[0]].atlas;
        // Skinned characters and car bodies have 24-byte input vertices.
        // World-space wheel batches use the same car atlases at stride 36.
        bool person=atlas==Texture::characters && pos.pitch()==24;
        bool body=atlas==Texture::vehicles && pos.pitch()==24;
        if(person || body || (atlas==Texture::vehicles && pos.pitch()==36))
            dx.sun.actors.push_back({vb,ib,ca,n,-int(lo),person,body?pos.address:0,body?indices:0});
    }
    if(terrain){
        const auto& t=tex[bound[0]];
        Pipeline overlay=p;
        overlay.surface=3;overlay.aux=0;overlay.mask=7;overlay.diffuse=overlay.receiver=false;
        overlay.depth=GL_EQUAL;overlay.write=0;overlay.stencil=0;
        overlay.src=GL_SRC_ALPHA;overlay.dst=GL_ONE_MINUS_SRC_ALPHA;
        fx.terrain.push_back({overlay,vb,ib,screen,rect,ca,n,t.view,t.sampler(),-int(lo)});
    }
    if(cutout){
        // Blend filtered edges once, in guest order, after all solid texels
        // in this run have established the nearest visible layer.
        const auto& t=tex[bound[0]];
        Pipeline edge=p;
        edge.write=0;
        if(edge.aux)edge.aux=2;
        params.control[1]=GL_LESS;
        Q edgeConstants;
        memcpy(dx.upload(sizeof(params),256,&edgeConstants),&params,sizeof(params));
        dx.cutoutEdges.push_back({edge,vb,ib,screen,rect,edgeConstants,n,t.view,t.sampler(),-int(lo),primaryAf});
    }
    cmd->IASetPrimitiveTopology(topology);cmd->IASetVertexBuffers(0,1,&vb);cmd->IASetIndexBuffer(&ib);
    cmd->DrawIndexedInstanced(n,1,0,-int(lo),0);
    if(coast){dx.stamp(9);if(fx.reflection)dx.drawCoast();dx.stamp(10);}
    ++draws;
    if(p.type==3)triangles+=mode==GL_TRIANGLE_STRIP?n-2:n/3;
}
static U get(U a){
    switch(a){
    case 0x84e0:return 0x84c0+active;
    case 0x84e1:return 0x84c0+client;
    case 0x84e2:return 2;
    case GL_MAX_LIGHTS:return 8;
    case GL_MAX_TEXTURE_SIZE:return 8192;
    case 0x8894:return vbo;case 0x8895:return ibo;
    case GL_TEXTURE_BINDING_2D:return bound[active];
    case GL_TEXTURE_2D:return textured[active];
    case GL_BLEND_SRC:return pipeState.src;case GL_BLEND_DST:return pipeState.dst;
    case GL_VERTEX_ARRAY_POINTER:return pos.address;
    case GL_VERTEX_ARRAY_SIZE:return pos.size;
    case GL_VERTEX_ARRAY_TYPE:return pos.type;
    case GL_VERTEX_ARRAY_STRIDE:return pos.stride;
    case GL_TEXTURE_COORD_ARRAY_POINTER:return uv[client].address;
    case GL_TEXTURE_COORD_ARRAY_SIZE:return uv[client].size;
    case GL_TEXTURE_COORD_ARRAY_TYPE:return uv[client].type;
    case GL_TEXTURE_COORD_ARRAY_STRIDE:return uv[client].stride;
    case GL_VERTEX_ARRAY:return pos.enabled;case GL_COLOR_ARRAY:return col.enabled;
    case GL_TEXTURE_COORD_ARRAY:return uv[client].enabled;case GL_NORMAL_ARRAY:return norm.enabled;
    case GL_DEPTH_WRITEMASK:return pipeState.write;
    case GL_MATRIX_MODE:return mat;
    case 0x84ff:return probeAf?16:1;
    default:return cap[a&65535];
    }
}
} // namespace es

static U graphics(CPU& c,Import id){
    using namespace es;
    U a=c.r[0],b=c.r[1],d=c.r[2],e=c.r[3];
    if(verbose){
        switch(id){
        case I_glTexParameteri:case I_glTexEnvi:case I_glTexEnvf:record(id,b,d);break;
        case I_glTexImage2D:record(id,b,c.arg(6));break;
        case I_glBlendFunc:case I_glHint:record(id,a,b);break;
        case I_glViewport:record(id,d,e);break;
        case I_glGetString:case I_glGetIntegerv:case I_glGetFloatv:case I_glEnable:case I_glDisable:case I_glClear:
        case I_glIsEnabled:case I_glDepthFunc:case I_glShadeModel:case I_glAlphaFunc:record(id,a);break;
        default:record(id);
        }
    }
    auto vec=[](U p){Vec v;memcpy(v.data(),ptr(p),16);return v;};
    auto& state=pipeState;
    switch(id){
    case I_glGetString:{
        static U exts=stringG(probeAf?
            "GL_OES_vertex_buffer_object GL_OES_texture_mirrored_repeat GL_OES_byte_coordinates GL_EXT_texture_filter_anisotropic GL_ARB_multisample":
            "GL_OES_vertex_buffer_object GL_OES_texture_mirrored_repeat GL_OES_byte_coordinates");
        static U version=stringG("OpenGL ES-CM 1.1"),vendor=stringG("Windows"),renderer=stringG("Direct3D 12");
        return a==GL_EXTENSIONS?exts:a==GL_VERSION?version:a==GL_VENDOR?vendor:renderer;
    }
    case I_glGetError:return 0;
    case I_glGetIntegerv:case I_glGetPointerv:
        if(a==GL_VIEWPORT)memcpy(ptr(b),viewport.data(),16);
        else if(a==GL_SCISSOR_BOX)memcpy(ptr(b),scissor.data(),16);
        else w(b)=get(a);break;
    case I_glGetBooleanv:ram[b]=get(a)!=0;break;
    case I_glGetFloatv:
        if(a==GL_MODELVIEW_MATRIX||a==GL_PROJECTION_MATRIX||a==GL_TEXTURE_MATRIX){
            auto m=a==GL_MODELVIEW_MATRIX?constants.model:a==GL_PROJECTION_MATRIX?constants.projection:constants.texture[active];
            memcpy(ptr(b),&m,64);
        }else w(b)=bit_cast<U>(float(get(a)));break;
    case I_glIsEnabled:return get(a);
    case I_glEnable:case I_glDisable:{
        bool enabled=id==I_glEnable;
        if(a==GL_TEXTURE_2D)textured[active]=enabled;
        else cap[a&65535]=enabled;break;
    }
    case I_glEnableClientState:case I_glDisableClientState:{
        bool value=id==I_glEnableClientState;
        if(a==GL_VERTEX_ARRAY)pos.enabled=value;
        if(a==GL_COLOR_ARRAY)col.enabled=value;
        if(a==GL_NORMAL_ARRAY)es::norm.enabled=value;
        if(a==GL_TEXTURE_COORD_ARRAY)uv[client].enabled=value;
        break;
    }
    case I_glActiveTexture:active=(a-0x84c0)&1;break;
    case I_glClientActiveTexture:client=(a-0x84c0)&1;break;
    case I_glGenBuffers:case I_glGenTextures:
        for(U i=0;i<a;i++)w(b+i*4)=id==I_glGenTextures?++nextTexture:++nextBuffer;break;
    case I_glDeleteTextures:
        for(U i=0;i<a;i++){
            U tid=w(b+i*4);tex[tid].retire();tex.erase(tid);for(auto& k:bound)if(k==tid)k=0;
        }break;
    case I_glDeleteBuffers:for(U i=0;i<a;i++)vbos.erase(w(b+i*4));break;
    case I_glBindBuffer:(a==0x8892?vbo:ibo)=b;break;
    case I_glBufferData:{
        auto& buf=vbos[a==0x8892?vbo:ibo];buf.resize(b);if(d)memcpy(buf.data(),ptr(d),b);break;
    }
    case I_glBufferSubData:{
        auto& buf=vbos[a==0x8892?vbo:ibo];if(Q(b)+d>buf.size())fail("buffer update out of range");
        memcpy(buf.data()+b,ptr(e),d);break;
    }
    case I_glBindTexture:bound[active]=b;break;
    case I_glTexImage2D:tex[bound[active]].image(b,0,0,e,c.arg(4),c.arg(6),c.arg(7),c.arg(8),false);break;
    case I_glTexSubImage2D:tex[bound[active]].image(b,d,e,c.arg(4),c.arg(5),c.arg(6),c.arg(7),c.arg(8),true);break;
    case I_glTexParameteri:{
        auto& t=tex[bound[active]];
        if(b==GL_TEXTURE_MAG_FILTER)t.magFilter=d;
        if(b==GL_TEXTURE_MIN_FILTER)t.minFilter=d;
        if(b==GL_TEXTURE_WRAP_S)t.wrapS=d;
        if(b==GL_TEXTURE_WRAP_T)t.wrapT=d;
        break;
    }
    case I_glTexEnvi:case I_glTexEnvf:if(b==GL_TEXTURE_ENV_MODE)env[active]=id==I_glTexEnvi?d:U(c.f(2));break;
    case I_glMatrixMode:mat=a;break;
    case I_glLoadIdentity:matrix()={};break;
    case I_glPushMatrix:stackM().push_back(matrix());break;
    case I_glPopMatrix:if(!stackM().empty()){matrix()=stackM().back();stackM().pop_back();}break;
    case I_glLoadMatrixf:memcpy(&matrix(),ptr(a),64);break;
    case I_glMultMatrixf:{Matrix m;memcpy(&m,ptr(a),64);matrix()=matrix()*m;break;}
    case I_glViewport:viewport={int(a),int(b),int(d),int(e)};break;
    case I_glScissor:scissor={int(a),int(b),int(d),int(e)};break;
    case I_glClearColor:clearColor={c.f(0),c.f(1),c.f(2),c.f(3)};break;
    case I_glClearDepthf:clearDepth=c.f(0);break;
    case I_glClearStencil:clearStencil=a;break;
    case I_glClear:{
        dx.flushCutoutEdges();
        auto box=clip();if(box.right<=box.left || box.bottom<=box.top)break;
        if(a&GL_COLOR_BUFFER_BIT)dx.list->ClearRenderTargetView(dx.target(),clearColor.data(),1,&box);
        U flags=((a&GL_DEPTH_BUFFER_BIT)?1:0)|((a&GL_STENCIL_BUFFER_BIT)?2:0);
        if(flags)dx.list->ClearDepthStencilView(dx.depthView(),D3D12_CLEAR_FLAGS(flags),clearDepth,B(clearStencil),1,&box);
        if((flags&1) && dx.temporal && !dx.hud)dx.clearMotion(&box);
        break;
    }
    case I_glAlphaFunc:alphaFunc=a;constants.opts[3]=c.f(1);break;
    case I_glBlendFunc:state.src=a;state.dst=b;break;
    case I_glDepthRangef:minZ=c.f(0);maxZ=c.f(1);break;
    case I_glDepthMask:state.write=a!=0;break;
    case I_glDepthFunc:state.depth=a;break;
    case I_glStencilMask:state.writeMask=a;break;
    case I_glStencilFunc:state.stencil=a;es::ref=b;state.readMask=d;break;
    case I_glStencilOp:state.op0=a;state.op1=b;state.op2=d;break;
    case I_glFrontFace:state.front=a==GL_CCW;break;
    case I_glCullFace:state.cull=a==GL_FRONT?2:3;break;
    case I_glColorMask:state.mask=(a&1)|((b&1)<<1)|((d&1)<<2)|((e&1)<<3);break;
    case I_glPolygonOffset:state.slope=c.f(0);state.bias=int(c.f(1));break;
    case I_glFogf:
        if(a==GL_FOG_START)constants.fog[0]=c.f(1);
        if(a==GL_FOG_END)constants.fog[1]=c.f(1);
        if(a==GL_FOG_DENSITY)constants.fog[2]=c.f(1);
        if(a==GL_FOG_MODE)fogMode=U(c.f(1));break;
    case I_glFogfv:if(a==GL_FOG_COLOR)constants.fogColor=vec(b);break;
    case I_glLightModelfv:if(a==GL_LIGHT_MODEL_AMBIENT)constants.global=vec(b);break;
    case I_glLightfv:{
        auto& l=constants.lights[a&7];
        if(b==GL_POSITION)l.position=transform(constants.model,vec(d));
        if(b==GL_DIFFUSE)l.diffuse=vec(d);if(b==GL_AMBIENT)l.ambient=vec(d);break;
    }
    case I_glLightf:if(b>=0x1207 && b<=0x1209)constants.lights[a&7].atten[b-0x1207]=c.f(2);break;
    case I_glMaterialfv:
        if(b==GL_DIFFUSE||b==GL_AMBIENT_AND_DIFFUSE)constants.diffuse=vec(d);
        if(b==GL_AMBIENT||b==GL_AMBIENT_AND_DIFFUSE)constants.ambient=vec(d);
        if(b==GL_EMISSION)constants.emission=vec(d);break;
    case I_glVertexPointer:pos={a,b,d,e,vbo,pos.enabled};break;
    case I_glTexCoordPointer:uv[client]={a,b,d,e,vbo,uv[client].enabled};break;
    case I_glColorPointer:col={a,b,d,e,vbo,col.enabled};break;
    case I_glNormalPointer:es::norm={3,a,b,d,vbo,es::norm.enabled};break;
    case I_glColor4ub:rgbaColor=(a&255)|((b&255)<<8)|((d&255)<<16)|(e<<24);break;
    case I_glNormal3f:normal={c.f(0),c.f(1),c.f(2),0};break;
    case I_glDrawArrays:draw(a,b,d,0,0);break;
    case I_glDrawElements:draw(a,0,b,d,e);break;
    case I_glHint:case I_glPointSize:case I_glPointParameterf:case I_glLineWidth:case I_glShadeModel:
    case I_glFlush:case I_glMaterialf:case I_glPixelStorei:break;
    default:if(gpuErrors++<10)report("unimplemented graphics call %s",importNames[id]);
    }
    return 0;
}
#include "sun_shadow.h"
