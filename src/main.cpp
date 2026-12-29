#include "platform.h"
#include "gles.h"
#include "audio.h"
#include "intro.h"
#include <charconv>
#include <future>

struct ReplayInput {int id,action,x,y;};
static multimap<U,ReplayInput> script;
static bool fullscreen=false,requestShot=false;
static WINDOWPLACEMENT normalPlacement{sizeof(WINDOWPLACEMENT)};
static HMONITOR windowMonitor;
static U windowedWidth;
static HWND window=nullptr;
static intro::Movie* startup;
static bool driving=false;
static void stabilizePhysics(){
    // GS3DStuff::update adds whole milliseconds to a 1/60 s accumulator.
    // Rounding can give 0/2 steps at 60 FPS or 1/3 at 30 FPS, visible as
    // uneven travel. Leave margin on both sides of the next physics tick.
    // Undo the previous offset first so time never drifts or gets discarded.
    static float offset=0.f;
    constexpr float halfStep=.5f/60.f,limit=.004f;
    U& accumulator=w(guest::gameApp+0x60);
    const float remaining=bit_cast<float>(accumulator)-offset;
    offset=clamp(halfStep-remaining,-limit,limit);
    accumulator=bit_cast<U>(remaining+offset);
}
static U playerAddress(){
    U p=w(0x4a3b70); // GS3DStuff::playerTest
    return p>=0x1000000 && p<=heapEnd-0x114?p:0;
}
static bool inVehicle(){
    U p=playerAddress();
    if(!p)return false;
    if(verbose && frame%60==0)report("player=%x car=%x flags=%x %x",p,w(p+0xe0),w(p+0x10c),w(p+0x110));
    return (w(p+0x110)&0x400) && w(p+0xe0);
}
#include "pc_input.h"
// Test runs only. Sample the game's own clocks after nativeRender, independently
// of the host's Present timing. Offsets are specific to libsanangeles.so 3.1.2.
static void logGameTime(FILE* csv){
    constexpr U ticksPerFrame=0x4a3a48;
    fprintf(csv,",%u,%u,%u",w(ticksPerFrame),w(guest::worldTime),w(guest::gameApp+0x64));
    U player=playerAddress(),body=player?w(player+0xd8):0;
    // The on-foot body stays parked at the door while the vehicle moves.
    U car=driving && player?w(player+0xe0):0;
    if(pcInput::valid(car,0x2a0))body=w(car+0x29c);
    if(body>=0x1000000 && body<=heapEnd-12)
        fprintf(csv,",%.6f,%.6f",bit_cast<float>(w(body+4)),bit_cast<float>(w(body+8)));
    else fputs(",,",csv);
    population::sample(csv);
    U manager=w(guest::cameraManager);
    U camera=pcInput::valid(manager,0x18)?w(manager+0x14):0;
    if(pcInput::valid(camera,0x1c) && pcInput::valid(player,0x12c))
        fprintf(csv,",%u,%.7f,%u",w(manager+0x10),mouseLook::facing(camera),w(player+0x128));
    else fputs(",,,",csv);
    // Sample SoundManager itself so replays check playback independently of the HUD.
    U sound=w(0x4a96c0);
    if(driving && pcInput::valid(sound,0x98))
        fprintf(csv,",%u,%u,%.3f",w(sound+0x38)&1,w(sound+0x34),mouseLook::number(sound+0x94));
    else fputs(",,,",csv);
}
static void logPresentation(FILE* csv){
    fputc(',',csv);
    UINT submitted=0;
    if(dx.swapchain && SUCCEEDED(dx.swapchain->GetLastPresentCount(&submitted)))
        fprintf(csv,"%u",submitted);
    DXGI_FRAME_STATISTICS stats{};
    if(dx.swapchain && SUCCEEDED(dx.swapchain->GetFrameStatistics(&stats)))
        fprintf(csv,",%u,%u",stats.PresentCount,stats.PresentRefreshCount);
    else fputs(",,",csv);
}
static RECT windowRect(RECT work,RECT previous,UINT dpi){
    // The swap chain keeps the selected resolution. Fit its entire image
    // inside the work area after reserving the caption and resize borders.
    RECT frame{};
    if(!AdjustWindowRectExForDpi(&frame,WS_OVERLAPPEDWINDOW,FALSE,0,dpi))
        fail("Cannot measure window frame %u",GetLastError());
    const LONG borderX=frame.right-frame.left,borderY=frame.bottom-frame.top;
    LONG w=min(LONG(pcOptions::width),max(1L,work.right-work.left-borderX));
    LONG h=min(LONG(pcOptions::height()),max(1L,work.bottom-work.top-borderY));
    if(w*9>h*16)w=MulDiv(h,16,9);
    else h=MulDiv(w,9,16);
    // Centre a fitted window. Keep the user's centre for smaller presets.
    if(w<LONG(pcOptions::width) || h<LONG(pcOptions::height()))previous=work;
    w+=borderX;h+=borderY;
    LONG x=clamp((previous.left+previous.right-w)/2,work.left,max(work.left,work.right-w));
    LONG y=clamp((previous.top+previous.bottom-h)/2,work.top,max(work.top,work.bottom-h));
    return {x,y,x+w,y+h};
}
static void applyWindowMode(HWND hwnd){
    if(!hwnd)return;
    const bool switching=fullscreen!=pcOptions::borderless;
    if(windowMonitor && !switching && (fullscreen || windowedWidth==pcOptions::width || IsZoomed(hwnd)))return;
    if(IsIconic(hwnd))return;
    HMONITOR monitor=MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof mi};
    if(!GetMonitorInfo(monitor,&mi))return;
    if(!windowMonitor){
        windowMonitor=monitor;
        windowedWidth=0;
        const auto r=mi.rcMonitor;
        pcOptions::setMonitorSize(r.right-r.left,r.bottom-r.top);
        if(!startup && pcOptions::page==2)dx.needsRefresh=true;
    }
    UINT flags=SWP_NOACTIVATE|SWP_NOZORDER;
    if(switching){
        fullscreen=pcOptions::borderless;
        if(fullscreen)GetWindowPlacement(hwnd,&normalPlacement);
        LONG style=fullscreen?WS_POPUP:WS_OVERLAPPEDWINDOW;
        if(IsWindowVisible(hwnd))style|=WS_VISIBLE;
        SetWindowLongPtr(hwnd,GWL_STYLE,style);
        flags|=SWP_FRAMECHANGED;
        historyReset=true;
        report("Window borderless=%d",fullscreen);
    }
    if(fullscreen){
        const auto r=mi.rcMonitor;
        SetWindowPos(hwnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,flags);
    }else if(switching && (windowedWidth==pcOptions::width || normalPlacement.showCmd==SW_SHOWMAXIMIZED)){
        // Restore manual placement only when it still applies. A borderless
        // launch has no previous window size, so go straight to the fitted one.
        SetWindowPlacement(hwnd,&normalPlacement);
        SetWindowPos(hwnd,nullptr,0,0,0,0,flags|SWP_NOMOVE|SWP_NOSIZE);
    }else if(!IsZoomed(hwnd)){
        RECT previous=mi.rcWork;
        if(windowedWidth && !switching)GetWindowRect(hwnd,&previous);
        const auto r=windowRect(mi.rcWork,previous,GetDpiForWindow(hwnd));
        if(SetWindowPos(hwnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,flags))
            windowedWidth=pcOptions::width;
    }
}
static LRESULT CALLBACK windowProc(HWND h,UINT message,WPARAM key,LPARAM data){
    // Defer changes to the game thread's frame boundary, outside the guest
    // and the asynchronous startup of the renderer.
    if(message==WM_DISPLAYCHANGE || message==WM_DPICHANGED ||
       (message==WM_SETTINGCHANGE && key==SPI_SETWORKAREA) ||
       (message==WM_MOVE && windowMonitor && !IsIconic(h) &&
        MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST)!=windowMonitor))
        windowMonitor=nullptr;
    if(startup){
        if(message==WM_PAINT){
            PAINTSTRUCT paint{};
            auto dc=BeginPaint(h,&paint);
            RECT area{};GetClientRect(h,&area);
            startup->paint(dc,area.right,area.bottom);
            EndPaint(h,&paint);
            return 0;
        }
        if(message==WM_SIZE)InvalidateRect(h,nullptr,FALSE);
        const bool press=message==WM_KEYDOWN && !(data&(1<<30));
        if(message==WM_CLOSE || (press && key==VK_ESCAPE)){
            closing=true;ShowWindow(h,SW_HIDE);return 0;
        }
        // A held key, a drag, or a click during loading must never carry
        // through to the skip gate or to the game's initial menu.
        if(message==WM_LBUTTONDOWN || (press && (key==VK_RETURN || key==VK_BACK ||
           key==VK_SPACE || key=='F' || key=='E' || key==VK_TAB))){
            if(startup->canSkip)startup->skip=true;
            else if(verbose)report("Intro input ignored during startup");
            return 0;
        }
        if(message==WM_SETCURSOR && LOWORD(data)==HTCLIENT){
            SetCursor(LoadCursor(nullptr,startup->canSkip?IDC_ARROW:IDC_APPSTARTING));return TRUE;
        }
        return DefWindowProcW(h,message,key,data);
    }
    switch(message){
    case WM_ENTERSIZEMOVE:case WM_SIZE:
        historyReset=true;
        break;
    case WM_CLOSE:closing=true;return 0;
    case WM_KILLFOCUS:case WM_CANCELMODE:pcInput::reset();break;
    case WM_CAPTURECHANGED:pcInput::endDrag();break;
    case WM_SETCURSOR:
        if(pcInput::relative && LOWORD(data)==HTCLIENT){SetCursor(nullptr);return TRUE;}
        break;
    case WM_INPUT:pcInput::rawMouse(HRAWINPUT(data));break;
    case WM_MOUSEWHEEL:
        if(pcInput::relative || pcInput::game.mode==pcInput::Mode::ui){
            pcInput::wheel+=GET_WHEEL_DELTA_WPARAM(key);return 0;
        }
        break;
    case WM_SYSKEYDOWN:case WM_SYSKEYUP:
        if(key==VK_MENU){pcInput::key(VK_MENU,message==WM_SYSKEYDOWN);return 0;}
        if(message==WM_SYSKEYUP)pcInput::key(U(key),false);
        break;
    case WM_KEYUP:pcInput::key(U(key),false);return 0;
    case WM_KEYDOWN:
        if(data&(1<<30))return 0;
        pcInput::key(U(key),true);
        if(key==VK_ESCAPE && !pcInput::gameStarted)closing=true;
        if(key==VK_F12)requestShot=true;
        return 0;
    case WM_RBUTTONDOWN:case WM_RBUTTONUP:
        if(pcInput::relative)pcInput::key(VK_RBUTTON,message==WM_RBUTTONDOWN);
        return 0;
    case WM_LBUTTONDOWN:case WM_MOUSEMOVE:case WM_LBUTTONUP:{
        if(pcInput::relative){
            if(message!=WM_MOUSEMOVE)pcInput::key(VK_LBUTTON,message==WM_LBUTTONDOWN);
            return 0;
        }
        if(message==WM_LBUTTONDOWN){SetCapture(h);pcInput::dragging=true;}
        if(!pcInput::dragging)break;
        RECT r;GetClientRect(h,&r);
        int x=clamp(int(GET_X_LPARAM(data)*1024/max(r.right,1L)),0,1023);
        int y=clamp(int(GET_Y_LPARAM(data)*600/max(r.bottom,1L)),0,599);
        pcInput::point(float(x),float(y),message!=WM_LBUTTONUP);
        if(message==WM_LBUTTONUP){pcInput::dragging=false;ReleaseCapture();}
        return 0;
    }
    }
    return DefWindowProcW(h,message,key,data);
}
static HWND openWindow(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW wc{};wc.hInstance=GetModuleHandle(nullptr);wc.lpfnWndProc=windowProc;
    wc.lpszClassName=L"GangstarWCH";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(1));
    RegisterClassW(&wc);
    // Size the hidden window on its actual monitor before the first frame.
    auto h=CreateWindowW(wc.lpszClassName,L"Gangstar West Coast Hustle  |  Direct3D 12",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,nullptr,nullptr,wc.hInstance,nullptr);
    if(!h)fail("Cannot create window %u",GetLastError());
    RAWINPUTDEVICE mouse{1,2,0,h};
    pcInput::raw=RegisterRawInputDevices(&mouse,1,sizeof mouse)!=FALSE;
    return h;
}
static void pump(){
    MSG msg;
    while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
}
static void startGame(bool offscreen,bool hidden,bool debug,U limit,bool playIntro,U introFrames,
                      const string& tag,double launchTime){
    intro::Movie movie;
    startup=&movie;
    if(!offscreen)window=openWindow();
    applyWindowMode(window);
    report("PC display %ux%u vsync=%d fullscreen=%d fps=%u",pcOptions::width,pcOptions::height(),
           pcOptions::verticalSync,pcOptions::borderless,pcOptions::cap);
    // Reveal the window with its first movie frame.
    HWND display=hidden?nullptr:window;
    // Keep dispatching window messages even without a movie: creating a
    // DXGI swap chain on the graphics worker can call into the window thread.
    auto graphics=async(launch::async,[limit,debug]{dx.init(window,limit,debug);});
    audio::init();
    auto sounds=async(launch::async,audio::loadClips);
    bool playing=playIntro && movie.start();
    if(playIntro && !playing){movie.stop();report("Intro unavailable, continuing startup");}
    if(display && !playing)ShowWindow(display,SW_SHOW);
    double readyAt=0;
    while(!readyAt || playing){
        pump();
        if(!readyAt && graphics.wait_for(chrono::milliseconds(0))==future_status::ready &&
                       sounds.wait_for(chrono::milliseconds(0))==future_status::ready){
            graphics.get();sounds.get();
            if(closing)break;
            // The guest and the first command list stay on the game thread.
            startTime=now();dx.begin();boot();
            readyAt=now();
            report("Startup ready %.1f ms, MP4 frames=%u",1000*(readyAt-launchTime),movie.frames);
        }
        if(playing && readyAt && movie.frames && !movie.canSkip){
            pump(); // discard presses queued during boot
            movie.canSkip=true;
            if(display && GetCursor()==LoadCursor(nullptr,IDC_APPSTARTING))
                SetCursor(LoadCursor(nullptr,IDC_ARROW));
            report("Intro skip enabled at frame %u",movie.frames);
        }
        if(playing && (closing || movie.skip || !movie.step(display,introFrames,tag,launchTime))){
            movie.stop();playing=false;
            if(display && !closing && !movie.frames)ShowWindow(display,SW_SHOW);
        }
        if(!playing && !readyAt)MsgWaitForMultipleObjects(0,nullptr,FALSE,8,QS_ALLINPUT);
    }
    if(playing)movie.stop();
    // Watching the rest of the movie must not advance the guest's clock.
    if(readyAt)startTime+=now()-readyAt;
    startup=nullptr;
}
static void shutdownGame(const string& tag,FILE* csv=nullptr){
#ifdef WCH_SHADOW_AUDIT
    shadowAudit::close();
#endif
    dx.shutdown(tag);
    audio::finish();
    if(csv){
        report("Draw distance scale=%.9g applied frames=%u",worldSettings.drawDistance,viewDistance::applied);
        const auto& haze=worldSettings.effectiveHaze();
        report("Distance haze %.2f preset=%s start=%.0f softness=%.0f halfDistance=%.0f",
            haze.curve.opacity,haze.key.data(),haze.curve.start,haze.curve.softness,haze.curve.halfDistance);
        if(verbose)es::saveStats(gameRoot/(tag+"-gl.csv"));
        report("complete frames=%u textures=%u pipelines=%zu unsupported=%u",frame,textures,dx.states.size(),gpuErrors);
        fclose(csv);
    }
    fclose(logfp);logfp=nullptr;
    if(window)DestroyWindow(window);
    timeEndPeriod(1);
}
int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int){
    double launchTime=now();
    wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
    gameRoot=fs::path(exe).parent_path();
    fs::current_path(gameRoot);
    bool offscreen=false,hidden=false,skipIntro=false,stepClock=false,debug=false,verify=false;
    set<pcOptions::Setting> overrides;
    float trafficOverride=0,pedestrianOverride=0;
    U introFrames=0;
    U limit=0;set<U> shots;string tag="run",profile="test-user";
    for(int i=1;i<__argc;i++){
        string a=__argv[i];
        auto arg=[&](){return ++i<__argc?__argv[i]:"";};
        if(a=="--frames"){testing=true;limit=atoi(arg());}
        if(a=="--verify-files"){testing=true;verify=true;}
        if(a=="--offscreen")offscreen=true;
        if(a=="--d3d-debug")debug=true;
        if(a=="--skip-intro")skipIntro=true;
        if(a=="--no-smaa"){pcOptions::smaa=false;overrides.insert(pcOptions::aa);}
        if(a=="--intro-frames")introFrames=atoi(arg());
        if(a=="--hidden")hidden=true;
        if(a=="--trace")verbose=true;
        if(a=="--step")stepClock=true;
        if(a=="--probe-af")probeAf=true;
        if(a=="--inspect-depth")dx.fx.visualize=1;
        if(a=="--inspect-normals")dx.fx.visualize=2;
        if(a=="--inspect-gi")dx.fx.visualize=3;
        if(a=="--inspect-gi-linear")dx.fx.inspectLinearGI=true;
        if(a=="--inspect-material")dx.fx.visualize=4;
        if(a=="--inspect-gi-wall"){dx.fx.visualize=5;dx.sun.mode=1;}
        if(a=="--inspect-gi-ground"){dx.fx.visualize=6;dx.sun.mode=1;}
        if(a=="--sun-shadow")dx.sun.mode=1;
        if(a=="--no-sun-shadow")dx.sun.disabledForTest=true;
        if(a=="--inspect-sun-depth")dx.sun.mode=2;
        if(a=="--inspect-sun-mask")dx.sun.mode=3;
        if(a=="--inspect-sun-cascades")dx.sun.mode=4;
        if(a=="--sun-static"){if(!dx.sun.mode)dx.sun.mode=1;dx.sun.staticOnly=true;}
        if(a=="--mute")muted=true;
        if(a=="--fps"){
            pcOptions::cap=fpsCap=atoi(arg())==30?30u:defaultFps;
            overrides.insert(pcOptions::fps);
        }
        if(a=="--traffic" || a=="--pedestrians"){
            char* end=nullptr;
            float v=strtof(arg(),&end);
            if(*end || !WorldSettings::validDensity(v))return 1;
            if(a=="--traffic")trafficOverride=v;
            else pedestrianOverride=v;
        }
        if(a=="--haze" && !worldSettings.selectHaze(arg()))return 1;
        if(a=="--af"){
            string_view value=arg();
            if(value=="off")value="1";
            U level;
            auto [end,err]=from_chars(value.data(),value.data()+value.size(),level);
            if(err!=errc{} || end!=value.data()+value.size() || !worldSettings.setAnisotropy(level))return 1;
            overrides.insert(pcOptions::af);
        }
        if(a=="--draw-distance"){
            char* end=nullptr;
            float v=strtof(arg(),&end);
            if(*end || !(v>=1.f && v<=12.f))return 1;
            worldSettings.drawDistance=v;
            overrides.insert(pcOptions::distance);
        }
        if(a=="--profile")profile=basenameG(arg());
        if(a=="--tag")tag=basenameG(arg());
        if(a=="--capture")shots.insert(atoi(arg()));
        if(a=="--script"){
            ifstream f(arg());U tick;ReplayInput e;
            while(f>>tick>>e.id>>e.action>>e.x>>e.y)script.emplace(tick,e);
        }
    }
    if(dx.fx.inspectLinearGI){
        if(!dx.fx.visualize)dx.fx.visualize=3;
        if(dx.fx.visualize!=3 && dx.fx.visualize!=5 && dx.fx.visualize!=6)return 1;
    }
    if((hidden||offscreen||stepClock||probeAf||debug||dx.fx.visualize||dx.sun.mode)&&!limit)return 1;
    if(dx.sun.disabledForTest && (!limit || dx.sun.mode))return 1;
    if(dx.sun.mode && dx.fx.visualize && (dx.sun.mode!=1 || dx.fx.visualize<3))return 1;
    logfp=_wfopen((gameRoot/(tag+".log")).c_str(),L"wb");
    if(!logfp)fail("Cannot write the game log. Extract the ZIP into a writable folder first.");
    try{
        gameFiles::prepare();
        if(verify){fclose(logfp);return 0;}
        userdata=testing?gameRoot/"tests"/profile:gameRoot/"userdata";
        fs::create_directories(userdata);
    }catch(const fs::filesystem_error& e){fail("Cannot access game files: %s",e.what());}
    pcOptions::load(overrides);
#ifdef WCH_SHADOW_AUDIT
    if(offscreen && stepClock && limit)shadowAudit::open(tag);
#endif
    if(trafficOverride)worldSettings.traffic=trafficOverride;
    if(pedestrianOverride)worldSettings.pedestrians=pedestrianOverride;
    population::stockPoolComparison=testing && trafficOverride==1 && pedestrianOverride==1;
    if(stepClock){stepHz=fpsCap?fpsCap:defaultFps;fpsCap=0;}
    timeBeginPeriod(1);
    startGame(offscreen,hidden,debug,limit,!skipIntro && (!testing||introFrames),introFrames,tag,launchTime);
    if(closing){shutdownGame(tag);return 0;}
    if(fpsCap)SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
    FILE* csv=_wfopen((gameRoot/(tag+".csv")).c_str(),L"wb");
    if(!csv)fail("Unable to create timing log");
    fputs("frame,end_ms,interval_ms,work_ms,scene_draws,scene_triangles,draws,triangles,heap_mb,capture,present_interval_ms,present_call_ms,driving",csv);
    if(testing)fputs(",game_dt_ms,world_ms,physics_steps,body_x,body_y,traffic,pedestrians,parked,prisoners,camera_mode,view_yaw,player_target,radio_on,radio_station,radio_volume"
                     ",dxgi_submitted,dxgi_presented,dxgi_refresh",csv);
    fputc('\n',csv);
    double last=now(),origin=last,lastPresent=last,previousBegin=last;deadline=last;
    report("fps cap=%u simulated clock=%d ES extension probe=%d trace=%d step Hz=%u",fpsCap,stepClock,probeAf,verbose,stepHz);
    for(frame=0;!closing&&(!limit||frame<limit);++frame){
        double begin=now();
        double dt=stepHz?1.0/stepHz:begin-previousBegin;
        previousBegin=begin;
        if(frame){
            U top=pcInput::topState();
            dx.begin(top && w(top)==guest::gameStateVtable && w(pcInput::menuState)==5);
        }
        const bool vehicle=inVehicle();
        if(vehicle!=driving){
            driving=vehicle;
            report("Vehicle mode %d",driving);
        }
        pcInput::begin();
        pump();
        auto [start,stop]=script.equal_range(frame);
        for(auto it=start;it!=stop;++it){
            auto e=it->second;
            if(e.id==-1)pcInput::key(e.x,e.action!=0);
            else if(e.id==-2)pcInput::motion(e.x,e.y);
            else if(e.id==-3)pcInput::wheel+=e.x;
            else if(testing && e.id==-4){
                if(!worldSettings.setAnisotropy(e.x))fail("Invalid replay AF level %d",e.x);
                report("D3D12 scene AF=%ux (replay)",worldSettings.anisotropy());
            }
            else if(e.id>=0)pcInput::point(float(e.x),float(e.y),e.action!=0);
        }
        if(pcInput::pressed[VK_F11])pcOptions::toggleFullscreen();
        pcInput::update(float(dt));
        const U previousWorldTime=w(guest::worldTime);
        callG(GameRenderer_nativeRender,{jenv,clazz});
        pcInput::end();
        if(w(guest::worldTime)!=previousWorldTime)stabilizePhysics();
        const bool shot=exchange(requestShot,false) || shots.contains(frame);
#ifdef WCH_SHADOW_AUDIT
        shadowAudit::finish(shot);
#endif
        dx.finish(shot?(tag+"-"+to_string(frame)+".bmp").c_str():nullptr);
        applyWindowMode(window);
        double end=now();
        fprintf(csv,"%u,%.4f,%.4f,%.4f,%u,%u,%u,%u,%u,%d,%.4f,%.4f,%d",frame,(end-origin)*1000,(end-last)*1000,(end-begin-pacedWait)*1000,
            sceneDraws,sceneTriangles,draws,triangles,heapEnd>>20,shot,(dx.presentStart-lastPresent)*1000,(dx.presentEnd-dx.presentStart)*1000,driving);
        if(testing){logGameTime(csv);logPresentation(csv);}
        fputc('\n',csv);
        lastPresent=dx.presentStart;
        last=end;
        if(frame%60==0||shot){report("scene=%u/%u total=%u/%u heap=%uMB work=%.2fms",sceneDraws,sceneTriangles,draws,triangles,heapEnd>>20,(end-begin-pacedWait)*1000);fflush(csv);}

    }
    pcInput::reset();
    shutdownGame(tag,csv);
    return 0;
}
