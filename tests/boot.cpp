#include "../src/platform.h"
static U audioCall(const string& n,CPU&,U){return n.find("isSoundLoaded")!=string::npos;}
static U graphics(CPU& c,Import id){
    static U serial=0;
    static U ext=stringG("GL_OES_vertex_buffer_object");
    U a=c.r[0],b=c.r[1],d=c.r[2];
    static map<Import,int> calls;
    if(++calls[id]<6 || id==I_glTexImage2D)
        report("%s %x %x %x %x %x %x %x %x %x",importNames[id],a,b,d,c.r[3],c.arg(4),c.arg(5),c.arg(6),c.arg(7),c.arg(8));
    if(id==I_glGetString)return ext;
    if(id==I_glGenTextures||id==I_glGenBuffers){for(U i=0;i<a;i++)w(b+i*4)=++serial;}
    if(id==I_glGetIntegerv)w(b)=a==0xd33?4096:2;
    if(id==I_glDrawArrays || id==I_glDrawElements)draws++;
    return 0;
}
static void verifyStrings(U manager,const fs::path& folder,const string& extension){
    U checked=0;
    for(U sheet=0;sheet<12;++sheet){
        if(sheet==2)continue;
        const string stem=str(w(0x4a2a90+4*sheet));
        ifstream pack(folder/(stem+"."+extension),ios::binary);
        auto next=[&](){uint16_t n=0;pack.read((char*)&n,2);return n;};
        U count=next();
        for(U i=0;i<count;++i){
            string value(next(),'\0');
            pack.read(value.data(),value.size());
            string expected;
            for(size_t j=0;j<value.size();++j){
                if(value[j]!='\\'){expected+=value[j];continue;}
                if(++j>=value.size())fail("bad escape");
                if(value[j]=='0')expected+="<font color=\"#FFFF33\">";
                else if(value[j]=='1')expected+="</font>";
                else if(value[j]!='n')fail("unexpected escape");
            }
            U result=callG(0x335b6d,{manager,(sheet<<12)|i});
            if(!pack || !result || expected!=str(result))fail("%s[%u] did not round-trip",stem.c_str(),i);
            ++checked;
        }
        if(!count || pack.peek()!=EOF)fail("bad sheet %s",stem.c_str());
    }
    if(checked!=1798)fail("row count %u",checked);
}
static void checkGlyphCache(){
    // Exercise the actual gameswf alpha atlas. A startup preload can run
    // out of regions and reset the cache before the frame's first unlock.
    constexpr U width=64,height=32,lock=0x3909d5;
    const U cache=allocG(0x38),key=allocG(16);
    callG(0x3c9581,{cache,width,height,1,0});
    const U pixels=callG(lock,{cache});
    if(!pixels)fail("glyph cache lock failed");
    memset(ptr(key),1,16);
    w(callG(0x391f09,{cache+0x28,key}))=w(cache+8); // register a live region
    memset(ptr(pixels),0xff,width*height);
    if(callG(lock,{cache})!=pixels || w(pixels+15*width)!=~0u)fail("live glyph erased");
    callG(0x3c94a1,{cache}); // texture_cache::reset while still mapped
    if(callG(lock,{cache})!=pixels)fail("lost glyph mapping");
    if(any_of(ptr(pixels),ptr(pixels)+width*height,[](B v){return v!=0;}))
        fail("stale pixels after glyph cache reset");
    const U bitmap=w(cache+0x2c);
    callG(w(w(bitmap)+0x18),{bitmap}); // unlock
    w(cache+0x34)=0;
    callG(0x3917f1,{cache});
    freeG(key);freeG(cache);
    report("Verified live glyph preservation and locked atlas reset");
}
static void checkLanguages(){
    // Exercise the actual loader and its formatted UTF-8 results, including
    // the last row of the last sheet. Sheet 2 (mtf_info) has no game file.
    const U manager=w(callG(0x2bc24d)+0x44);
    if(!manager)fail("StringManager was not initialized");
    array<U,4> style{};
    memcpy(style.data(),ptr(manager+0x158),sizeof style);
    const U languages=gameFiles::hasChinesePacks?9:7;
    for(U lang=0;lang<languages;++lang){
        callG(0x335ba9,{manager,lang});
        if(!callG(0x33543d,{manager,lang}) || w(manager+4)!=lang)fail("switch %u",lang);
        const U name=callG(0x335b6d,{manager,0x1000});
        if(!name || !*str(name))fail("language label %u",lang);
        report("Language %u: %s",lang,str(name));
        if(lang==7)verifyStrings(manager,gameCache/"zh-CN","chinese");
        if(lang==8)verifyStrings(manager,gameCache/"zh-TW","taiwan");
    }
    if(callG(0x335421,{manager})!=languages)fail("pack count");
    if(memcmp(style.data(),ptr(manager+0x158),sizeof style))fail("manager layout");
    if(!callG(0x33543d,{manager,0}))fail("restore English");
    if(languages==7){report("Verified 7 original languages");return;}
    for(U lang : {7u,8u}){
        callG(0x335791,{manager,lang});
        if(callG(0x335421,{manager})!=8 || callG(0x3353fd,{manager,lang}))fail("release %u",lang);
        callG(0x335ba9,{manager,lang});
        callG(0x33543d,{manager,lang});
        if(strcmp(str(callG(0x335b6d,{manager,0x1000})),lang==7?"语言":"語言"))fail("reload %u",lang);
    }
    report("Verified 1798 Simplified + 1798 Traditional strings, 9 languages, unload and reload");
}
static void checkPhysicsPools(){
    constexpr U worldSize=0x1926c, worldCtor=0x3eea41, worldDtor=0x3ee989;
    constexpr U createShape=0x3ddf99, destroyShape=0x3ddf39;
    constexpr U proxyCount=0x3edbc1, pairCount=0x3edbd5, query=0x3ee3a1;
    constexpr U moveProxy=0x3df001, commit=0x3de8f1;
    constexpr U maxProxies=1024, maxPairs=8192, nullProxy=0xffff;
    const U world=allocG(worldSize), box=allocG(16), gravity=allocG(8);
    const U circle=allocG(0x2c), result=allocG(8);
    memset(ptr(world),0,worldSize);
    memset(ptr(gravity),0,8);
    memset(ptr(circle),0,0x2c);
    auto setBox=[&](float x,float y,float radius){
        w(box)=bit_cast<U>(x-radius);w(box+4)=bit_cast<U>(y-radius);
        w(box+8)=bit_cast<U>(x+radius);w(box+12)=bit_cast<U>(y+radius);
    };
    setBox(0,0,512);
    callG(worldCtor,{world,box,gravity,1});
    const U ground=w(world+0x19254), broadphase=w(world+0x191d8);
    auto addCircle=[&](float x,float y){
        w(circle+0x20)=bit_cast<U>(x);w(circle+0x24)=bit_cast<U>(y);
        w(circle+0x28)=bit_cast<U>(1.f);
        const U shape=callG(createShape,{ground,circle});
        if(!shape)fail("circle creation failed");
        return shape;
    };

    // Fill the proxy pool with separated static circles and move a high slot
    // through both sweep axes. This also exercises the contact query buffer.
    array<U,maxProxies> shapes{};
    for(U i=0;i<shapes.size();++i)shapes[i]=addCircle(float(i%32)*8,float(i/32)*8);
    if(callG(proxyCount,{world})!=maxProxies || callG(pairCount,{world})!=0)fail("proxy counts");
    const U last=shapes.back(), lastProxy=w(last+0x20)&0xffff;
    setBox(248,248,2);
    if(callG(query,{world,box,result,2})!=1 || w(result)!=last)fail("high proxy query");
    setBox(0,0,1);
    callG(moveProxy,{broadphase,lastProxy,box});
    callG(commit,{broadphase});
    if(callG(query,{world,box,result,2})!=2 || callG(pairCount,{world})!=1)fail("moved proxy query");

    const U extra=addCircle(300,300);
    if((w(extra+0x20)&0xffff)!=nullProxy || callG(proxyCount,{world})!=maxProxies)fail("full proxy pool");
    callG(destroyShape,{ground,extra});
    callG(destroyShape,{ground,last});
    shapes.back()=addCircle(300,300);
    if((w(shapes.back()+0x20)&0xffff)!=lastProxy || callG(pairCount,{world})!=0)fail("proxy reuse");
    for(U shape:shapes)callG(destroyShape,{ground,shape});
    if(callG(proxyCount,{world})!=0)fail("proxy cleanup");

    // 128 overlapping static circles produce 8128 pairs. Static contacts
    // still use the pair table and the pending pair buffer.
    for(U i=0;i<128;++i)addCircle(0,0);
    if(callG(pairCount,{world})!=8128)fail("dense pair count");
    const U added=addCircle(0,0);
    if(callG(pairCount,{world})!=maxPairs)fail("full pair pool");
    callG(destroyShape,{ground,added});
    if(callG(pairCount,{world})!=8128)fail("pair removal");
    addCircle(0,0);
    if(callG(pairCount,{world})!=maxPairs)fail("pair reuse");
    callG(worldDtor,{world});
    for(U allocation:{result,circle,gravity,box,world})freeG(allocation);
    report("Verified %u proxies and %u pairs, including queries, movement, limits and slot reuse",maxProxies,maxPairs);
}
int main(int argc,char** argv){
    const bool languages=argc==2 && !strcmp(argv[1],"--languages");
    const bool physics=argc==2 && !strcmp(argv[1],"--physics");
    testing=true;verbose=!physics;
    logfp=fopen(physics?"build/physics-pools.log":languages?"build/languages.log":"build/boot.log","wb");
    if(!logfp)return 1;
    gameRoot=fs::absolute("build");
    gameFiles::prepare();
    if(physics){initMemory();checkPhysicsPools();return 0;}
    userdata=languages?"build/tests/languages":"build/test-user";fs::create_directories(userdata);
    if(languages)stepHz=30;
    startTime=now();
    boot();
    for(frame=0;frame<300;frame++){
        draws=0;
        callG(GameRenderer_nativeRender,{jenv,clazz});
        if(languages){
            if(frame==40){checkGlyphCache();checkLanguages();return 0;}
            continue;
        }
        if(frame%20==0)report("%u draws, %u MB",draws,heapEnd>>20);
        Sleep(10);
    }
    return 0;
}
static void endScene(){}
