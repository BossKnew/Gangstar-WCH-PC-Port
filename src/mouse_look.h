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
        // VehicleCamera consumes yaw only. It carries height between frames
        // as position.z minus the vehicle's base height.
        w(c+0x44)=bit_cast<U>(yaw/seconds);
        if(pitch){
            float distance=max(1.f,number(c+0x20));
            float height=number(c+0xc)-number(c+0x40);
            float angle=clamp(atan2f(height,distance)+pitch,.08f,.75f);
            w(c+0xc)=bit_cast<U>(number(c+0x40)+distance*tanf(angle));
        }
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
