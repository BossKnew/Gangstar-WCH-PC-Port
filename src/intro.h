#pragma once
// The Android movie player is outside the game renderer. Decode the supplied
// MP4 with Media Foundation and feed its frames into the same D3D12 queue.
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
static void show(es::Texture& texture,B* image,U width,U height){
    using es::Vertex;
    texture.image(0,0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,0,false,image);
    auto* cmd=dx.list.Get();
    Pipeline p{};p.write=0;p.cull=1;
    cmd->SetPipelineState(dx.pipeline(p));
    D3D12_RECT area{0,0,LONG(renderSize.width),LONG(renderSize.height)};
    D3D12_VIEWPORT viewport{0,0,float(renderSize.width),float(renderSize.height),0,1};
    cmd->RSSetViewports(1,&viewport);cmd->RSSetScissorRects(1,&area);
    dx.useTexture(0,texture.view,27);dx.useTexture(1,0,0);
    es::Constants cb;cb.opts[0]=GL_REPLACE;
    Q ca,va;memcpy(dx.upload(sizeof cb,256,&ca),&cb,sizeof cb);
    cmd->SetGraphicsRootConstantBufferView(0,ca);
    Vertex v[4]={};
    for(U i=0;i<4;i++){
        v[i].xyz[0]=(i&1)?1.f:-1.f;v[i].xyz[1]=(i&2)?-1.f:1.f;
        v[i].uv[0]=float(i&1);v[i].uv[1]=float(i>>1);
        v[i].color=~0u;
    }
    memcpy(dx.upload(sizeof v,16,&va),v,sizeof v);
    D3D12_VERTEX_BUFFER_VIEW vb{va,sizeof v,sizeof(Vertex)};
    cmd->IASetVertexBuffers(0,1,&vb);cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    cmd->DrawInstanced(4,1,0,0);
}
static void play(const string& tag,U maxVideoFrames){
    Reader reader=open(true);if(!reader)return;
    constexpr DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    ComPtr<IMFMediaType> type;
    U width=0,height=0;
    if(FAILED(reader->GetCurrentMediaType(stream,&type)) ||
        FAILED(MFGetAttributeSize(type.Get(),MF_MT_FRAME_SIZE,&width,&height)))return;
    vector<B> bytes,audioData;
    IXAudio2SourceVoice* voice=soundtrack(audioData);
    report("MP4 %ux%u PCM bytes=%zu",width,height,audioData.size());
    es::Texture picture;
    U frames=0,cap=fpsCap;fpsCap=0;introActive=true;
    double start=0;
    LONGLONG pts=0;
    bool inverted=int(MFGetAttributeUINT32(type.Get(),MF_MT_DEFAULT_STRIDE,width*4))<0;
    while(!closing && (!maxVideoFrames||frames<maxVideoFrames)){
        bytes.clear();
        if(!next(reader,stream,bytes,pts) || bytes.size()<width*height*4)break;
        if(!frames){start=now();if(voice)voice->Start();}
        for(U i=0;i<width*height*4;i+=4){swap(bytes[i],bytes[i+2]);bytes[i+3]=255;}
        if(inverted)for(U y=0;y<height/2;y++)swap_ranges(bytes.begin()+y*width*4,bytes.begin()+(y+1)*width*4,bytes.begin()+(height-1-y)*width*4);
        double target=start+double(pts)/1.e7;
        do{pump();if(pcInput::introSkip||closing||now()>=target)break;Sleep(1);}while(true);
        if(pcInput::introSkip||closing)break;
        dx.begin();show(picture,bytes.data(),width,height);
        string capture=tag+"-intro.bmp";
        dx.finish(maxVideoFrames&&frames+1==maxVideoFrames?capture.c_str():nullptr);
        ++frames;
    }
    dx.wait(dx.serial);if(voice)voice->DestroyVoice();
    if(picture.view)dx.freeIds.push_back(picture.view);
    report("MP4 presented %u frames",frames);
    introActive=false;fpsCap=cap;pcInput::reset();pcInput::introSkip=false;
    historyReset=true;
}
}
