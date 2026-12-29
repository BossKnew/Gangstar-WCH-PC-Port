#pragma once
// Opt-in, offscreen diagnostic for the 3.1.2 guest only. Observe drawAll
// before registration, then compare with ES submissions in the same frame.
// Never deregister nodes, call guest methods or extend the gameplay frustum.
namespace shadowAudit {
static FILE *frames,*events;
static void open(const string& tag){
    frames=_wfopen((gameRoot/(tag+"-shadow.csv")).c_str(),L"wb");
    events=_wfopen((gameRoot/(tag+"-casters.csv")).c_str(),L"wb");
    if(!frames || !events)fail("Cannot write shadow audit");
    fputs("frame,manager,grid,batches,segments,grid_indices,palms,submitted_segments,submitted_palms,"
          "late_palms,grid_draws,matched_draws,invalid,expired,character_draws,character_ready,"
          "shared_character_buffer,vehicle_draws,vehicle_ready,collect_ms\n",frames);
    fputs("frame,kind,id,atlas,texture,material,vertices,indices,min_x,min_y,min_z,max_x,max_y,max_z,distance_m,outside,submitted,late\n",events);
}
static void close(){
    if(!frames)return;
    int err=ferror(frames)|ferror(events);
    err|=fclose(frames);err|=fclose(events);
    frames=events=nullptr;
    if(err)fail("Incomplete shadow audit output");
}
using namespace shadowScene;
struct Surface {
    U id,texture,material,vertices,indices;
    Bounds box;
    bool submitted=false,late=false;
};
struct Batch {
    U address,first,end,offset;
};
struct Crown {
    Surface surface;
    array<Corner,6> corners;
};
struct Sample {
    U manager=0,grid=0,indices=0,draws=0,matches=0,invalid=0;
    double ms=0;
    vector<Batch> batches;
    vector<uint16_t> retained;
    map<U,string> atlases;
    struct Actor {U texture,address;bool character;};
    multimap<U,Actor> actors;
    set<U> skinStreams;
    U people=0,peopleReady=0,reused=0,cars=0,carsReady=0;
    vector<Surface> segments;
    vector<Crown> crowns;
    bool camera=false;
    float view[16],projection[16];
};
static Sample sample;
static U textureName(U texture){
    if(!readable(texture,0x50))return 0;
    U id=word(texture+0x4c);
    if(id && !sample.atlases.contains(id)){
        U name=word(texture+4);
        string& text=sample.atlases[id];
        if(readable(name,64))for(U j=0;j<63;j++){
            B c=*ptr(name+j);
            if(c<32 || c>126 || c==',' || c=='"')break;
            text+=char(c);
        }
    }
    return id;
}
static bool grid(U node){
    Grid g{};
    if(!gridInfo(node,g))return false;
    sample.grid=node;
    for(U j=0;j<g.count;j++){
        Source s;
        if(!source(g.records+40*j,g.total,s))return false;
        auto first=U(sample.segments.size()),offset=U(sample.retained.size());
        auto add=[&](U i,const Bounds& box,U n,const uint16_t* ids,U count){
            sample.segments.push_back({i,textureName(s.texture),s.material,n,count,box});
            sample.indices+=count;
            sample.retained.insert(sample.retained.end(),ids,ids+count);
            return true;
        };
        if(!visitBatch(s,g.segments,add))return false;
        sample.batches.push_back({s.pos,first,U(sample.segments.size()),offset});
    }
    return sample.segments.size()==g.total;
}
static bool palm(U node){
    Palm p;
    if(!palmMesh(node,p))return false;
    float world[16];memcpy(world,ptr(p.child+0x24),64);
    Crown crown{{node,0,14,6,6}};
    U tx;
    if(!palmPart(p,0,world,tx,crown.corners.data()))return false;
    crown.surface.texture=textureName(tx);
    Bounds& box=crown.surface.box;
    for(U j=0;j<6;j++){
        auto& c=crown.corners[j];
        for(U k=0;k<3;k++){
            box.low[k]=j?min(box.low[k],c.xyz[k]):c.xyz[k];
            box.high[k]=j?max(box.high[k],c.xyz[k]):c.xyz[k];
        }
    }
    sample.crowns.push_back(crown);
    return true;
}
// Compare the live skinned-mesh proxy with the ES vertex address at draw
// time. Several characters can share both a model and a transient stream.
static void actors(U node,U depth){
    if(!depth || !readable(node,0x100))return;
    U type=word(node);
    if(type==0x48a0a0 || type==0x48fc8c){
        U link=word(node+0xf0),n=word(node+0xf8);
        for(U j=0;j<n && j<256 && readable(link,12);j++){
            actors(word(link+8),depth-1);link=word(link);
        }
        return;
    }
    if((type!=0x49a9cc && type!=0x49098c) || !readable(node,0x16c))return;
    U mesh=word(node+0x14c),mats=word(node+0x160),count=word(node+0x168);
    if(!readable(mesh,0x64) || word(mesh)!=0x4907dc || count>64 || count!=word(mesh+0x60) ||
       !readable(mats,4*count) || !readable(word(mesh+0x58),8*count))return;
    for(U i=0;i<count;i++){
        U buf=word(word(mesh+0x58)+8*i),mat=word(mats+4*i);
        if(!readable(buf,0x1c) || word(buf)!=0x48bf14 || word(buf+0x18)!=24 || !readable(mat,0x2c))continue;
        U orig=word(buf+12),texture=textureName(word(mat+0x28));
        // Vehicle damage can wrap the mesh in a second CMeshBufferProxy.
        if(readable(orig,16) && word(orig)==0x48bf14)orig=word(orig+12);
        if(!texture || !readable(orig,0xfc) || word(orig)!=0x48bda4)continue;
        U desc=word(orig+0xf8);
        if(!readable(desc,32))continue;
        const string& name=sample.atlases.at(texture);
        bool character=name.ends_with("char_all.tga");
        if(character || name.find("car_texture")!=string::npos)
            sample.actors.emplace(word(desc+0x1c),Sample::Actor{texture,word(buf+0x14),character});
    }
}
static void collect(U manager,U camera){
    if(!frames || !camera)return;
    double start=now();
    sample.manager=manager;
    if(!walk(manager,camera,[](U child,U type){
        if(type==0x48a0a0)actors(child,6);
        if(type==0x495d84 && !grid(child))++sample.invalid;
        if(type==0x4998d4 && !palm(child))++sample.invalid;
    }))++sample.invalid;
    sample.ms+=1000*(now()-start);
}
// Walk the camera's compacted index stream, requiring byte-for-byte matches
// with *whole* segments from the retained index buffer, in any draw order.
static bool match(const Batch& b,U texture,const uint16_t* indices,U count,bool late){
    auto original=sample.retained.data()+b.offset;
    while(count){
        U offset=0;
        bool found=false;
        for(U j=b.first;j<b.end;j++){
            Surface& s=sample.segments[j];
            if(s.indices<=count && s.texture==texture &&
               !memcmp(original+offset,indices,s.indices*2)){
                s.submitted=true;s.late=late;
                indices+=s.indices;count-=s.indices;found=true;break;
            }
            offset+=s.indices;
        }
        if(!found)return false;
    }
    return true;
}
template<class Vertex>
static void draw(U address,U indexAddress,bool packed,bool cutout,U texture,const uint16_t* ids,U count,
                 const Vertex* vertices,U lo,const float* model,const float* projection,bool late){
    if(!sample.manager)return;
    if(packed){
        ++sample.draws;
        for(auto& b:sample.batches)if(b.address==address){
            if(!sample.camera){
                memcpy(sample.view,model,64);memcpy(sample.projection,projection,64);
                sample.camera=true;
            }
            if(match(b,texture,ids,count,late))++sample.matches;
            break;
        }
    }else if(indexAddress && sample.actors.count(indexAddress)){
        auto [first,end]=sample.actors.equal_range(indexAddress);
        bool ready=false,character=false,found=false;
        for(auto it=first;it!=end;++it)if(it->second.texture==texture){
            found=true;character=it->second.character;
            ready|=it->second.address==address;
        }
        if(found && character){
            ++sample.people;sample.peopleReady+=ready;
            sample.reused+=!sample.skinStreams.insert(address).second;
        }else if(found){
            ++sample.cars;sample.carsReady+=ready;
        }
    }else if(cutout){
        // The engine merges world-space billboard quads. Check both triangles
        // including UVs, not just the atlas shared with fences and shrubs.
        for(U i=0;i+6<=count;i+=3){
            for(auto& c:sample.crowns){
                if(c.surface.submitted || c.surface.texture!=texture)continue;
                U j=0;
                for(;j<6;j++){
                    auto& a=c.corners[j];auto& v=vertices[ids[i+j]-lo];
                    if(fabsf(a.xyz[0]-v.xyz[0])>.1f || fabsf(a.xyz[1]-v.xyz[1])>.1f ||
                       fabsf(a.xyz[2]-v.xyz[2])>.1f || fabsf(a.u-v.uv[0])>1e-5f ||
                       fabsf(a.v-v.uv[1])>1e-5f)break;
                }
                if(j==6){c.surface.submitted=true;c.surface.late=late;break;}
            }
        }
    }
}
// A conservative rejection: all eight box corners must be outside the
// same side of the main camera. Inside/overlapping doesn't imply visibility.
static bool outside(const Bounds& box){
    U mask=15;
    for(U i=0;i<8 && mask;i++){
        Point p;
        for(U j=0;j<3;j++)p[j]=((i>>j)&1?box.high:box.low)[j];
        Point v=transform(sample.view,p);
        float x=v[0]*sample.projection[0],y=v[1]*sample.projection[5],z=v[2];
        mask&=(x < -z?1:0)|(x > z?2:0)|(y < -z?4:0)|(y > z?8:0);
    }
    return mask!=0;
}
static float distanceTo(const Bounds& box){
    float d=0;
    auto v=sample.view;
    for(U j=0;j<3;j++){
        float x=-(v[j*4]*v[12]+v[j*4+1]*v[13]+v[j*4+2]*v[14]);
        float a=x-clamp(x,box.low[j],box.high[j]);
        d+=a*a;
    }
    return sqrtf(d)*.01f;
}
static void finish(bool capture){
    if(!frames)return;
    // Only scalar event history survives a frame. A detached node cannot
    // contribute geometry on the next frame, even if its address is reused.
    static map<Q,U> previous;
    map<Q,U> current;
    U drawn=0,palms=0,late=0;
    auto record=[&](const Surface& s,bool palm){
        Q key=(Q(palm?s.id:sample.grid)<<32)|(palm?UINT32_MAX:s.id);
        int off=sample.camera?int(outside(s.box)):-1;
        float dist=sample.camera?distanceTo(s.box):-1.f;
        U state=(off+1)*8+4*(dist<=150)+2*s.submitted+s.late;
        current.emplace(key,state);
        auto it=previous.find(key);
        if(it!=previous.end()){
            bool unchanged=it->second==state;
            previous.erase(it);
            if(unchanged && !capture)return;
        }
        const char* atlas=s.texture?sample.atlases.at(s.texture).c_str():"";
        fprintf(events,"%u,%s,%u,%s,%u,%u,%u,%u",frame,palm?"palm":"grid",s.id,atlas,
                s.texture,s.material,s.vertices,s.indices);
        for(auto p:{s.box.low,s.box.high})for(float x:p)fprintf(events,",%.3f",x*.01f);
        fprintf(events,",%.3f,%d,%d,%d\n",dist,off,s.submitted,s.late);
    };
    for(auto& s:sample.segments){drawn+=s.submitted;record(s,false);}
    for(auto& c:sample.crowns){
        palms+=c.surface.submitted;late+=c.surface.late;record(c.surface,true);
    }
    fprintf(frames,"%u,%x,%x,%zu,%zu,%u,%zu,%u,%u,%u,%u,%u,%u,%zu,%u,%u,%u,%u,%u,%.4f\n",
            frame,sample.manager,sample.grid,sample.batches.size(),sample.segments.size(),
            sample.indices,sample.crowns.size(),drawn,palms,late,sample.draws,sample.matches,
            sample.invalid,previous.size(),sample.people,sample.peopleReady,
            sample.reused,sample.cars,sample.carsReady,sample.ms);
    previous.swap(current);
    sample=Sample{};
}
}
