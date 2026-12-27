#pragma once
// libsanangeles.so 3.1.2. All calls below are game actions, on the render
// thread, after Win32 dispatch has finished. Floats use the game's ARM ABI.
namespace pcInput {
using guest::gameApp,guest::menus,guest::worldTime;
static constexpr U scripts=0x4a78cc,menuState=0x4a3be0;
// Temporary vectors and quaternions in reserved host/guest exchange memory.
static constexpr U scratch=0x507000;
static U bits(float v){return bit_cast<U>(v);}
static U method(U obj,U slot){return w(w(obj)+slot);}
static bool valid(U p,U size){return p>=0x1000010 && p<=heapEnd-size;}
static U gameClock(){
    U device=w(gameApp+0x24);
    U timer=callG(method(device,0x38),{device});
    return callG(method(timer,8),{timer});
}
static U topState(){
    constexpr U states=0x4a3a50;
    U top=w(states+0x10);
    if(top<=w(states+0xc) || !valid(top-4,4))return 0;
    U state=w(top-4);
    return valid(state,0x14)?state:0;
}

enum class Mode { ui,foot,car,scope };
struct Context {
    Mode mode=Mode::ui;
    U player=0,ctrl=0,manager=0,car=0;
};
static Context game;
static bool missionPrompt(){
    U mission=w(scripts+0x3c);
    return valid(mission,0x20) && w(mission+0x1c)==2; // Mission::update waits for confirmation
}
static bool sideCall(){
    return w(0x4a8a0c)==2 && w(0x4a8a08) && callG(0x33194d); // SideMissionManager
}
static Context context(){
    // The title runs a live 3D world. Only drive the active, unlocked game.
    U top=topState();
    if(!top || w(top)!=guest::gameStateVtable || w(menuState)!=5 || missionPrompt())return {};
    U p=playerAddress(),ctrl=w(gameApp+0x48),hud=w(gameApp+0x4c),m=w(guest::cameraManager);
    if(!valid(p,0x220) || !valid(ctrl,0x30) || !valid(m,0xb0) ||
       !valid(hud,0xd5) || ram[hud+0xd4] || callG(0x327a4d,{scripts}))return {};
    U camera=w(m+0x10);
    if(!valid(w(m+0x14),0x40))return {};
    if(camera==4 && w(ctrl)==w(ctrl+0xc))return {Mode::scope,p,ctrl,m};
    if(ram[ctrl+0x14])return {};
    if(camera<=1 && w(ctrl)==w(ctrl+4))return {Mode::foot,p,ctrl,m};
    U car=w(p+0xe0);
    if(camera==2 && driving && valid(car,0x224) && w(ctrl)==w(ctrl+8)){
        U race=callG(0x327aa1,{scripts});
        if(race && callG(0x323541,{race})==1)return {};
        return {Mode::car,p,ctrl,m,car};
    }
    return {};
}

// CHudManager owns three separate controls. Keep the game's power event,
// station wraparound, volume and panel animations in sync with the sound.
struct CarRadio {
    U power=0,dial=0,volume=0;
    void toggle() const {
        if(!power)return;
        callG(0x316b79,{power,0}); // ToggleButton::processTouch
        callG(0x312095,{power,1}); // release inside the button
        callG(0x316c1d,{power});   // CDrivingControlHandler also updates the car
    }
    void tune(int direction) const {
        if(!dial || !direction)return;
        U sound=callG(0x2c34a1);
        callG(direction<0?0x33e26d:0x33e289,{sound}); // last/nextRadioStation
        callG(0x314af5,{dial}); // Radio::show refreshes the station name
    }
    void setVolume(float value) const {
        if(!volume)return;
        w(volume+0x94)=bits(clamp(value,0.f,1.f));
        callG(0x314b49,{volume}); // RadioVolume::show applies the gain and bars
    }
};
static CarRadio carRadio(){
    if(game.mode!=Mode::car)return {};
    U fx=w(menus+4),hud=w(gameApp+0x4c);
    if(!valid(fx,0xe8) || w(fx+0xe4) || !valid(hud,0x74))return {};
    U power=w(hud+0x68),dial=w(hud+0x6c),volume=w(hud+0x70);
    if(!valid(power,0x94) || !(w(power+0xc)&1))return {};
    if(!ram[power+0x90])return {power};
    if(!valid(dial,0x98) || !(w(dial+0xc)&1) || (w(dial+0x94)&1))dial=0;
    if(!valid(volume,0xa0) || !(w(volume+0xc)&1) || (w(volume+0x90)&1))volume=0;
    return {power,dial,volume};
}

static bool walking,firing,queuedPunch;
static U lastShot,shotStart;
static float steering;
static U requestedCar,requestTime;
static U weaponType(){
    U weapon=callG(0x31c7fd,{w(gameApp+0x50)});
    return valid(weapon,0x58)?w(weapon+0x54):0;
}
static void stopWalking(bool force=false){
    if(game.mode==Mode::foot && (walking || force)){
        callG(0x2ea265,{game.player,force}); // PlayerTest::stopMoving
        if(ram[game.player+0x188])callG(0x2e9471,{game.player}); // resumeAttacking
    }
    walking=false;
}
static void move(int x,int y,float dt){
    if(game.mode==Mode::foot && (x||y) && !w(game.player+0x194)){
        // Match the combat recovery window before resuming a run.
        if(lastShot && U(gameClock()-lastShot)<250)return;
        lastShot=0;
        float angle=atan2f(float(-x),float(y));
        callG(0x2eb4e9,{game.player,bits(angle),bits(1.f)}); // PlayerTest::move
        w(game.ctrl+0x24)=0;
        walking=true;
    }else stopWalking();
    if(game.mode==Mode::car){
        if(y>0)callG(0x2f0271,{game.car,bits(1.f)}); // Vehicle::accelerate
        if(y<0)callG(0x2f0289,{game.car,bits(1.f)}); // Vehicle::brake
        float keep=powf(.76f,dt*30.f);
        steering=steering*keep+float(x)*(1.f-keep);
        if(fabsf(steering)<.01f && !x)steering=0;
        if(steering)callG(0x2f02a1,{game.car,steering>0,bits(fabsf(steering))}); // Vehicle::turn
    }else steering=0;
}

// Aiming and target acquisition react immediately. The lens can continue
// moving after release, or reverse from its current position on a new press.
struct AimZoom {
    U manager=0,scene=0,base=0,applied=0;
    U from=0,to=0;
    float progress=0;

