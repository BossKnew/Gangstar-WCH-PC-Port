#pragma once
// Windows input is sampled once per game frame. Window messages never enter
// the guest, which can itself pump Win32 messages while loading a level.
#include "pc_actions.h"
namespace pcInput {
static bool down[256]{},pressed[256]{};
static bool relative,dragging,raw,absolute,gameStarted,cancelPending;
static int dx,dy,wheel;
static POINT centre{};
struct Pointer {float x,y;bool held;};
static vector<Pointer> pointers;
static bool menuDown,skipDown;
enum class HudClick { none, map, sideMission, radioPower, radioDial, radioVolume };
static HudClick hudDown,hudClick;
static Pointer pointer{},hudStart{};
static void point(float x,float y,bool held){
    pointers.push_back({x,y,held});
}

static void motion(int x,int y){
    dx+=clamp(x,-8192,8192);
    dy+=clamp(y,-8192,8192);
}
static void rawMouse(HRAWINPUT handle){
    if(!relative || !raw)return;
    RAWINPUT input{};UINT size=sizeof input;
    if(GetRawInputData(handle,RID_INPUT,&input,&size,sizeof(RAWINPUTHEADER))==UINT(-1)
       || input.header.dwType!=RIM_TYPEMOUSE)return;
    auto& mouse=input.data.mouse;
    // Absolute devices need the same cursor-delta fallback as systems
    // without Raw Input. Never interpret screen coordinates as rotation.
    if(mouse.usFlags&MOUSE_MOVE_ABSOLUTE)absolute=true;
    if(!absolute)motion(mouse.lLastX,mouse.lLastY);
}
static void endDrag(){
    if(!dragging)return;
    dragging=false;
    hudDown=HudClick::none;
    pointers.clear();
    if(menuDown || pointer.held)point(-1,-1,false);
    skipDown=false;
    if(GetCapture()==window)ReleaseCapture();
}
static void releaseCursor(){
    if(!relative)return;
    relative=absolute=false;
    down[VK_LBUTTON]=down[VK_RBUTTON]=false;
    pressed[VK_LBUTTON]=pressed[VK_RBUTTON]=false;
    dx=dy=wheel=0;
    ClipCursor(nullptr);
    SetCursor(LoadCursor(nullptr,IDC_ARROW));
}
static void cursor(bool play){
    if(!window)return;
    RECT r{};
    if(!play || dragging || down[VK_MENU] || GetForegroundWindow()!=window ||
       GetFocus()!=window || IsIconic(window) || !GetClientRect(window,&r) ||
       r.right<=0 || r.bottom<=0){
        releaseCursor();
        return;
    }
    MapWindowPoints(window,nullptr,reinterpret_cast<POINT*>(&r),2);
    POINT mid{(r.left+r.right)/2,(r.top+r.bottom)/2};
    if(!relative || mid.x!=centre.x || mid.y!=centre.y){
        centre=mid;
        relative=true;
        SetCursor(nullptr);
        SetCursorPos(mid.x,mid.y);
    }
    if(raw && !absolute)r={mid.x,mid.y,mid.x+1,mid.y+1};
    ClipCursor(&r);
}
static void reset(){
    // Cancel charging and aiming on the game thread. Focus loss is not
    // a user release of the mouse button for a primed throwable.
    cancelPending=true;
    advanceRequested=false;
    hudClick=hudDown=HudClick::none;
    releaseCursor();
    endDrag();
    fill_n(down,256,false);
    fill_n(pressed,256,false);
    steering=0;
    requestedCar=0;
    queuedPunch=false;
    dx=dy=wheel=0;
}
static void key(U k,bool held){
    if(k>=256 || down[k]==held)return;
    down[k]=held;
    if(held)pressed[k]=true;
    if(k==VK_MENU && held)releaseCursor();
}
static void begin(){
    game=context();
    // An open hint is suspended below the pause menu. Once play resumes,
    // pop only the ordinary Tutorial if the player disabled it while paused.
    if(game.mode!=Mode::ui && !ram[scripts+0x4e]){
        U fx=w(menus+4);
        U page=valid(fx,0xe8) && w(fx+0xe4)?callG(0x3d95e9,{fx}):0;
        if(page && w(page)==0x498e20){
            callG(0x2cd2e9,{menus,1});
            if(verbose)report("Dismissed active tutorial");
        }
    }
    if(game.mode!=Mode::ui)gameStarted=true;
    cursor(game.mode!=Mode::ui);
}
static bool mapPressed(){
    return pressed[VK_TAB] || pressed['M'] || pressed[VK_ESCAPE];
}

// The Flash menu has its own desktop cursor API. A cursor uses client
// coordinates in the original UI viewport and a left mouse button mask.
static void menuPointer(U fx,Pointer p){
    constexpr U pos=0x507200;
    w(pos)=bits(p.x);w(pos+4)=bits(p.y);
    w(pos+8)=0;w(pos+12)=p.held;
    callG(0x3dc3f9,{fx,pos,0}); // RenderFX::UpdateCursor
}
static bool onSkip(Pointer p){
    // Hit-test the visible Skip label in the fixed 1024 x 600 UI viewport.
    return p.x>=827 && p.x<=979 && p.y>=0 && p.y<=133;
}
static bool insideControl(Pointer p,U control){
    // HudElement::getTouchRegion, in the same logical coordinates as p.
    return control && p.x>=mouseLook::number(control+0x10) && p.x<mouseLook::number(control+0x18)
                   && p.y>=mouseLook::number(control+0x14) && p.y<mouseLook::number(control+0x1c);
}
static HudClick hudAt(Pointer p,U fx,const CarRadio& radio){
    // Actual desktop clicks in the original UI viewport. The gameplay
    // keyboard paths never use icon positions, even in a side mission.
    if(game.mode!=Mode::foot && game.mode!=Mode::car)return HudClick::none;
    if(insideControl(p,radio.power))return HudClick::radioPower;
    if(insideControl(p,radio.dial))return HudClick::radioDial;
    if(insideControl(p,radio.volume))return HudClick::radioVolume;
    // The CB handset is hidden while a tutorial occupies the radio panel.
    if(game.mode==Mode::car && !w(fx+0xe4) &&
       p.x>=458 && p.x<=563 && p.y>=84 && p.y<=197 &&
       sideCall())return HudClick::sideMission;
    U hud=w(gameApp+0x4c),mini=w(hud+0x8c);
    if(valid(mini,0x20) && insideControl(p,mini) && callG(0x30bee5,{hud}))return HudClick::map;
    return HudClick::none;
}
static void radioPointer(const CarRadio& radio){
    if(hudClick==HudClick::radioPower){
        radio.toggle();
    }else if(radio.dial && hudClick==HudClick::radioDial){
        float drag=pointer.x-hudStart.x;
        float middle=.5f*(mouseLook::number(radio.dial+0x10)+mouseLook::number(radio.dial+0x18));
        // Click either half of the display or swipe across it.
        bool previous=fabsf(drag)>=16.f ? drag<0 : pointer.x<middle;
        radio.tune(previous?-1:1);
    }else if(radio.volume && hudClick==HudClick::radioVolume){
        // The illuminated bars span 50 logical pixels inside the bezel.
        float bottom=mouseLook::number(radio.volume+0x1c)-15.f;
        radio.setVolume((bottom-pointer.y)/50.f);
    }
}
// Map navigation lives outside the Flash controls. Work with the actual
// viewport, world point and waypoint, independently of the input device.
static bool mapOpen(U fx){
    U state=callG(0x3d95e9,{fx}); // MenuFX::GetCurrentState
    return state && w(state)==0x498d00 && w(menus+8) && w(menus+12);
}
static void mapViewport(float dx,float dy,int steps){
    U map=callG(0x2c394d);
    if(!map || !w(map))return;
    float old=mouseLook::number(menus+0x24);
    float low=mouseLook::number(menus+0x2c),high=mouseLook::number(menus+0x28);
    if(!(old>0 && low>0 && high>=low))return;
    float scale=clamp(old*powf(.875f,float(steps)),low,high);
    w(map+8)=w(menus+0x24)=bits(scale);
    callG(0x2cd461,{map,scratch}); // Map::getScaledSize
    for(U axis:{0,4}){
        int size=int(w(menus+8+axis)),limit=max(0,int(w(scratch+axis))-size);
        float centre=float(w(menus+16+axis))+.5f*size;
        int start=int(roundf(centre*old/scale-.5f*size-(axis?dy:dx)));
        start=clamp(start,0,limit);
        w(menus+16+axis)=w(map+0x1c+axis)=U(start);
        w(menus+24+axis)=w(map+0x24+axis)=U(start+size);
    }
}
static void waypoint(Pointer p){
    U pin=w(menus+0x1c0),hud=w(gameApp+0x4c);
    if(!valid(pin,0x60) || !valid(hud,0x90) || !w(hud+0x8c))return;
    U mini=w(hud+0x8c);
    callG(0x2cd521,{scratch,menus,U(p.x),U(p.y)}); // MenuManager::getMapPoint
    if(callG(0x312f79,{mini,pin})){
        float distance2=0;
        for(U i:{0,4,8}){
            float d=mouseLook::number(pin+0x54+i)-mouseLook::number(scratch+i);
            distance2+=d*d;
        }
        if(distance2<2000.f*2000.f){
            callG(0x3140b5,{mini,pin}); // MiniMap::deregisterForMapTracking
            return;
        }
    }
    callG(0x3145c9,{mini,pin,1}); // MiniMap::registerForMapTracking
    for(U i:{0,4,8})w(pin+0x54+i)=w(scratch+i);
}
static void mapPointer(Pointer p,bool start,U fx){
    static Pointer anchor;
    static bool active,moved;
    if(start){
        anchor=p;
        active=!w(fx+0x34);
        moved=false;
        // Keep the legend and objective panels in charge of their own clicks.
        for(U rect:{0x2cafd5,0x2caf79}){
            callG(rect,{scratch,menus});
            if(p.x>=int(w(scratch)) && p.x<=int(w(scratch+8)) &&
               p.y>=int(w(scratch+4)) && p.y<=int(w(scratch+12)))active=false;
        }
        return;
    }
    if(!active || p.x<0 || p.y<0)return;
    moved|=hypotf(p.x-anchor.x,p.y-anchor.y)>=16.f;
    if(moved)mapViewport(p.x-pointer.x,p.y-pointer.y,0);
    else if(!p.held)waypoint(anchor);
    if(!p.held)active=false;
}
static void menu(const CarRadio& radio){
    U top=topState(),state=top?w(top):0,fx=w(menus+4);
    if(!valid(fx,0xe8))return;
    U depth=w(fx+0xe4);
    const bool gameState=state==guest::gameStateVtable;
    if(gameState && w(menuState)==1){
        if(pressed[VK_RETURN] || any_of(pointers.begin(),pointers.end(),
           [](Pointer p){return p.held;}))w(menuState)=3; // splash -> main menu
        return;
    }
    bool skip=pressed[VK_BACK];
    // The script publishes text ID 0x102a in slot 3 while skipping is allowed.
    bool cinematic=gameState && callG(0x327a4d,{scripts});
    bool film=cinematic && callG(0x2caf11,{menus,3})==0x102a; // MenuManager::getTextId
    bool story=cinematic || state==0x498230 || (gameState && missionPrompt());
    if(story)advanceRequested=pressed[VK_RETURN] || pressed[VK_SPACE] || pressed[VK_LBUTTON];
    if(!film)skipDown=false;
    bool map=state==0x4982b0 && w(top+4)==1 && mapOpen(fx);
    if(map && abs(wheel)>=WHEEL_DELTA)mapViewport(0,0,wheel/WHEEL_DELTA);
    if(menuDown && !depth)menuDown=false;
    if(menuDown && pointers.empty())menuPointer(fx,pointer);
    for(auto p:pointers){
        if(story){
            if(p.held && !pointer.held){
                skipDown=film && onSkip(p);
                if(!skipDown)advanceRequested=true;
            }else if(!p.held){skip|=skipDown && onSkip(p);skipDown=false;}
        }else if(w(fx+0xe4) && (p.held || menuDown)){
            menuPointer(fx,p);
            if(map && mapOpen(fx))mapPointer(p,!menuDown,fx);
            menuDown=p.held;
        }
        if(p.held && !pointer.held){
            // Flash can retain its last focused widget after a tutorial closes.
            hudDown=depth && w(fx+0x34)?HudClick::none:hudAt(p,fx,radio);
            hudStart=p;
        }
        // Dragging the former resize corner must not open the full map.
        if(hudDown==HudClick::map && hypotf(p.x-hudStart.x,p.y-hudStart.y)>=8.f)
            hudDown=HudClick::none;
        if(hudDown==HudClick::radioVolume && radio.volume && p.y>=0)hudClick=hudDown;
        else if(!p.held && hudDown!=HudClick::none && hudAt(p,fx,radio)==hudDown)hudClick=hudDown;
        if(!p.held)hudDown=HudClick::none;
        pointer=p;
    }
    if(film && skip){
        advanceRequested=false;
        callG(0x328371,{scripts}); // ScriptManager::skipCutscene
        ram[scripts+0x18]=0;
        return;
    }
    if(story || !depth || w(fx+0xe4)!=depth)return;
    if(state==0x498408 && depth>w(top+0x10) &&
       (pressed[VK_RETURN] || pressed[VK_ESCAPE] || pressed[VK_BACK])){
        U dialog=callG(0x3d95e9,{fx});
        if(dialog && w(dialog)==0x498760){
            // Let GSSideMissionMenu::update process the result and resume the mission.
            ram[dialog+0x6c]=pressed[VK_RETURN];
            callG(0x2cd2e9,{menus,1});
        }
    }else if(state==0x4980f0 && pressed[VK_RETURN] && depth>w(top+4))
        callG(0x2cd2e9,{menus,0}); // GSBlockingTutorial::update resumes after pop
    else if(state==0x4982b0 && w(top+4)==1 && (mapPressed() || pressed[VK_BACK]) &&
            depth>w(top+0x10))callG(0x2cd2e9,{menus,0});
    else if(game.mode==Mode::ui && pressed[VK_RETURN] && w(fx+0x34))
        callG(0x3dc085,{fx,VK_RETURN,0}); // RenderFX::UpdateInput
}

static void look(){
    if(game.mode==Mode::scope){
        scopeLook(dx,dy,wheel/WHEEL_DELTA);
        return;
    }
    U m=game.manager,c=w(m+0x14);
    if(!dx && !dy && !walking && !(game.car && mouseLook::vehicle.savedCamera))return;
    if(!valid(c,game.car?0x48:0x40))return;
    float scale=down[VK_RBUTTON]?.00135f:.002f;
    float yaw=clamp(float(dx)*scale,-1.5f,1.5f),pitch=clamp(float(dy)*scale,-.6f,.6f);
    if(game.mode==Mode::car){
        if(c!=w(m+0x20) || w(c+0x1c)!=game.car)return;
        bool mouseBusy=down[VK_LBUTTON] || down[VK_RBUTTON] || pressed[VK_LBUTTON] ||
                       pressed[VK_RBUTTON] || abs(wheel)>=WHEEL_DELTA;
        mouseLook::vehicle.queue(c,game.car,yaw,pitch,mouseBusy);
    }else mouseLook::queue(c,yaw,pitch);
}

static Mode aimMode=Mode::ui;
static void stopAim(){
    // A blocking tutorial can take control during a burst. The vehicle
    // lock belongs to the global reticle and can outlive the controller.
    U lock=w(0x4a5290);
    if(aimMode==Mode::car && valid(lock,12) && w(lock+4) && w(lock+8))
        callG(0x2e5791,{lock,0}); // Lock::setTarget
    if(aimMode==Mode::foot){
        U p=w(aimedPlayer);
        if(game.mode==Mode::foot && p==game.player && w(p+0x128))unlock();
        else if(game.mode==Mode::ui && p==playerAddress() && valid(p,0x220) &&
                valid(lock,12) && w(lock+8) && w(lock+4) && w(lock+4)==w(p+0x128))
            callG(0x2ea4c5,{p,0,0}); // Tutorial suspended this player's aim.
    }
    if(aimMode==Mode::scope && game.mode==Mode::scope)exitScope();
    aimMode=Mode::ui;
}
static void faceView(){
    U m=game.manager,c=w(m+0x14);
    if(game.mode!=Mode::foot || w(game.player+0x128) ||
       c!=w(m+0x18) || !valid(c,0x1c))return;
    // PlayerTest::orientTowards takes the horizontal vector from the
    // desired heading back to the actor. It applies the game's turn rate.
    constexpr U direction=scratch;
    w(direction)=bit_cast<U>(mouseLook::number(c+4)-mouseLook::number(c+0x10));
    w(direction+4)=bit_cast<U>(mouseLook::number(c+8)-mouseLook::number(c+0x14));
    w(direction+8)=0;
    callG(0x2ebe6d,{game.player,direction});
}
static void aim(){
    if(pressed[VK_RBUTTON] && aimMode==Mode::ui){
        if(game.mode==Mode::scope){aimMode=Mode::scope;return;}
        if(game.mode==Mode::foot){
            U type=weaponType();
            if(type==8 || type==10){
                enterScope();
                aimMode=Mode::scope;
                return;
            }
            w(aimedPlayer)=game.player;
        }
        aimMode=game.mode;
        zoom.start();
    }
    if(aimMode==Mode::car)aimFromCar();
    if(aimMode==Mode::foot)aimOnFoot();
}

static void releaseActions(){
    stopWalking();stopFiring(true);stopAim();
}
static bool interact(){
    U p=game.player;
    if(game.mode==Mode::car && (pressed[VK_RETURN] || hudClick==HudClick::sideMission) && sideCall()){
        releaseActions();
        callG(0x331ba1); // SideMissionManager::start
        return true;
    }
    bool use=pressed['F'],retry=false;
    // The first tutorial can interrupt the approach. Retry the same car
    // once if the player's automatic approach has stopped.
    if(requestedCar){
        U elapsed=w(worldTime)-requestTime,approach=w(p+0x194);
        if(use || game.mode!=Mode::foot || elapsed>1300 || (approach && approach!=requestedCar))
            requestedCar=0;
        else if(elapsed>=850 && !approach){
            retry=w(p+0x15c)==requestedCar;
            requestedCar=0;
        }
    }
    if(game.mode==Mode::car && use){
        releaseActions();
        leaveCar();
    }else if(game.mode==Mode::foot && !w(p+0x194)){
        U car=w(p+0x15c),shop=w(p+0x164);
        if((use || retry) && valid(car,0x224)){
            releaseActions();
            callG(0x2eac09,{p,1}); // PlayerTest::initDriving
            if(!retry && w(p+0x194)==car){
                requestedCar=car;
                requestTime=w(worldTime);
            }
        }else if((use || pressed['E']) && valid(shop,0x10)){
            releaseActions();
            callG(0x2ee4ed,{shop,1}); // Shop::trigger
        }else return false;
    }else return false;
    return true;
}
static void processInput(float dt){
    auto radio=carRadio();
    if(!pointers.empty() || menuDown || pressed[VK_BACK] || pressed[VK_RETURN] ||
       (game.mode==Mode::ui && (mapPressed() || wheel || pressed[VK_SPACE] || pressed[VK_LBUTTON])))menu(radio);
    if(game.mode==Mode::ui){
        steering=0;requestedCar=lastShot=0;
        // A scripted dialog can suspend a running character. Defer
        // stopMoving until its controller accepts input again.
        stopFiring(true);stopAim();
        return;
    }
    if(relative && (!raw || absolute)){
        POINT pos;
        if(GetCursorPos(&pos)){
            motion(pos.x-centre.x,pos.y-centre.y);
            SetCursorPos(centre.x,centre.y);
        }
    }
    if(ram[game.ctrl+0x14])return;
    if(cancelPending){
        cancelPending=false;
        releaseActions();
        if(game.mode==Mode::scope)return;
    }
    if(mapPressed() || hudClick==HudClick::map){
        bool inSight=aimMode==Mode::scope;
        releaseActions();
        if(game.mode!=Mode::scope)openMap();
        else if(!inSight)exitScope();
        return;
    }
    if(aimMode!=Mode::ui && (aimMode!=game.mode || !down[VK_RBUTTON])){
        if(game.mode==Mode::scope)stopFiring(true);
        stopAim();
        if(game.mode==Mode::scope)return;
    }
    if(interact())return;
    radioPointer(radio);
    if(game.mode==Mode::foot && (requestedCar || w(game.player+0x194)))return;
    if(abs(wheel)>=WHEEL_DELTA && game.mode!=Mode::scope){
        stopFiring(true);stopAim();
        callG(0x2e9921,{game.player,0}); // PlayerTest::switchWeapon checks its own lock
    }
    bool held=down[VK_LBUTTON] || down[VK_SPACE];
    bool startFire=pressed[VK_LBUTTON] || pressed[VK_SPACE];
    if(down[VK_RBUTTON] || pressed[VK_RBUTTON])aim();
    if(aimMode==Mode::scope && game.mode!=Mode::scope)return;
    if(held || startFire || down[VK_RBUTTON])faceView();
    fire(startFire,held,aimMode==Mode::car);
    if(game.mode!=Mode::scope && w(game.manager+0x10)==4)return;
    if(!down[VK_RBUTTON] && aimMode!=Mode::ui)stopAim();
    int x=int(down['D']||down[VK_RIGHT])-int(down['A']||down[VK_LEFT]);
    int y=int(down['W']||down[VK_UP])-int(down['S']||down[VK_DOWN]);
    if(!firing || game.mode!=Mode::foot)move(x,y,dt);
    look();
}
static void update(float dt){
    processInput(dt);
    if(mouseLook::vehicle.savedCamera){
        U m=w(guest::cameraManager);
        mouseLook::vehicle.restore(valid(m,0x24)?m:0);
    }
    // RMB release clears the target immediately. Keep acquireTarget disabled
    // for the rest of this burst, including a punch queued before release.
    bool midAttack=game.mode==Mode::foot && (firing || queuedPunch);
    if(aimMode!=Mode::foot && !midAttack)w(aimedPlayer)=0;
    zoom.update(dt,aimMode==Mode::foot || aimMode==Mode::car);
}
static void end(){
    mouseLook::finish();
    advanceRequested=false;
    hudClick=HudClick::none;
    pointers.clear();
    dx=dy=0;
    wheel%=WHEEL_DELTA;
    fill_n(pressed,256,false);
}
}
