#pragma once
// libsanangeles.so 3.1.2. GS3DStuff::updateVisibility also feeds Box2D
// and spawning. Keep its camera and the view distance table unchanged.
namespace viewDistance {
static constexpr U farOffset=0x174, frustumOffset=0x178;
static constexpr U setFar=0x245581, setTransformState=0x245769, recalculateViewArea=0x245d89;
static constexpr float worldFar=15000.f;
static U camera=0, applied=0;
static U skyName(){
    // GS3DStuff::skyBoxTexture and CCommonGLTexture::getOpenGLTextureName.
    // The GL name can change on reload, so read it from the live texture.
    U sky=w(0x4a3b8c);
    return sky>=0x1000010 && sky<=heapEnd-0x50?w(sky+0x4c):0;
}
static bool skyTexture(U texture){return texture && texture==skyName();}
static float fogEnd(float original){
    // Only the world pass uses this range. Leave the ES state and HUD alone.
    if(!camera || original!=28000.f)return original;
    return max(original,worldFar*worldSettings.drawDistance*1.1f);
}
static void begin(U active){
    const float scale=worldSettings.drawDistance;
    if(scale==1.f || !active)return;
    U manager=w(guest::cameraManager);
    if(!manager || w(manager+8)!=active || w(active+farOffset)!=bit_cast<U>(worldFar))return;
    camera=active;
    callG(setFar,{camera,bit_cast<U>(worldFar*scale)});
    if(++applied==1)report("World camera far %.0f -> %.0f during drawAll",worldFar,bit_cast<float>(w(camera+farOffset)));
}
static void end(){
    if(!camera)return;
    callG(setFar,{camera,bit_cast<U>(worldFar)});
    // setFar changes projection. Rebuild projection * view and the six
    // planes before the next update uses the frustum's bounding box.
    callG(setTransformState,{camera+frustumOffset,0});
    callG(recalculateViewArea,{camera});
    camera=0;
}
}
