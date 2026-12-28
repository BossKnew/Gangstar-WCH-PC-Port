#pragma once
// libsanangeles.so 3.1.2, CameraManager::update and the angular velocity
// inputs of FollowCamera and VehicleCamera. Leave other cameras untouched.
namespace mouseLook {
static U camera;
static float yaw,pitch,heading;
static float number(U address){return bit_cast<float>(w(address));}
static float facing(U c){
    return atan2f(number(c+0x14)-number(c+8),number(c+0x10)-number(c+4));
}
struct VehicleOrbit {
    U savedCamera=0,car=0,lastInput=0;
    U follow[3]{};
    float heading=0,height=0,offset=0;

    void queue(U c,U subject,float horizontal,float vertical,bool mouseBusy){
        if(savedCamera!=c || car!=subject)*this={};
        if(!car && !horizontal && !vertical)return;
        if(horizontal || vertical || mouseBusy){
            lastInput=w(guest::worldTime);
            heading=facing(c)-horizontal;
            height=number(c+0xc)-number(c+0x40);
            if(vertical){
                float distance=max(1.f,number(c+0x20));
                float angle=clamp(atan2f(height,distance)+vertical,.08f,.75f);
                height=distance*tanf(angle);
            }
        }
        car=subject;
        camera=c;
    }
    void restore(U m){
        // After sampling the displayed view, let VehicleCamera follow from
        // its own last position. Also return it on pause or a control change.
        U c=savedCamera;
        if(!m || w(m+0x20)!=c || w(m+0x14)!=c || w(c+0x1c)!=car){*this={};return;}
        memcpy(ptr(c+4),follow,sizeof follow);
        savedCamera=0;
        if(camera!=c)*this={};
    }
    bool apply(U c,U subject,float seconds){
        if(car!=subject)return false;
        constexpr U delayMs=3000, returnMs=500;
        U idle=w(guest::worldTime)-lastInput;
        if(idle>=delayMs+returnMs){*this={};return false;}
        savedCamera=c;
        memcpy(follow,ptr(c+4),sizeof follow);
        // Hold the selected heading, then blend back to the moving chase
        // view. Keep the return direction continuous across +/- pi.
        float delta=facing(c)-heading;
        float keep=1.f;
        if(idle<=delayMs)offset=remainderf(delta,6.2831853f);
        else{
            offset+=remainderf(delta-offset,6.2831853f);
            float t=float(idle-delayMs)/returnMs;
            keep=1.f-t*t*(3.f-2.f*t);
        }
        w(c+0x44)=bit_cast<U>(offset*keep/seconds);
        w(c+0xc)=bit_cast<U>(lerp(number(c+0xc),number(c+0x40)+height,keep));
        return true;
    }
};
static VehicleOrbit vehicle;
static void queue(U c,float horizontal,float vertical){
    camera=c;
    heading=facing(c);
    yaw=horizontal;
    pitch=vertical;
}
static void apply(U m,float seconds){
    if(!camera || !(seconds>0) || w(m+0x14)!=camera)return;
    U c=camera,subject=w(m+0xc);
    if(!subject)return;
    camera=0;
    bool onFoot=c==w(m+0x18) && w(m+0x10)==0 && w(c+0x1c);
    if(onFoot){
        // The mobile follow camera turns towards the direction of travel.
        // Cancel that turn so holding A or D maintains a straight strafe.
        float drift=remainderf(facing(c)-heading,6.2831853f);
        float radius=hypotf(number(c+4)-number(c+0x10),number(c+8)-number(c+0x14));
        // updatePosition orbits the actor's origin, above the ground. Keep
        // inside its 10..45 degree limits or it discards the entire sample.
        float pivot=number(c+0x28)+number(w(c+0x1c)+0xbc);
        float angle=atan2f(number(c+0xc)-pivot,radius);
        float elevation=pitch?clamp(angle+pitch,.175f,.785f):angle;
        w(c+0x2c)=bit_cast<U>((yaw+drift)/seconds);
        w(c+0x30)=bit_cast<U>((angle-elevation)/seconds);
    }else if(c==w(m+0x20) && w(m+0x10)==2){
        if(!vehicle.apply(c,subject,seconds))return;
    }else return;
    // Update the active camera directly at its orbit step. Use the same
    // origin and orthogonal axes as CameraManager::update.
    constexpr U origin=0x507100,up=origin+16,side=up+16;
    callG(w(w(subject)+0x30),{origin,subject});
    float distance=hypotf(hypotf(number(c+4)-number(origin),number(c+8)-number(origin+4)),
                          number(c+12)-number(origin+8));
    float angle=facing(c);
    w(up)=w(up+4)=w(side+8)=0;w(up+8)=bit_cast<U>(1.f);
    w(side)=bit_cast<U>(-sinf(angle));w(side+4)=bit_cast<U>(cosf(angle));
    callG(onFoot?0x31e825:0x320511,{c,bit_cast<U>(seconds),origin,bit_cast<U>(distance),
                                    up,side,bit_cast<U>(80.f),bit_cast<U>(45.f)});
    if(onFoot){
        callG(0x31ea19,{origin,c}); // FollowCamera::getFacing
        w(side)=bit_cast<U>(-number(origin+4));w(side+4)=w(origin);
        callG(w(w(subject)+0xc8),{subject,side});
    }
}
static void finish(){camera=0;}
}