    bool current() const {
        return w(guest::cameraManager)==manager && valid(manager,0x14) && w(manager+8)==scene &&
               valid(scene,0x16c) && w(scene+0x168)==applied;
    }
    void start(U previousLens=0){
        if(!previousLens && scene && current())return;
        *this={};
        U node=w(game.manager+8);
        if(!valid(node,0x16c))return;
        manager=game.manager;
        scene=node;
        base=applied=w(node+0x168);
        from=previousLens?previousLens:base;
        to=base;
    }
    void set(U value){
        if(value==applied)return;
        callG(0x2455a9,{scene,value}); // CCameraSceneNode::setFOV, radians
        applied=value;
    }
    void update(float dt,bool aiming){
        if(!scene)return;
        // Never overwrite a new camera or a lens change made by the game.
        if(!current()){*this={};return;}
        // Let a return finish through pause or rapid scope re-entry.
        // A wheel change in the scope takes ownership via current() above.
        U camera=w(manager+0x10);
        if(camera>2 && camera!=4){set(base);*this={};return;}
        U goal=aiming && camera<=2?bits(bit_cast<float>(base)*.78f):base;
        if(to!=goal){
            from=applied;
            to=goal;
            progress=0;
        }
        if(from==to || progress>=1.f){
            if(to==base)*this={};
            return;
        }
        constexpr float duration=.20f;
        progress+=clamp(dt,0.f,1.f/30.f)/duration;
        if(progress>=1.f-1e-6f){
            set(to);
            if(to==base)*this={};
            return;
        }
        float ease=progress*progress*(3.f-2.f*progress);
        set(bits(lerp(bit_cast<float>(from),bit_cast<float>(to),ease)));
    }
};
static AimZoom zoom;

static void enterScope(){
    stopWalking();
    w(game.player+0x14c)=gameClock();
    callG(0x3181d9,{game.ctrl});   // CControlManager::lock for the entry animation
    callG(0x318509,{game.ctrl,1}); // enterSniping
}
static void exitScope(){
    U node=w(game.manager+8);
    U lens=valid(node,0x16c)?w(node+0x168):0;
    callG(0x318261,{game.ctrl,1});
    // FPSCamera::exit resets any wheel magnification immediately. Ease
    // back to the game's chosen FOV as it returns to the follow camera.
    if(lens && w(game.manager+0x10)==0 && w(game.manager+8)==node && w(node+0x168)!=lens)
        zoom.start(lens);
}

static bool punchInProgress(U player){
    // A hit can interrupt a punch without clearing its flag. Character::punch
    // accepts another attack once the player returns to either idle stance.
    constexpr U combatIdle=0x59,unarmedIdle=0xa5;
    U animation=w(player+0xa0);
    return (w(player+0x110)&0x10000000) && animation!=combatIdle && animation!=unarmedIdle;
}
static void beginAttack(U type,U now){
    U p=game.player,ctrl=game.ctrl;
    if(!type && punchInProgress(p)){
        // Let the current punch finish before starting the buffered punch.
        queuedPunch=true;
        return;
    }
    queuedPunch=false;
    shotStart=now;
    lastShot=0;
    w(ctrl+0x18)=now;
    stopWalking(true);
    callG(0x2ece55,{p,!ram[ctrl+0x2d]}); // PlayerTest::attack
    callG(0x31822d,{ctrl});               // CControlManager::enterCombat
}
static void stopFiring(bool cancel=false){
    if(cancel)queuedPunch=false;
    if(!firing)return;
    firing=false;
    if(game.mode==Mode::foot){
        U now=gameClock(),type=weaponType();
        // Throwables are primed on press and thrown on release.
        if(type==9 && !cancel)beginAttack(type,now);
        w(game.ctrl+0x18)=now;
        if(!type)w(game.ctrl+0x24)=now;
        else if(U(now-shotStart)<500)lastShot=now;
    }else if(game.mode==Mode::scope)w(game.ctrl+0x18)=gameClock();
}
static void fire(bool pressed,bool held,bool carAiming){
    U p=game.player;
    if(game.mode==Mode::foot && queuedPunch && !punchInProgress(p)){
        queuedPunch=false;
        if(!weaponType())beginAttack(0,gameClock());
    }
    if(pressed || (firing && held)){
        bool first=!firing;
        firing=true;
        if(game.mode==Mode::car){
            // During manual aim an empty sight uses the normal forward shot.
            // Never substitute an enemy elsewhere on the screen.
            w(aimedVehicle)=carAiming?game.car:0;
            callG(0x2f1ac9,{game.car}); // Vehicle::shoot
            w(aimedVehicle)=0;
        }else if(game.mode==Mode::scope){
            w(game.ctrl+0x18)=gameClock();
            callG(0x2ece55,{p,0});
            if(first)callG(0x31822d,{game.ctrl});
        }else{
            U type=weaponType();
            // A release and a new press can both arrive between frames.
            if(first || (!type && pressed)){
                w(p+0x14c)=gameClock();
                if(type==8 || type==10){enterScope();return;}
                if(type==9)callG(0x2dc15d,{p+4,bits(1.f)}); // Character::ready
                else beginAttack(type,w(p+0x14c));
            }else if(type && type!=9){
                w(game.ctrl+0x18)=gameClock();
                callG(0x2ece55,{p,0});
            }
        }
    }
    if(!held)stopFiring();
}

static void rotateCharacter(U character,U rotation){
    U previous=callG(method(character,0x34),{character});
    constexpr U result=scratch+0xb0;
    callG(0x23e801,{result,previous,rotation}); // quaternion::operator*
    callG(method(character,0x48),{character,result});
}
static void leaveBlockedCar(){
    // Both door paths are obstructed. Use the same sidewalk lookup, ground
    // alignment and physics initialization as the original emergency exit.
    constexpr U origin=scratch,point=scratch+16,index=scratch+32;
    constexpr U up=scratch+48,tilt=scratch+64;
    U p=game.player,actor=p+4,physics=w(p+0x1c),car=game.car;
    callG(0x2ed46d,{p,7,1}); // PlayerTest::stopDriving
    U sidewalk=w(0x4a2a44)&0xffff;
    callG(method(car,0x30),{origin,car});
    callG(0x305fe5,{point,sidewalk,index,origin,0,0});
    callG(method(actor,0x40),{actor,point});
    w(up)=w(up+4)=0;w(up+8)=bits(1.f);
    w(tilt)=w(tilt+4)=w(tilt+8)=0;w(tilt+12)=bits(1.f);
    U node=w(p+0x14),transform=callG(method(node,0x38),{node});
    callG(0x2d99c5,{tilt,transform+0x20,up});
    rotateCharacter(actor,tilt);
    callG(method(actor,0x30),{origin,actor});
    callG(0x304d8d,{physics,sidewalk,w(index)&0xffff,origin});
    w(point+8)=callG(0x309c61,{physics,point,0,0});
    callG(method(actor,0x40),{actor,point});
    callG(0x2ea4c5,{p,0,1});
    callG(0x2dc3c5,{actor});
}
static void leaveCar(){
    U car=game.car;
    if(ram[car+0x222])return;
    callG(0x331b39,{1}); // SideMissionManager::stop
    for(U offset:{0x160,0x164}){
        U door=w(car+offset);
        if(!valid(door,4))continue;
        callG(method(door,0xb8),{scratch,door});
        if(callG(0x2ffee9,{car,scratch})){ // LevelObject::canGoToPoint
            callG(0x31d8fd,{game.manager,0});
            callG(0x2ed46d,{game.player,6,offset==0x160});
            return;
        }
    }
    leaveBlockedCar();
}

static void scopeLook(int dx,int dy,int wheel){
    U m=game.manager,c=w(m+0x14);
    if(c!=w(m+0x28) || !valid(c,0x40))return;
    int fov=int(callG(0x31d2e5,{m}));
    if(wheel){
        callG(0x31f3b9,{c,U(clamp(fov-4*wheel,6,50))}); // FPSCamera::zoom
        fov=int(callG(0x31d2e5,{m}));
    }
    // FPS aim is the character's yaw and the camera's vertical angle in
    // degrees. Scale both axes by the current field of view.
    if(dx){
        constexpr U rotation=scratch;
        float half=float(clamp(dx,-256,256))*fov*(.0174532925f/640.f);
        w(rotation)=w(rotation+4)=0;
        w(rotation+8)=bits(sinf(half));w(rotation+12)=bits(cosf(half));
        rotateCharacter(game.player+4,rotation);
    }
    if(dy)callG(0x31f285,{c,bits(float(clamp(dy,-256,256))*fov/480.f)});
}
static es::Vec aimPoint(U object){
    callG(method(object,0x30),{scratch,object}); // LevelObject::GetPosition
    // Match Lock::setTarget. Vehicle origins are at ground level.
    constexpr U types=0x4a2544; // LevelObject::s_type
    bool vehicle=w(types+4*ram[object+0x44])==3;
    return {mouseLook::number(scratch),mouseLook::number(scratch+4),
            mouseLook::number(scratch+8)+(vehicle?100.f:0.f),1.f};
}
static bool clearSight(U actor,const es::Vec& from,U object,const es::Vec& to){
    constexpr U origin=scratch,delta=origin+12,hit=delta+12,normal=hit+12,obstacle=normal+12;
    for(U i=0;i<3;i++){
        w(origin+4*i)=bits(from[i]);
        w(delta+4*i)=bits(to[i]-from[i]);
    }
    // LevelObject::CastRay uses the same collision shapes and height map as
    // shooting. A terrain hit returns false with a null object.
    w(obstacle)=0;
    U clear=callG(0x30025d,{actor,origin,delta,hit,normal,obstacle,0});
    return clear || w(obstacle)==object;
}
static U sightTarget(){
    U scene=w(game.manager+8),objects=w(guest::objectManager); // GameObjectManager::s_gom
    U player=game.player+4,actor=game.car?game.car:player;
    if(!valid(scene,0x2c4) || !objects || !w(actor+0x10) || !w(actor+0x18))return 0;
    // Project the actual lock marker through the displayed camera, including
    // zoom and camera transitions. The radius is 16% of the picture height.
    es::Matrix view,projection;
    memcpy(view.m,ptr(scene+0x1fc),sizeof view.m);
    memcpy(projection.m,ptr(scene+0x284),sizeof projection.m);
    const es::Vec eye{mouseLook::number(scene+0x54),mouseLook::number(scene+0x58),
                      mouseLook::number(scene+0x5c),1.f}; // ISceneNode::getAbsolutePosition
    const auto shooter=aimPoint(actor);
    const float aspect=float(renderSize.width)/renderSize.height;
    constexpr float radius=2.f*.16f; // full height spans [-1,1] after projection
    U best=0;
    float bestDist2=0,bestOffset2=0;
    for(U obj=callG(0x2fda01,{objects,0});valid(obj,0x48);obj=w(obj+0xc)){
        // Keep getClickedTarget's attackable, enabled, visible and alive
        // checks, without its NPC-first pass or first-intersection bias.
        if(obj==player || obj==actor || !(w(obj+4)&4))continue;
        U node=w(obj+0x10);
        if(!node || !callG(0x2ff06d,{obj}) || !callG(method(node,0x48),{node}) ||
           callG(method(obj,0x54),{obj}) || !callG(0x2ff1e9,{obj}))continue;
        auto point=aimPoint(obj);
        auto clip=es::transform(projection,es::transform(view,point));
        if(!(clip[3]>0 && clip[2]>=0 && clip[2]<=clip[3]))continue;
        float x=clip[0]*aspect/clip[3],y=clip[1]/clip[3],offset2=x*x+y*y;
        if(!(offset2<=radius*radius))continue;
        float dx=point[0]-shooter[0],dy=point[1]-shooter[1],dz=point[2]-shooter[2];
        float dist2=dx*dx+dy*dy+dz*dz;
        if(best && (dist2>bestDist2 || (dist2==bestDist2 && offset2>=bestOffset2)))continue;
        // The camera can see around a corner that still blocks the shot.
        if(!clearSight(actor,eye,obj,point) || !clearSight(actor,shooter,obj,point))continue;
        best=obj;
        bestDist2=dist2;
        bestOffset2=offset2;
    }
    return best;
}
static void aimOnFoot(){
    // An attack can put the native LockCamera on a nearby NPC. Keep that
    // target until RMB release, even if it moves outside the mouse sight.
    U current=w(game.player+0x128);
    if(current && w(game.manager+0x10)==1)return;
    // _SetTarget's last argument controls camera switching. Keep the
    // follow camera, and notify the actor and marker only on changes.
    U target=sightTarget();
    if(target!=current)
        callG(0x2ea4c5,{game.player,target,0});
}
static void aimFromCar(){
    // Refresh the marker before Vehicle::shoot, including during a burst.
    U target=sightTarget();
    U lock=callG(0x2e5b79);
    if(w(lock+4)!=target)callG(0x2e5791,{lock,target});
}
static void unlock(){
    if(ram[game.player+0x186])w(game.ctrl+0x18)=0;
    // On release, carry the displayed heading from LockCamera back to
    // FollowCamera, including a partially blended transition.
    U m=game.manager,c=w(m+0x14);
    bool fromLockCamera=w(m+0x10)==1;
    bool blending=mouseLook::number(m+0x54)<1.f;
    U pos=blending?m+0x48:c+4,at=blending?m+0x7c:c+0x10;
    float x=mouseLook::number(pos)-mouseLook::number(at);
    float y=mouseLook::number(pos+4)-mouseLook::number(at+4);
    callG(0x2ea4c5,{game.player,0,0});
    if(!fromLockCamera)return;
    c=w(m+0x14);
    if(w(m+0x10)!=0 || c!=w(m+0x18) || !valid(c,0x40))return;
    float radius=hypotf(mouseLook::number(c+4)-mouseLook::number(c+0x10),
                        mouseLook::number(c+8)-mouseLook::number(c+0x14));
    float distance=hypotf(x,y);
    if(distance>0.f){
        w(c+4)=bits(mouseLook::number(c+0x10)+radius*x/distance);
        w(c+8)=bits(mouseLook::number(c+0x14)+radius*y/distance);
    }
    // CameraManager skips mouse orbit until both transition tracks finish.
    w(m+0x54)=w(m+0x88)=bits(1.f);
}
static void openMap(){
    callG(0x33e1e5,{callG(0x2c34a1)}); // SoundManager::pauseAllSounds
    callG(0x2bb4ed,{callG(0x2bbe99)}); // StateMachine::pushState<GSInGameMenu>
}
}
