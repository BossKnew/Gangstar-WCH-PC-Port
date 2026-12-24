#pragma once
#include <xaudio2.h>
extern "C" int stb_vorbis_decode_memory(const unsigned char*,int,int*,int*,short**);
namespace audio {
struct Clip {
    WAVEFORMATEX format{};
    short* pcm{};
    U bytes{};
};
struct Player {IXAudio2SourceVoice* voice=nullptr;bool paused=false;};
static IXAudio2* engine;
static IXAudio2MasteringVoice* master;
static map<U,Clip> clips;
static map<Q,Player> voices;
static U played=0;
static bool openedCOM;
static void init(){
    openedCOM=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    if(FAILED(XAudio2Create(&engine)) || FAILED(engine->CreateMasteringVoice(&master))){
        report("No XAudio2 endpoint");return;
    }
    if(muted)master->SetVolume(0);
}
// The intro uses the endpoint immediately. Only the game needs the Ogg bank.
static void loadClips(){
    if(!master)return;
    U total=0;
    for(U id=0;id<274;id++){
        char name[40];snprintf(name,sizeof name,"raw_%03u.ogg",id);
        ifstream file(assets/name,ios::binary|ios::ate);
        if(!file || file.tellg()<=0)continue;
        vector<B> data(size_t(file.tellg()));file.seekg(0);file.read((char*)data.data(),data.size());
        Clip clip;
        int channels=0,rate=0;
        int frames=stb_vorbis_decode_memory(data.data(),int(data.size()),&channels,&rate,&clip.pcm);
        if(frames<=0 || channels<1 || channels>2){free(clip.pcm);report("Could not decode %s",name);continue;}
        clip.format={WAVE_FORMAT_PCM,WORD(channels),DWORD(rate),DWORD(rate*channels*2),WORD(channels*2),16,0};
        clip.bytes=frames*channels*2;total+=clip.bytes;clips[id]=clip;
    }
    report("XAudio2 ready, %zu Ogg clips, %u MiB PCM, mute=%d",clips.size(),total>>20,muted);
}
static void stop(Player& p){
    if(p.voice){p.voice->Stop();p.voice->DestroyVoice();p={};}
}
static void stopAll(){for(auto& [k,p]:voices)stop(p);}
static void finish(){
    stopAll();if(master)master->DestroyVoice();if(engine)engine->Release();
    for(auto& [id,clip]:clips)free(clip.pcm);
    if(openedCOM)CoUninitialize();report("XAudio2 submissions %u",played);
}
}
static U audioCall(const string& n,CPU& c,U){
    using namespace audio;
    U id=c.r[3];
    bool big=n.ends_with("Big")||n=="isMediaPlaying";
    Q key=(Q(id)<<32)|(big?0xffffffff:c.arg(4));
    if(n.starts_with("isSoundLoaded"))return clips.contains(id)?1:~0u;
    if(n=="stopAllSounds"||n=="unloadAllSounds"||n=="destroySoundPool"||n=="stopAllPool"||n=="stopAllBig"){stopAll();return 0;}
    if(n=="pauseAllSounds"){for(auto& [k,p]:voices)if(p.voice){p.voice->Stop();p.paused=true;}return 0;}
    if(!master || !clips.contains(id))return 0;
    auto& p=voices[key];
    if(n.starts_with("playSound")){
        if(big && c.arg(6) && p.voice){
            XAUDIO2_VOICE_STATE s{};p.voice->GetState(&s);
            if(s.BuffersQueued){p.voice->SetVolume(clamp(float(c.dbl(4)),0.f,1.f));return 0;}
        }
        if(verbose && played<60)report("audio %s id=%u loop=%d vol=%.3f",n.c_str(),id,big&&c.arg(6),c.dbl(big?4:6));
        stop(p);auto& clip=clips[id];
        if(FAILED(engine->CreateSourceVoice(&p.voice,&clip.format,0,4)))return 0;
        XAUDIO2_BUFFER b{};b.Flags=XAUDIO2_END_OF_STREAM;b.AudioBytes=clip.bytes;b.pAudioData=(B*)clip.pcm;
        if(big&&c.arg(6))b.LoopCount=XAUDIO2_LOOP_INFINITE;
        p.voice->SetVolume(clamp(float(c.dbl(big?4:6)),0.f,1.f));
        if(SUCCEEDED(p.voice->SubmitSourceBuffer(&b)) && SUCCEEDED(p.voice->Start()))++played;
        else stop(p);
    }else if(p.voice){
        if(n=="isMediaPlaying"){XAUDIO2_VOICE_STATE s{};p.voice->GetState(&s);return s.BuffersQueued!=0 && !p.paused;}
        if(n.starts_with("stop")||n.starts_with("unload")||n=="resetSound")stop(p);
        else if(n.starts_with("pause")){p.voice->Stop();p.paused=true;}
        else if(n.starts_with("resume")){p.voice->Start();p.paused=false;}
        else if(n.starts_with("setVolume"))p.voice->SetVolume(clamp(float(c.dbl(big?4:6)),0.f,1.f));
        else if(n=="setPitch")p.voice->SetFrequencyRatio(clamp(float(c.dbl(6)),.25f,4.f));
    }
    return 0;
}
