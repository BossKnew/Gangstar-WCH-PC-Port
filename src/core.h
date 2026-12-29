#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <windowsx.h>
#include <d3d12.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <timeapi.h>
#include <cstdio>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cmath>
#include <bit>
#include <algorithm>
#include <filesystem>
#include <vector>
#include <array>
#include <string>
#include <map>
#include <set>
#include <numeric>
#include <fstream>
#include "imports.h"

using namespace std;
namespace fs=std::filesystem;
using U=uint32_t;
using Q=uint64_t;
using B=uint8_t;
struct CPU {
    U r[16]{};
    B *mem;
    const B **table;
    U flags=0x100; // Saved LAHF byte and OF bit. x86 CF is inverted ARM C.
    U arg(unsigned i) const {return i<4?r[i]:*(U*)(mem+r[13]+4*(i-4));}
    float f(unsigned i) const {return bit_cast<float>(arg(i));}
    Q wide(int i) const {return Q(arg(i))|(Q(arg(i+1))<<32);}
    double dbl(int i) const {return bit_cast<double>(wide(i));}
    U ret64(Q q){r[1]=U(q>>32);return U(q);}
    U retD(double d){return ret64(bit_cast<Q>(d));}
};
static_assert(offsetof(CPU,table)==72 && offsetof(CPU,flags)==80 && sizeof(void*)==8);
extern "C" {
    void armRun(CPU*);
    extern const B armTrap[];
    extern const U armMap[];
}
static constexpr U jenv=0x510000, clazz=0x511000, stackTop=0x7fff0000, stopVA=0x8000;
// Shared addresses in libsanangeles.so 3.1.2.
namespace guest {
constexpr U gameApp=0x4a38d8, worldTime=0x4a3b7c; // Application and GS3DStuff::lastTime
constexpr U menus=0x4a4bbc; // MenuManager::getInstance() static object
constexpr U cameraManager=0x4a707c, objectManager=0x4a5bb0; // Pointers to the active managers
constexpr U gameStateVtable=0x498098;
}
static B *ram;
static const B **jumpTable;
static U frame, draws, triangles, textures, gpuErrors;
static constexpr U defaultFps=60;
static U fpsCap=defaultFps,stepHz=0;
static bool verbose,closing,muted,testing,probeAf;
static double deadline,pacedWait;
static B armImage[imageSize];
static fs::path assets,userdata,gameRoot,gameCache;
static FILE* logfp;
static inline double now(){
    static double scale=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return 1.0/f.QuadPart;}();
    LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart*scale;
}
static void report(const char* fmt,...){
    va_list args;va_start(args,fmt);
    if(logfp){
        // Keep records intact while the startup workers share the log.
        _lock_file(logfp);
        fprintf(logfp,"[%u] ",frame);vfprintf(logfp,fmt,args);fputc('\n',logfp);fflush(logfp);
        _unlock_file(logfp);
    }
    va_end(args);
}
template<class... Args> [[noreturn]] static void fail(const char* fmt, Args... args) {
    char s[1024];snprintf(s,sizeof s,fmt,args...);report("FATAL %s",s);
    if(!testing) MessageBoxA(0,s,"Gangstar WCH",MB_ICONERROR);
    ExitProcess(2);
}
static void saveBitmap(const char* name,U width,U height,const void* bgra){
    FILE* fp=_wfopen((gameRoot/name).c_str(),L"wb");if(!fp)fail("Cannot create %s",name);
    U bytes=width*height*4;
    BITMAPFILEHEADER bf{0x4d42,bytes+54,0,0,54};
    BITMAPINFOHEADER bi{40,LONG(width),-LONG(height),1,32};
    fwrite(&bf,1,14,fp);fwrite(&bi,1,40,fp);
    fwrite(bgra,1,bytes,fp);fclose(fp);
}
#include "runtime.h"
static char* str(U p){return p?(char*)(ram+p):nullptr;}
static B* ptr(U p){return p?ram+p:nullptr;}
static U offset(const void* p){return p?U((const B*)p-ram):0;}
static U& w(U p){return *(U*)(ram+p);}
static U selectedLanguage(){
    const U manager=w(guest::gameApp+0x44); // Application::GetInstance()->StringManager
    return manager?w(manager+4):0;
}
static CPU *current;
static U guestpc(uintptr_t rip){
    auto delta=rip-(uintptr_t)armRun;
    if(delta>0x1000000)return 0;
    U best=0, address=0;
    for(U i=0;i<(textEnd-textStart)/2;++i)
        if(armMap[i]<=delta && armMap[i]>best){best=armMap[i];address=textStart+2*i;}
    return address;
}
static LONG CALLBACK onFault(EXCEPTION_POINTERS* p){
    auto& e=*p->ExceptionRecord;
    if(e.ExceptionCode!=EXCEPTION_ACCESS_VIOLATION && e.ExceptionCode!=EXCEPTION_ILLEGAL_INSTRUCTION
        && e.ExceptionCode!=EXCEPTION_INT_DIVIDE_BY_ZERO)return EXCEPTION_CONTINUE_SEARCH;
    auto& c=*p->ContextRecord;
    U pc=guestpc(c.Rip);
    if(!pc && !current)return EXCEPTION_CONTINUE_SEARCH;
    report("FAULT %08x rip=%llx va=%08x guestAccess=%llx lr=%x sp=%x r0..7=%x %x %x %x %x %x %x %x",
        e.ExceptionCode,c.Rip,pc,e.ExceptionInformation[1]-(Q)ram,U(c.R13),U(c.R15),
        U(c.Rax),U(c.Rdx),U(c.Rbx),U(c.Rsi),U(c.Rdi),U(c.R8),U(c.R9),U(c.R10));
    if(current)report("last host pc=%x lr=%x args=%x %x %x %x",current->r[15],current->r[14],current->r[0],current->r[1],current->r[2],current->r[3]);
    if(pc && c.R15>=stackTop-0xff0000 && c.R15<stackTop){
        for(U a=U(c.R15);a<min(stackTop,U(c.R15)+1024);a+=4)
            if(w(a)>=textStart && w(a)<textEnd && (w(a)&1))report("  stack +%x: %x",a-U(c.R15),w(a));
    }
    ExitProcess(3);
}
// Size classes keep the allocator's metadata out of Android's libc.
static U heapEnd=0x1000000, heapCommitted=heapEnd;
static U bins[256];
static U allocG(U n){
    if(n>0x30000000)fail("allocation %u at %x",n,current?current->r[14]:0);
    U step=1u<<max(4,int(bit_width(n))-4);
    U size=max(16u,(n+step-1)&~(step-1));
    U cls=bit_width(size)*8+(size>>max(0,int(bit_width(size))-4))%8;
    U p=bins[cls];
    if(p){bins[cls]=w(p-4);if(w(p-16)!=size)fail("heap corrupt %x %u/%u",p,size,w(p-16));}
    else {
        p=heapEnd+16;heapEnd=p+size;
        if(heapEnd>0x70000000)fail("Guest heap exhausted");
        if(heapEnd>heapCommitted){
            U until=(heapEnd+0xfffff)&~0xfffff;
            if(!VirtualAlloc(ram+heapCommitted,until-heapCommitted,MEM_COMMIT,PAGE_READWRITE))fail("Guest commit");
            heapCommitted=until;
        }
        w(p-16)=size;w(p-12)=cls;
    }
    w(p-8)=0x47574348;
    return p;
}
static void freeG(U p){
    if(!p)return;
    if(p<0x1000010 || p>=heapEnd || w(p-8)!=0x47574348)fail("invalid free %x caller %x",p,current->r[14]);
    w(p-8)=0;U& head=bins[w(p-12)];w(p-4)=head;head=p;
}
static U stringG(const char* s){U p=allocG(U(strlen(s)+1));strcpy(str(p),s);return p;}
static U callG(U pc,initializer_list<U> args={});
namespace pcInput { static bool advanceRequested; }
#include "world_settings.h"
#include "view_distance.h"
#include "shadow_scene.h"
#ifdef WCH_SHADOW_AUDIT
#include "shadow_audit.h"
#endif
#include "population.h"
#include "pc_options.h"
#include "font_atlas.h"
#include "mouse_look.h"
static U graphics(CPU&,Import);
static U platform(CPU&,Import);
static U java(CPU&,U);
static void endScene();
static U callG(U pc,initializer_list<U> args){
    CPU c{};c.mem=ram;c.table=jumpTable;c.r[15]=pc;c.r[14]=stopVA;
    auto outer=current;
    U sp=outer?outer->r[13]-256:stackTop;
    c.r[13]=sp;
    U i=0;
    for(U a:args){if(i<4)c.r[i]=a;else w(sp+4*(i-4))=a;++i;}
    current=&c;
    for(;;){
        armRun(&c);
        U a=c.r[15];
        if(a==stopVA)break;
        c.r[15]=c.r[14];
        if(a>=0x10000 && a<0x10000+4*I_count){
            auto id=Import((a-0x10000)/4);
            c.r[0]=platform(c,id);
        }else if(a>=0x20000 && a<0x20400)c.r[0]=java(c,(a-0x20000)/4);
        else if(a==0x30000){endScene();c.r[15]=endSceneResume;}
        else if(a==0x30004){
            if(shadowScene::active)shadowScene::observe(c.r[4],c.r[0]);
#ifdef WCH_SHADOW_AUDIT
            shadowAudit::collect(c.r[4],c.r[0]);
#endif
            viewDistance::begin(c.r[0]);c.r[15]=0x2beeb5;
        }
        else if(a==0x30008){viewDistance::end();c.r[15]=0x2bf14d;}
        else if(a==0x3000c){population::preparePool(c.r[1]);c.r[15]=0x2eee17;}
        else if(a==0x30010){mouseLook::apply(c.r[4],bit_cast<float>(c.r[6]));c.r[15]=0x31e33d;}
        else if(a==0x30014)c.r[15]=population::canTake(c.r[7],c.r[5])?0x2eef27:0x2eef21;
        else if(a==0x30018){
            // Preserve ScriptManager's return value and per-command flag.
            ram[c.r[0]+0x18]=pcInput::advanceRequested;
            c.r[0]=pcInput::advanceRequested;
            pcInput::advanceRequested=false;
        }
        else if((a>=0x3001c && a<=0x30034) || a==0x3004c || a==0x30050)pcOptions::menuCall(a,c);
        else if(a==0x30038){glyphs::capture(c);c.r[15]=0x39e2d5;}
        else if(a==0x3003c||a==0x30040){
            glyphs::atlases.erase(c.r[0]);
            c.r[15]=a==0x3003c?0x3c94a3:0x3917f3;
        }
        else if(a==0x30044){
            report("Box2D proxy pool full");
            c.r[8]=0xffff; // b2_nullProxy, returned by the original epilogue
            c.r[15]=0x3dedd5;
        }
        else if(a==0x30048){
            static U lastPairOverflowFrame=~0u;
            if(lastPairOverflowFrame!=frame)report("Box2D pair pool full");
            lastPairOverflowFrame=frame;
            c.r[0]=0;
            c.r[15]=0x3e6d97;
        }
        else if(a==0x30054){
            U& selected=w(c.r[6]+12);
            if(selected>=w(languageCount))selected=0;
            c.r[1]=selected;c.r[15]=0x32ddf1;
        }
        else fail("unmapped target %x lr %x sp %x r0..3 %x %x %x %x",a,c.r[14],c.r[13],c.r[0],c.r[1],c.r[2],c.r[3]);
    }
    current=outer;
    if(c.r[13]!=sp)fail("unbalanced stack %x in %x",c.r[13],pc);
    return c.r[0];
}
static void initMemory(){
    ram=(B*)VirtualAlloc(nullptr,0x100010000ull,MEM_RESERVE,PAGE_NOACCESS);
    if(!ram || !VirtualAlloc(ram+0x1000,0x800000-0x1000,MEM_COMMIT,PAGE_READWRITE)
        || !VirtualAlloc(ram+0x7f000000,0x1000000,MEM_COMMIT,PAGE_READWRITE))fail("Guest address space unavailable");
    memcpy(ram+0x1000,armImage+0x1000,imageSize-0x1000);
    w(languageCount)=gameFiles::languageTotal;
    w(languageTable+4*gameFiles::languageTotal)=0;
    jumpTable=(const B**)VirtualAlloc(nullptr,0x1000000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!jumpTable)fail("Dispatch table allocation failed");
    fill_n(jumpTable,0x200000,armTrap);
    for(U a=textStart;a<textEnd;a+=2)jumpTable[a/2]=(const B*)armRun+armMap[(a-textStart)/2];
    DWORD old;
    VirtualProtect(jumpTable,0x1000000,PAGE_READONLY,&old);
    w(obj__stack_chk_guard)=0x597e23cf;
    w(jenv)=jenv+0x100;
    for(int i=0;i<256;i++)w(w(jenv)+4*i)=0x20000+4*i;
    for(U p:{obj_ctype_,obj_toupper_tab_,obj_tolower_tab_}) w(p)=p+16;
    for(U i=0;i<256;i++){
        ram[obj_ctype_+17+i]=(isupper(i)?1:0)|(islower(i)?2:0)|(isdigit(i)?4:0)|(isspace(i)?8:0)|
            (ispunct(i)?16:0)|(iscntrl(i)?32:0)|(isxdigit(i)?64:0)|(i==' '?128:0);
        *(uint16_t*)(ram+obj_toupper_tab_+2*i+18)=toupper(i);
        *(uint16_t*)(ram+obj_tolower_tab_+2*i+18)=tolower(i);
    }
    AddVectoredExceptionHandler(1,onFault);
    for(U i=0;i<ctorCount;i++){
        U a=w(ctors+i*4);
        if(a && a!=~0u)callG(a);
    }
    report("Completed %u ELF constructors",ctorCount);
    population::apply(worldSettings);
}
