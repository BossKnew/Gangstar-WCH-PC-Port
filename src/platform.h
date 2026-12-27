#pragma once
#include "core.h"
#include <limits>

static string formatG(CPU& c,const char* fmt,unsigned first,U va=0){
    auto next=[&](){if(!va)return c.arg(first++);U n=w(va);va+=4;return n;};
    auto pair=[&](){if(va)va=(va+7)&~7u;else first=(first+1)&~1u;Q n=next();return n|(Q(next())<<32);};
    string out;
    while(*fmt){
        if(*fmt!='%'){out+=*fmt++;continue;}
        if(*++fmt=='%'){out+='%';++fmt;continue;}
        string f="%";
        while(*fmt && strchr(" -+#0.123456789*",*fmt)){
            if(*fmt=='*')f+=to_string(int(next()));else f+=*fmt;
            ++fmt;
        }
        int ll=0;
        while(*fmt && strchr("hlztL",*fmt)){if(*fmt=='l')ll++;++fmt;}
        char ch=*fmt;
        if(!ch)break;
        ++fmt;
        if(ll==2)f+="ll";
        f+=ch;
        char buf[4096]={};
        if(ch=='s'){U s=next();snprintf(buf,sizeof buf,f.c_str(),s?str(s):"(null)");}
        else if(strchr("fFgGeEaA",ch))snprintf(buf,sizeof buf,f.c_str(),bit_cast<double>(pair()));
        else if(ch=='p')snprintf(buf,sizeof buf,"0x%x",next());
        else if(strchr("diuxXoc",ch)){
            if(ll==2)snprintf(buf,sizeof buf,f.c_str(),pair());
            else snprintf(buf,sizeof buf,f.c_str(),next());
        }else continue;
        out+=buf;
    }
    return out;
}
static constexpr U fileBase=0x580000,fileStride=128;
static vector<FILE*> handles;
static U fileIndex(U id){return (id-fileBase)/fileStride;}
static FILE* fileG(U id){
    if(id>=obj__sF && id<obj__sF+4096)return id==obj__sF?stdin:logfp;
    const U i=fileIndex(id);
    if(id<fileBase || i>=handles.size() || !handles[i])
        fail("Bad file handle %x from %x",id,current->r[14]);
    return handles[i];
}
static string basenameG(string name){
    auto k=name.find_last_of("\\/");
    if(k!=string::npos)name.erase(0,k+1);
    if(name.empty() || name.back()=='.' || name.back()==' ' || name.find_first_of(":*?<>\"|")!=string::npos)return "";
    return name;
}
static const char* cacheRegion(string_view name){
    using namespace gameFiles;
    if(!packCount)return nullptr;
    if(name=="font01.ttf" || name=="font02.ttf"){
        // Original languages share the selector font. Japanese uses font02.
        const U lang=selectedLanguage();
        const U index=name=="font01.ttf" && lang>=stockLanguages && lang<languageTotal
            ?lang-stockLanguages:0;
        if(verbose)report("font region %s",locales[index].region);
        return locales[index].region;
    }
    // The text and its glyph lists can open before the active font changes.
    const auto dot=name.find('.');
    if(dot==name.npos)return nullptr;
    name.remove_prefix(dot+1);
    const auto extension=name.substr(0,name.find('.'));
    for(U i=0;i<packCount;++i)
        if(extension==locales[i].extension)return locales[i].region;
    return nullptr;
}
static U filenameOpen(const string& req,const char* mode){
    auto name=basenameG(req);
    if(name.empty())return 0;
    bool writeMode=strpbrk(mode,"wa+")!=nullptr;
    auto path=userdata/name;
    if(!writeMode && !fs::exists(path)){
        const char* region=cacheRegion(name);
        path=(region?gameCache/region:assets)/name;
        if(name=="newmenu_mahesh123.swf"){
            path=gameCache/"pc-menu.swf";
            if(!fs::is_regular_file(path))fail("Missing cached PC menu. Restart the game.");
        }
        if(region && !fs::is_regular_file(path))
            fail("Missing cache/%s/%s. Restart the game.",region,name.c_str());
    }
    string m=mode;if(m.find('b')==string::npos)m+='b';
    auto fp=_wfopen(path.c_str(),wstring(m.begin(),m.end()).c_str());
    if(!fp||verbose||writeMode)report("file %s %s %s",mode,req.c_str(),fp?"ok":"missing");
    if(!fp)return 0;
    size_t i=find(handles.begin(),handles.end(),nullptr)-handles.begin();
    if(i==handles.size())handles.push_back(nullptr);
    handles[i]=fp;
    if(i>=4096)fail("File limit");
    return fileBase+U(i)*fileStride;
}
static uint64_t random48=0x1234abcd330e;
static double startTime;
static Q clockMicros(){
    // Only offline --step replays derive time from the frame number.
    const Q elapsed=stepHz?Q(frame)*1000000/stepHz:Q((now()-startTime)*1000000.0);
    return 1700000000000000ull+elapsed;
}
// The ARM helpers truncate toward zero, saturate overflow and return zero
// for NaN. Test the bounds before casting, including 2^64 for uint64_t.
template<class Int> static Int aeabiTrunc(double value){
    using Range=numeric_limits<Int>;
    if(isnan(value))return 0;
    if(value<=double(Range::lowest()))return Range::lowest();
    if(value>=double(Range::max()))return Range::max();
    return Int(value);
}
static U platform(CPU& c,Import id){
    U a=c.r[0],b=c.r[1],d=c.r[2],e=c.r[3];
    switch(id){
    case I_malloc:case I__Znaj:case I__Znwj:return allocG(a);
    case I_calloc:{if(Q(a)*b>0x30000000)fail("calloc overflow");U p=allocG(a*b);memset(ptr(p),0,a*b);return p;}
    case I_free:case I__ZdlPv:case I__ZdaPv:freeG(a);return 0;
    case I_realloc:{
        if(!a)return allocG(b);
        if(!b){freeG(a);return 0;}
        if(w(a-16)>=b)return a;
        U p=allocG(b);memcpy(ptr(p),ptr(a),w(a-16));freeG(a);return p;
    }
    case I_strdup:return stringG(str(a));
    case I_memcpy:case I_memmove:if(d)memmove(ptr(a),ptr(b),d);return a;
    case I_memset:if(d)memset(ptr(a),b,d);return a;
    case I_memcmp:return memcmp(ptr(a),ptr(b),d);
    case I_memchr:return offset(memchr(ptr(a),b,d));
    case I_strlen:return U(strlen(str(a)));
    case I_strcpy:strcpy(str(a),str(b));return a;
    case I_strncpy:strncpy(str(a),str(b),d);return a;
    case I_strcat:strcat(str(a),str(b));return a;
    case I_strcmp:return strcmp(str(a),str(b));
    case I_strncmp:return strncmp(str(a),str(b),d);
    case I_strcasecmp:return _stricmp(str(a),str(b));
    case I_strncasecmp:return _strnicmp(str(a),str(b),d);
    case I_strchr:return offset(strchr(str(a),b));
    case I_strrchr:return offset(strrchr(str(a),b));
    case I_strstr:return offset(strstr(str(a),str(b)));
    case I_strcspn:return U(strcspn(str(a),str(b)));
    case I_wcslen:{U i=0;while(w(a+4*i))i++;return i;}
    case I_wcscpy:{U i=0;do{w(a+i)=w(b+i);i+=4;}while(w(b+i-4));return a;}
    case I_wcscmp:{while(w(a)&&w(a)==w(b)){a+=4;b+=4;}return w(a)-w(b);}
    case I_atol:case I_atoi:return atoi(str(a));
    case I_strtod:case I_strtol:{
        char* end;U v=id==I_strtod?c.retD(strtod(str(a),&end)):U(strtol(str(a),&end,d));
        if(b)w(b)=offset(end);return v;
    }
    case I___cxa_guard_acquire:return !ram[a];
    case I___cxa_guard_release:ram[a]=1;return 0;
    case I___aeabi_atexit:case I_getenv:case I_chdir:return 0;
    case I_sysconf:return 4096;
    case I_gettimeofday:{Q t=clockMicros();w(a)=U(t/1000000);w(a+4)=U(t%1000000);return 0;}
    case I_localtime:case I_gmtime:{
        time_t t=w(a);tm tmv{};
        if(id==I_localtime)localtime_s(&tmv,&t);else gmtime_s(&tmv,&t);
        memcpy(ram+0x512000,&tmv,sizeof tmv);return 0x512000;
    }
    case I_srand48:random48=(Q(a)<<16)|0x330e;return 0;
    case I_lrand48:random48=(0x5deece66dull*random48+11)&0xffffffffffffull;return U(random48>>17);
    case I_setjmp:memcpy(ptr(a),c.r,sizeof c.r);return 0;
    case I_longjmp:memcpy(c.r,ptr(a),sizeof c.r);return b?b:1;
    case I_qsort:{
        if(b<2||!d)return 0;
        vector<U> index(b);iota(index.begin(),index.end(),0);
        stable_sort(index.begin(),index.end(),[=](U l,U r){return int(callG(e,{a+l*d,a+r*d}))<0;});
        vector<B> tmp(b*d);
        for(U i=0;i<b;i++)memcpy(tmp.data()+i*d,ram+a+index[i]*d,d);
        memcpy(ram+a,tmp.data(),tmp.size());return 0;
    }
    case I_fopen:return filenameOpen(str(a),str(b));
    case I_fclose:{auto f=fileG(a);if(f==logfp || f==stdin)return 0;handles[fileIndex(a)]=nullptr;return fclose(f);}
    case I_fseek:return fseek(fileG(a),int(b),d);
    case I_ftell:return ftell(fileG(a));
    case I_feof:return feof(fileG(a));
    case I_fflush:return fflush(a?fileG(a):nullptr);
    case I_fread:return U(fread(ptr(a),b,d,fileG(e)));
    case I_fwrite:return U(fwrite(ptr(a),b,d,fileG(e)));
    case I_fputs:return fputs(str(a),fileG(b));
    case I_remove:{auto name=basenameG(str(a));return !name.empty() && _wremove((userdata/name).c_str())==0?0:~0u;}
    case I_sprintf:case I_snprintf:case I_vsprintf:case I_vsnprintf:{
        bool bounded=id==I_snprintf||id==I_vsnprintf;
        auto s=formatG(c,str(bounded?d:b),bounded?3:2,id==I_vsprintf?d:id==I_vsnprintf?e:0);
        if(a && (!bounded||b)){auto n=bounded?min(U(s.size()),b-1):U(s.size());memcpy(ptr(a),s.data(),n);ram[a+n]=0;}
        return U(s.size());
    }
    case I_printf:case I_vprintf:case I___android_log_print:case I_fprintf:{
        int first=id==I___android_log_print?2:id==I_fprintf?1:0;
        string s=formatG(c,str(c.arg(first)),first+1,id==I_vprintf?b:0);
        if(id==I_fprintf)fputs(s.c_str(),fileG(a));
        else if(verbose || id==I___android_log_print)report("game %s",s.c_str());
        return U(s.size());
    }
    case I_fscanf:case I_sscanf:{
        void* v[12];for(int j=0;j<12;j++)v[j]=ptr(c.arg(2+j));
        #define SCAN_ARGS str(b),v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11]
        return id==I_fscanf?fscanf(fileG(a),SCAN_ARGS):sscanf(str(a),SCAN_ARGS);
        #undef SCAN_ARGS
    }
    case I_puts:if(verbose)report("game %s",str(a));return 0;
    case I_putchar:return a;
    case I___aeabi_idiv:case I___aeabi_idivmod:{
        if(!b)return 0;auto aa=int64_t(int(a)),bb=int64_t(int(b));c.r[1]=U(aa%bb);return U(aa/bb);
    }
    case I___aeabi_uidiv:case I___aeabi_uidivmod:if(!b)return 0;c.r[1]=a%b;return a/b;
    case I___aeabi_lmul:return c.ret64(c.wide(0)*c.wide(2));
    case I___aeabi_f2iz:return U(aeabiTrunc<int32_t>(c.f(0)));
    case I___aeabi_f2uiz:return aeabiTrunc<U>(c.f(0));
    case I___aeabi_f2d:return c.retD(c.f(0));
    case I___aeabi_d2f:return bit_cast<U>(float(c.dbl(0)));
    case I___aeabi_i2d:return c.retD(int(a));
    case I___aeabi_ui2d:return c.retD(a);
    case I___aeabi_ul2d:return c.retD(double(c.wide(0)));
    case I___aeabi_d2iz:return U(aeabiTrunc<int32_t>(c.dbl(0)));
    case I___aeabi_d2uiz:return aeabiTrunc<U>(c.dbl(0));
    case I___aeabi_d2ulz:return c.ret64(aeabiTrunc<Q>(c.dbl(0)));
    case I___aeabi_dcmpun:return isnan(c.dbl(0))||isnan(c.dbl(2));
    case I___aeabi_dcmpeq:return c.dbl(0)==c.dbl(2);
    case I___aeabi_dcmpge:return c.dbl(0)>=c.dbl(2);
    case I___aeabi_dcmpgt:return c.dbl(0)>c.dbl(2);
    case I___aeabi_dcmple:return c.dbl(0)<=c.dbl(2);
    case I___aeabi_dcmplt:return c.dbl(0)<c.dbl(2);
    case I___aeabi_dadd:return c.retD(c.dbl(0)+c.dbl(2));
    case I___aeabi_dsub:return c.retD(c.dbl(0)-c.dbl(2));
    case I___aeabi_dmul:return c.retD(c.dbl(0)*c.dbl(2));
    case I___aeabi_ddiv:return c.retD(c.dbl(0)/c.dbl(2));
    case I___isfinitef:return isfinite(c.f(0));
    #define MATH1(fn) case I_##fn:return c.retD(fn(c.dbl(0)));case I_##fn##f:return bit_cast<U>(fn(c.f(0)))
    #define MATH2(fn) case I_##fn:return c.retD(fn(c.dbl(0),c.dbl(2)));case I_##fn##f:return bit_cast<U>(fn(c.f(0),c.f(1)))
    MATH1(sqrt);MATH1(sin);MATH1(cos);MATH1(tan);MATH1(atan);MATH1(asin);MATH1(acos);
    MATH1(floor);MATH1(ceil);MATH1(log);MATH1(exp);MATH2(pow);MATH2(fmod);MATH2(atan2);
    case I_exit:report("guest exit %u",a);ExitProcess(a);
    default:
        if(importNames[id][0]=='g' && importNames[id][1]=='l')return graphics(c,id);
        fail("unsupported import %s lr=%x",importNames[id],c.r[14]);
    }
}
struct Method {string name,sig;int hits=0;};
static vector<Method> methods(1);
static U audioCall(const string&,CPU&);
static U java(CPU& c,U id){
    U b=c.r[1],d=c.r[2],e=c.r[3];
    switch(id){
    case 6:case 21:case 25:case 31:return b;
    case 22:case 23:case 169:case 170:return 0;
    case 33:case 113:{
        methods.push_back({str(d),str(e)});
        if(verbose)report("JNI %s %s",str(d),str(e));
        return U(methods.size()-1);
    }
    case 167:case 163:return b;
    case 168:case 164:if(d)ram[d]=0;return b;
    default:
        if(((id>=114 && id<=143)||(id>=34 && id<=63)) && d<methods.size()){
            auto& method=methods[d];auto& n=method.name;
            if(verbose && method.hits++<3)report("call %s %x %x %x",n.c_str(),e,c.arg(4),c.arg(5));
            if(n=="exit" || n=="Exit" || n=="exitGame")closing=true;
            if(n=="IsVideoPlayDone")return 1;
            if(!n.empty() && method.sig.ends_with("Ljava/lang/String;"))return stringG("");
            if(n.find("Sound")!=string::npos||n.find("Volume")!=string::npos||n.find("Media")!=string::npos||n.find("Pitch")!=string::npos)
                return audioCall(n,c);
            // APK classes.dex uses English=0, initial m_playMode=0 and isDemo()=false.
            return 0;
        }
        fail("JNI slot %u from %x",id,c.r[14]);
    }
}
static void boot(){
    initMemory();
    callG(GameGLSurfaceView_nativeResume,{jenv,clazz});
    callG(GameRenderer_nativeGetJNIEnv,{jenv,clazz});
    callG(GLMediaPlayer_nativeInit,{jenv,clazz,0});
    callG(Gangstar_nativeInit,{jenv,clazz,0});
    report("JNI methods %zu",methods.size()-1);
    callG(GameRenderer_nativeInit,{jenv,clazz,1,1024,600});
    callG(GameRenderer_nativeResize,{jenv,clazz,1024,600});
    report("GameRenderer started");
}
