#pragma once
// Start the supplied MP4 without waiting for the game's graphics device.
namespace intro {
using Reader=ComPtr<IMFSourceReader>;
static Reader open(bool video){
    Reader reader;
    ComPtr<IMFAttributes> attrs;
    if(FAILED(MFCreateAttributes(&attrs,2)))return {};
    if(video)attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE);
    auto source=assets/"intro.mp4";
    // The URL resolver misinterprets extended Windows paths used by deep packs.
    ComPtr<IMFByteStream> file;
    HRESULT hr=MFCreateFile(MF_ACCESSMODE_READ,MF_OPENMODE_FAIL_IF_NOT_EXIST,MF_FILEFLAGS_NONE,source.c_str(),&file);
    if(SUCCEEDED(hr))hr=MFCreateSourceReaderFromByteStream(file.Get(),attrs.Get(),&reader);
    if(FAILED(hr)){report("Intro source error %08x",hr);return {};}
    DWORD stream=video?MF_SOURCE_READER_FIRST_VIDEO_STREAM:MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE);
    reader->SetStreamSelection(stream,TRUE);
    ComPtr<IMFMediaType> type;
    MFCreateMediaType(&type);
    type->SetGUID(MF_MT_MAJOR_TYPE,video?MFMediaType_Video:MFMediaType_Audio);
    type->SetGUID(MF_MT_SUBTYPE,video?MFVideoFormat_RGB32:MFAudioFormat_PCM);
    hr=reader->SetCurrentMediaType(stream,nullptr,type.Get());
    if(FAILED(hr)){report("Intro %s decoder unavailable %08x",video?"video":"audio",hr);return {};}
    return reader;
}
static bool next(Reader& reader,DWORD stream,vector<B>& bytes,LONGLONG& time){
    for(;;){
        ComPtr<IMFSample> sample;
        DWORD flags=0;
        HRESULT hr=reader->ReadSample(stream,0,nullptr,&flags,&time,&sample);
        if(FAILED(hr)){report("Intro sample error %08x",hr);return false;}
        if(flags&MF_SOURCE_READERF_ENDOFSTREAM)return false;
        if(!sample)continue;
        ComPtr<IMFMediaBuffer> buffer;
        if(FAILED(sample->ConvertToContiguousBuffer(&buffer)))return false;
        B* src=nullptr;DWORD n=0;
        if(FAILED(buffer->Lock(&src,nullptr,&n)))return false;
        bytes.insert(bytes.end(),src,src+n);buffer->Unlock();
        return true;
    }
}
static IXAudio2SourceVoice* soundtrack(vector<B>& bytes){
    if(!audio::master)return nullptr;
    auto reader=open(false);if(!reader)return nullptr;
    ComPtr<IMFMediaType> type;
    if(FAILED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,&type)))return nullptr;
    WAVEFORMATEX* format=nullptr;UINT32 n=0;
    if(FAILED(MFCreateWaveFormatExFromMFMediaType(type.Get(),&format,&n)))return nullptr;
    LONGLONG pts;
    while(bytes.size()<(32u<<20) && next(reader,MF_SOURCE_READER_FIRST_AUDIO_STREAM,bytes,pts)){}
    IXAudio2SourceVoice* v=nullptr;
    if(!bytes.empty())audio::engine->CreateSourceVoice(&v,format);
    CoTaskMemFree(format);
    if(v){
        XAUDIO2_BUFFER sound{};sound.Flags=XAUDIO2_END_OF_STREAM;
        sound.AudioBytes=U(bytes.size());sound.pAudioData=bytes.data();
        if(FAILED(v->SubmitSourceBuffer(&sound))){v->DestroyVoice();return nullptr;}
    }
    return v;
}
// Media Foundation's RGB32 buffers are already Windows DIB pixels. Paint
// them on the window thread until the first DXGI Present takes over the HWND.
struct Movie {
    Reader reader;
    IXAudio2SourceVoice* voice=nullptr;
    vector<B> audioData,picture,pending;
    BITMAPINFO bitmap{};
    U width=0,height=0,frames=0;
    double origin=0,due=0;
    bool startedMF=false,canSkip=false,skip=false;
    static constexpr DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;

    bool start(){
        startedMF=SUCCEEDED(MFStartup(MF_VERSION));
        if(!startedMF)return false;
        reader=open(true);if(!reader)return false;
        ComPtr<IMFMediaType> type;
        if(FAILED(reader->GetCurrentMediaType(stream,&type)) ||
           FAILED(MFGetAttributeSize(type.Get(),MF_MT_FRAME_SIZE,&width,&height)) ||
           !width || !height)return false;
        LONG stride=LONG(MFGetAttributeUINT32(type.Get(),MF_MT_DEFAULT_STRIDE,width*4));
        if(abs(int64_t(stride))!=int64_t(width)*4)return false;
        bitmap.bmiHeader={sizeof(BITMAPINFOHEADER),LONG(width),stride<0?LONG(height):-LONG(height),1,32,BI_RGB};
        voice=soundtrack(audioData);
        report("MP4 %ux%u PCM bytes=%zu",width,height,audioData.size());
        return true;
    }
    void paint(HDC dc,int w,int h)const{
        if(w<=0 || h<=0)return;
        if(picture.empty()){
            RECT area{0,0,w,h};
            FillRect(dc,&area,(HBRUSH)GetStockObject(BLACK_BRUSH));
        }else{
            SetStretchBltMode(dc,HALFTONE);
            SetBrushOrgEx(dc,0,0,nullptr);
            StretchDIBits(dc,0,0,w,h,0,0,width,height,picture.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
        }
    }
    // Exercise the same scaling and orientation in hidden/offscreen replays.
    void capture(const string& tag)const{
        U w=pcOptions::width,h=pcOptions::height();
        BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),LONG(w),-LONG(h),1,32,BI_RGB};
        HDC dc=CreateCompatibleDC(nullptr);
        void* pixels=nullptr;
        auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!dc || !dib)fail("Cannot create intro capture bitmap");
        auto old=SelectObject(dc,dib);
        paint(dc,w,h);GdiFlush();
        saveBitmap((tag+"-intro.bmp").c_str(),w,h,pixels);
        SelectObject(dc,old);DeleteObject(dib);DeleteDC(dc);
    }
    // Keep the visible frame stable for WM_PAINT while waiting for the next PTS.
    bool step(HWND hwnd,U limit,const string& tag,double launchTime){
        if(pending.empty()){
            LONGLONG pts=0;
            if(!next(reader,stream,pending,pts) || pending.size()<Q(width)*height*4)return false;
            if(!frames){
                origin=now();
                if(voice)voice->Start();
            }
            due=origin+double(pts)/1.e7;
        }
        if(now()<due){Sleep(1);return true;}
        picture.swap(pending);pending.clear();
        if(hwnd && !frames)ShowWindow(hwnd,SW_SHOW);
        if(hwnd && IsWindowVisible(hwnd) && !IsIconic(hwnd))
            RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
        if(!frames)report("MP4 first frame %.1f ms",1000*(now()-launchTime));
        if(++frames==limit){capture(tag);return false;}
        return true;
    }
    void stop(){
        canSkip=false;
        if(voice){voice->DestroyVoice();voice=nullptr;}
        if(reader)report("MP4 presented %u frames (%s)",frames,skip?"skipped":closing?"closed":"ended");
        reader.Reset();
        if(startedMF){MFShutdown();startedMF=false;}
    }
};
}
