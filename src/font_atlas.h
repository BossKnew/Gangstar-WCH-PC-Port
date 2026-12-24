#pragma once
#include <emmintrin.h>
// Keep gameswf's glyph metrics, original bitmap, cache allocator and UVs.
// Only the sampling texture gets denser. Offsets are for the checked 3.1.2
// build, whose FT_GlyphSlot retains the outline after FT_LOAD_RENDER.
namespace glyphs {
struct Glyph {
    U cellW,cellH,width,height,border,flags;
    bool dirty;
    vector<int> points; // interleaved x,y in 26.6, relative to the bitmap bottom left
    vector<B> tags;
    vector<uint16_t> ends;
};
struct Atlas {
    U address=0,width=0,height=0,library=0,scale=0;
    map<U,Glyph> cells; // byte offset in the game's one-channel texture
    vector<B> alpha;
};
static map<U,Atlas> atlases;

static void capture(const CPU& c){
    U sp=c.r[13],slot=c.r[6],cache=w(sp+8);
    if(w(sp+0x20)!=1)return;
    U base=w(sp+4),stride=w(sp+0x2c),at=w(sp+0x3c)-base;
    U cw=w(sp+0x104),ch=w(sp+0x100);
    // texture_cache::reset reserves one region record per 16 x 16 tile.
    const Q area=Q(w(cache+0xc))*256;
    if(!stride || !base || base+area>(Q(1)<<32) || at>=area)return;
    const U rows=U(area)/stride;
    if(cw>stride-at%stride || ch>rows-at/stride)return;
    auto& a=atlases[cache];
    if(a.width!=stride || a.height!=rows)a={};
    a.address=base;a.width=stride;a.height=rows;a.library=w(slot);
    auto& g=a.cells[at];
    g.cellW=cw;g.cellH=ch;g.width=w(slot+0x50);g.height=w(slot+0x4c);
    g.border=c.r[8];g.flags=w(slot+0x7c);g.dirty=true;
    g.points.clear();g.tags.clear();g.ends.clear();
    U counts=w(slot+0x6c),n=counts>>16,contours=counts&65535;
    // Leave bitmap-only faces or an unfamiliar filter on the stock mask.
    const Q padding=Q(g.border)*2;
    if(!g.width || !g.height || !n || !contours || contours>n ||
       !w(slot+0x70) || !w(slot+0x74) || !w(slot+0x78)
       || g.width+padding>=cw || g.height+padding>=ch
       || (!g.border && (c.r[9] || w(sp+12))))return;
    U points=w(slot+0x70);
    int left=int(w(slot+0x64)),bottom=int(w(slot+0x68))-int(g.height);
    g.points.resize(2*n);
    for(U i=0;i<n;++i){
        g.points[i*2]=int(w(points+8*i))-left*64;
        g.points[i*2+1]=int(w(points+8*i+4))-bottom*64;
    }
    g.tags.resize(n);memcpy(g.tags.data(),ptr(w(slot+0x74)),n);
    g.ends.resize(contours);memcpy(g.ends.data(),ptr(w(slot+0x78)),2*contours);
}

// Rasterize a copy. Never resize the shared FT_Face or change the slot that
// gameswf uses for advances, bearings, text wrapping and subsequent labels.
static bool raster(const Glyph& g,U library,U scale,B* dst,U pitch){
    U n=U(g.tags.size()),nc=U(g.ends.size());
    U width=g.width*scale,height=g.height*scale,border=g.border*scale;
    // Single-threaded render scratch in the host ABI area committed by
    // initMemory. Allocating these temporaries from the game's heap changes
    // texture pointer ordering and can change scene batching.
    constexpr U outline=0x600000,limit=0x800000;
    U bitmap=outline+24,points=outline+48,ends=points+8*n,tags=ends+nc*2,mask=tags+n;
    const size_t maskBytes=size_t(width)*height;
    if(mask+maskBytes>limit)return false;
    w(outline)=(n<<16)|nc;w(outline+4)=points;w(outline+8)=tags;
    w(outline+12)=ends;w(outline+16)=g.flags;
    for(U i=0;i<n*2;++i)w(points+i*4)=U(g.points[i])*scale;
    memcpy(ptr(tags),g.tags.data(),n);memcpy(ptr(ends),g.ends.data(),2*nc);
    w(bitmap)=height;w(bitmap+4)=width;w(bitmap+8)=width;w(bitmap+12)=mask;
    w(bitmap+16)=256|(2<<16);w(bitmap+20)=0; // 256 levels, FT_PIXEL_MODE_GRAY
    memset(ptr(mask),0,maskBytes);
    U error=callG(0x34d6c1,{library,outline,bitmap}); // FT_Outline_Get_Bitmap
    if(!error){
        for(U y=0;y<height;++y)
            memcpy(dst+(y+border)*pitch+border,ptr(mask+y*width),width);
    }
    return !error;
}

// Combine square and cross dilations for an octagonal join. The extra blank
// row/column on each side also guards the first and last SIMD reads.
static void stroke(B* dst,U pitch,U width,U height,U radius){
    const size_t stride=((size_t(width)+15)&~size_t(15))+2;
    vector<B> a(stride*(size_t(height)+2)),b(a.size());
    for(U y=0;y<height;++y)memcpy(a.data()+(y+1)*stride+1,dst+y*pitch,width);
    U diagonalSteps=U(lround(radius*(sqrt(2.)-1.)));
    auto load=[](const B* p){return _mm_loadu_si128((const __m128i*)p);};
    auto rowMax=[&](const B* p){return _mm_max_epu8(load(p),_mm_max_epu8(load(p-1),load(p+1)));};
    for(U step=0;step<radius;++step){
        for(U y=1;y<=height;++y){
            const B* row=a.data()+y*stride;
            const B* top=row-stride,*bottom=row+stride;
            B* out=b.data()+y*stride;
            for(U x=1;x<=width;x+=16){
                auto v=step<diagonalSteps?_mm_max_epu8(rowMax(top+x),rowMax(bottom+x))
                                          :_mm_max_epu8(load(top+x),load(bottom+x));
                _mm_storeu_si128((__m128i*)(out+x),_mm_max_epu8(v,rowMax(row+x)));
            }
        }
        swap(a,b);
    }
    for(U y=0;y<height;++y)memcpy(dst+y*pitch,a.data()+(y+1)*stride+1,width);
}

struct Rect {U x,y,right,bottom;};
static Rect render(Atlas& a,U scale){
    // Captured cells fit the atlas. Bound both axes before scaling their offsets.
    const size_t width=size_t(a.width)*scale,height=size_t(a.height)*scale;
    if(!width || !height || max(width,height)>D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        fail("Invalid font atlas %zux%zu",width,height);
    const U pitch=U(width),h=U(height);
    bool rebuild=a.scale!=scale;
    if(rebuild){a.alpha=vector<B>(width*height);a.scale=scale;}
    Rect r=rebuild?Rect{0,0,pitch,h}:Rect{pitch,h,0,0};
    U count=0,outlined=0,fallback=0;
    for(auto& [at,g]:a.cells){
        if(!rebuild && !g.dirty)continue;
        g.dirty=false;
        U x=at%a.width*scale,y=at/a.width*scale,cw=g.cellW*scale,ch=g.cellH*scale;
        r.x=min(r.x,x);r.y=min(r.y,y);r.right=max(r.right,x+cw);r.bottom=max(r.bottom,y+ch);
        B* dst=a.alpha.data()+y*pitch+x;
        if(!rebuild)for(U j=0;j<ch;++j)memset(dst+j*pitch,0,cw);
        if(!g.width || !g.height)continue; // spaces can replace nonempty cells
        if(!g.points.empty() && raster(g,a.library,scale,dst,pitch)){
            ++count;
            if(g.border){
                ++outlined;
                stroke(dst,pitch,(g.width+2*g.border)*scale,(g.height+2*g.border)*scale,g.border*scale);
            }
        }else{
            ++fallback;
            for(U j=0;j<ch;++j)for(U i=0;i<cw;++i)
                dst[j*pitch+i]=ram[a.address+at+j/scale*a.width+i/scale];
        }
    }
    if(verbose || rebuild || fallback)
        report("Font atlas %ux%u scale=%ux rebuild=%u glyphs=%u strokes=%u fallback=%u",
            pitch,h,scale,rebuild,count,outlined,fallback);
    return r;
}
}
