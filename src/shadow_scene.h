#pragma once
// Read-only 3.1.2 scene layout shared by the audit and the shadow pass.
// The drawAll hook captures identity only. Do not alter camera registration,
// the visible list, the ES index buffer or the guest's billboard transforms.
namespace shadowScene {
static U manager,camera;
static bool active;
// Only dereference complete ranges in the guest's committed allocator arena.
// Check the class and the actual attribute layout before interpreting a buffer.
static bool readable(U p,Q bytes){
    return p>=0x1000010 && p<=heapEnd && bytes<=heapEnd-p;
}
static U word(U p){U v;memcpy(&v,ptr(p),4);return v;}
static float number(U p){return bit_cast<float>(word(p));}
static void observe(U scene,U eye){
    U cameras=w(guest::cameraManager);
    camera=readable(cameras,12) && word(cameras+8)==eye && readable(eye,0x23c) &&
        number(eye+viewDistance::farOffset)==viewDistance::worldFar?eye:0;
    manager=scene;
}
using Point=array<float,3>;
struct Bounds {Point low,high;};
struct Corner {Point xyz;float u,v;};
static bool sane(const Point& p){
    for(float v:p)if(!isfinite(v) || fabsf(v)>1e7f)return false;
    return true;
}
static Point transform(const float* matrix,const Point& p){
    Point t;
    for(int j=0;j<3;j++)t[j]=p[0]*matrix[j]+p[1]*matrix[j+4]+p[2]*matrix[j+8]+matrix[j+12];
    return t;
}

template<class Visit> static bool walk(U scene,U eye,Visit visit){
    U root=scene+4;
    if(!eye || !readable(scene,0x230) || word(scene)!=0x497678 || word(scene+0x22c)!=eye)return false;
    U link=word(root+0xf0),n=word(root+0xf8);
    if(n>65535)return false;
    for(U j=0;j<n;j++){
        if(!readable(link,12))return false;
        U child=word(link+8);
        if(!readable(child,0x100) || word(child+0xec)!=root)return false;
        U type=word(child);
        if(type==0x4998d4){
            U name=word(child+4);
            if(!readable(name,14) || memcmp(ptr(name),"plant_palmtree",14))type=0;
        }
        visit(child,type);
        link=word(link);
    }
    return !link;
}
struct Grid {
    U node,records,count,segments,total;
    bool operator==(const Grid&)const=default;
};
static bool gridInfo(U node,Grid& g){
    if(!readable(node,0x14c))return false;
    const U m=word(node+0x148);
    if(!readable(m,0x6c) || word(m)!=0x495b1c || !*ptr(m+0x5c))return false;
    const U records=word(m+0x10),count=word(m+0x18),segments=word(m+0x60),total=word(m+0x68);
    if(!count || count>65535 || !total || total>65535 ||
       !readable(records,Q(count)*40) || !readable(segments,Q(total)*28))return false;
    // The city grid has baked world-space positions. Reject a different root transform.
    for(U i=0;i<16;i++)if(number(node+0x24+i*4)!=(i%5?0.f:1.f))return false;
    g={node,records,count,segments,total};
    return true;
}
struct Source {
    U buf,original,pos,stride,texture,material,first,end,name;
    bool operator==(const Source&)const=default;
};
static bool source(U record,U total,Source& part){
    const U buf=word(record),original=word(record+4),range=word(record+8);
    U start=range&65535,end=range>>16;
    if(!readable(buf,0x130) || word(buf)!=0x491504 || !readable(original,4) ||
       word(original-8)!=0x47574348 ||
       start>=end || end>total || end-start!=word(record+12))return false;
    const U pos=word(buf+0x118),stop=word(buf+0x11c),stride=word(buf+0x74);
    if((stride!=28 && stride!=20) || word(buf+0x70)!=pos || stop<=pos ||
       (stop-pos)%stride || !readable(pos,stop-pos))return false;
    const U tx=word(buf+0x18),material=word(buf+0x14);
    if(tx && (!readable(tx,0x50) || !word(tx+0x4c) || stride!=28 ||
              word(buf+0x88)!=pos+20 || word(buf+0x8c)!=stride))return false;
    part={buf,original,pos,stride,tx,material,start,end,tx?word(tx+0x4c):0};
    return true;
}
// A batch's mutable index vector (+0x124) is filled by the view's visibility
// pass. getIndexBuffer uses the retained copy after its four-byte header.
// Segment vertex and index intervals are half-open, relative to this buffer.
template<class Visit> static bool visitBatch(const Source& part,U segments,Visit visit){
    auto [buf,original,pos,stride,tx,material,start,end,name]=part;
    U stop=word(buf+0x11c),past=0;
    for(U i=start;i<end;i++){
        U s=segments+28*i,span=word(s),v0=span&65535,v1=span>>16;
        U a=word(s+4),b=word(s+8),box=word(s+16);
        if(v0>=v1 || v1>(stop-pos)/stride || a!=past || a>=b || (b-a)%3 || !readable(box,24) ||
           !readable(original,4+Q(b)*2) || 4+Q(b)*2>word(original-16))return false;
        past=b;
        Bounds bounds;
        memcpy(&bounds,ptr(box),24);
        if(!sane(bounds.low) || !sane(bounds.high))return false;
        for(U j=v0;j<v1;j++){
            U v=pos+j*stride;
            for(U k=0;k<3;k++){
                float x=number(v+4*k);
                if(!isfinite(x) || x<bounds.low[k]-.1f || x>bounds.high[k]+.1f)return false;
            }
            if(tx && (!isfinite(number(v+20)) || !isfinite(number(v+24))))return false;
        }
        auto ids=(const uint16_t*)ptr(original+4);
        for(U j=a;j<b;j++)if(ids[j]<v0 || ids[j]>=v1)return false;
        if(!visit(i,bounds,v1-v0,ids+a,b-a))return false;
    }
    return true;
}
// GameObjectManager::getObjectList(0) owns the active vehicles, including
// ones culled by the main camera. The scene tree also contains idle copies
// in the spawn pool. Only follow a live Vehicle::getSkinMesh() this frame.
template<class Visit> static void vehicleBodies(U objects,Visit visit){
    if(!readable(objects,0x428))return;
    U list=objects+0x41c,prev=0,p=word(list+4);
    for(U i=0;p && i<8192;i++,prev=p,p=word(p+12)){
        if(!readable(p,0x44) || word(p+0x40)!=list || word(p+8)!=prev)return;
        if(word(p)!=0x49b218 || !(word(p+4)&1) || !readable(p,0x16c))continue;
        U root=word(p+0x10),node=word(p+0x168);
        if(!readable(root,0x130) || word(root)!=0x48a0a0 || word(root+0xec)!=manager+4 ||
           !word(root+0x12c) || !readable(node,0x16c) || word(node)!=0x49a9cc ||
           !word(node+0x12c) || word(node+0x150)!=root-0x64)continue;
        U mesh=word(node+0x14c),mats=word(node+0x160);
        if(!readable(mesh,0x64) || word(mesh)!=0x4907dc || word(mesh+0x60)!=1 ||
           word(node+0x168)!=1 || !readable(mats,4) || !readable(word(mesh+0x58),8))continue;
        U mat=word(mats),proxy=word(word(mesh+0x58));
        if(!readable(mat,0x2c) || word(mat+0x24)!=12 || !readable(word(mat+0x28),0x50) ||
           !readable(proxy,0x1c) || word(proxy)!=0x48bf14 || word(proxy+0x18)!=24)continue;
        // The damage proxy can wrap another proxy. Its skinned stream may
        // never have been filled off camera. Use it only to identify draws.
        U buf=word(proxy+12);
        if(readable(buf,16) && word(buf)==0x48bf14)buf=word(buf+12);
        if(!readable(buf,0xfc) || word(buf)!=0x48bda4 || word(buf+0x68)!=6 ||
           word(buf+0x70)!=32 || !readable(word(buf+0xf8),32))continue;
        U desc=word(buf+0xf8),pos=word(buf+0x6c),indices=word(desc+0x1c),count=word(desc+0x18);
        // The rigid car bodies use an expanded triangle list, one vertex
        // per index, followed by the index descriptor in the same mesh.
        if(!count || count>4096 || count%3 || !readable(pos,32*count) || pos+32*count!=desc ||
           !readable(indices,2*count) || (indices&1))continue;
        visit(node,word(word(mat+0x28)+0x4c),word(proxy+0x14),pos,indices,count);
    }
}
struct Palm {U child,materials,buffers;};
static bool palmMesh(U node,Palm& palm){
    U link=word(node+0xf0);
    if(!readable(link,12))return false;
    U child=word(link+8);
    if(!readable(child,0x16c) || word(child)!=0x48c204 || word(child+0xec)!=node)return false;
    U mesh=word(child+0x14c),materials=word(child+0x160);
    if(!readable(mesh,0x50) || word(mesh)!=0x48bc7c || word(mesh+0x4c)!=2 ||
       word(child+0x168)!=2 || !readable(materials,8) || !readable(word(mesh+0x44),8))return false;
    palm={child,materials,word(mesh+0x44)};
    return true;
}
// Both six-corner parts share positions and UVs. The second part's indices
// run from 6 to 11 even though that part declares six vertices.
static bool palmPart(Palm palm,U index,const float* world,U& texture,Corner* corners){
    U mat=word(palm.materials+index*4),buf=word(palm.buffers+index*4);
    if(!readable(mat,0x2c) || word(mat+0x24)!=(index?0u:14u) ||
       !readable(word(mat+0x28),0x50) || !word(word(mat+0x28)+0x4c) ||
       !readable(buf,0x100) || word(buf)!=0x48bda4 || word(buf+0x68)!=6 ||
       word(buf+0x80)!=6 || word(buf+0x70)!=36 || word(buf+0x88)!=36)return false;
    U data=word(buf+0xf8),v=word(buf+0x6c);
    if(!readable(data,0x24) || word(data+0x18)!=6 || !readable(word(data+0x1c),12) ||
       word(buf+0x84)!=v+24 || !readable(v,6*36*(index+1)))return false;
    texture=word(mat+0x28);
    auto ids=(const uint16_t*)ptr(word(data+0x1c));
    for(U j=0;j<6;j++){
        if(ids[j]<6*index || ids[j]>=6*(index+1))return false;
        U p=v+36*ids[j];
        Corner& c=corners[j];
        c.xyz=transform(world,{number(p),number(p+4),number(p+8)});
        c.u=number(p+24);c.v=number(p+28);
        if(!sane(c.xyz) || !isfinite(c.u) || !isfinite(c.v))return false;
    }
    return true;
}
}
