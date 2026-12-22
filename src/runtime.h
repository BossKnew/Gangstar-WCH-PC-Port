#pragma once
#include <bcrypt.h>
#include <deque>
#include <span>
#pragma comment(lib,"bcrypt.lib")
#define STBI_ONLY_ZLIB
#define STBI_SUPPORT_ZLIB
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"

namespace gameFiles {
struct Plan { const char* source; const char* target; U offset; };
#include "runtime_plan.h"
static_assert(languageTotal<=languageCapacity, "Rebuild the translated code for the new language slots");
using Bytes=span<const B>;

static bool matches(Bytes bytes,const B* digest){
    B actual[32];
    return BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,const_cast<B*>(bytes.data()),
                      ULONG(bytes.size()),actual,sizeof actual)==0 && !memcmp(digest,actual,sizeof actual);
}
static vector<B> read(const fs::path& path){
    ifstream in(path,ios::binary|ios::ate);
    if(!in || in.tellg()<=0 || in.tellg()>64*1024*1024)return {};
    vector<B> bytes(static_cast<size_t>(in.tellg()));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return {};
    return bytes;
}
static vector<B> inflate(Bytes bytes,U size,bool header){
    vector<B> result(size);
    auto decode=header?stbi_zlib_decode_buffer:stbi_zlib_decode_noheader_buffer;
    if(decode((char*)result.data(),int(size),(const char*)bytes.data(),int(bytes.size()))!=int(size))
        fail("Cannot decompress game data. Check the 3.1.2 files.");
    return result;
}
static U number(const B* p){
    U v;memcpy(&v,p,sizeof v);return v;
}
// The PE resource contains copy, fill and replacement runs. Only the user's
// checked APK provides the original image. No input is loaded as a Windows DLL.
static vector<B> apply(Bytes recipe,Bytes source,const char* name){
    if(recipe.size()<72 || number(recipe.data())>recipe.size()-72)fail("Invalid resource header");
    if(!matches(source,recipe.data()+8))fail("Wrong version of %s. Use the original 3.1.2 files.",name);
    vector<B> result(number(recipe.data()+4));
    auto ops=recipe.subspan(72,number(recipe.data()));
    size_t pos=0;
    while(!ops.empty()){
        if(ops.size()<8)fail("Incomplete resource instructions");
        U start=number(ops.data()),length=number(ops.data()+4);
        ops=ops.subspan(8);
        if(length>result.size()-pos)fail("Invalid resource length");
        if(start==~0u){
            if(length>ops.size())fail("Incomplete replacement");
            memcpy(result.data()+pos,ops.data(),length);
            ops=ops.subspan(length);
        }else if(start!=~1u){
            if(start>source.size() || length>source.size()-start)fail("Invalid source range");
            memcpy(result.data()+pos,source.data()+start,length);
        }
        pos+=length;
    }
    if(pos!=result.size() || !matches(result,recipe.data()+40))fail("Failed to reconstruct %s",name);
    return result;
}
// Search with an extended absolute path so nested packs can exceed MAX_PATH.
static fs::path dataPath(const fs::path& path){
    const auto& name=path.native();
    if(name.starts_with(L"\\\\?\\"))return path;
    if(name.starts_with(L"\\\\"))return L"\\\\?\\UNC\\"+name.substr(2);
    return L"\\\\?\\"+name;
}
static vector<fs::path> subfolders(const fs::path& parent){
    vector<fs::path> result;
    error_code ec;
    for(fs::directory_iterator it(parent,fs::directory_options::skip_permission_denied,ec),end;
        it!=end;it.increment(ec)){
        if(!it->is_directory(ec))continue;
        const auto& path=it->path();
        // Don't follow junctions or symbolic links back into the search tree.
        if(!(GetFileAttributesW(path.c_str())&FILE_ATTRIBUTE_REPARSE_POINT))result.push_back(path);
    }
    sort(result.begin(),result.end());
    return result;
}
static vector<B> findData(const fs::path& folder){
    const char* missing=nullptr;
    bool wrongVersion=false;
    vector<B> menu;
    auto check=[&](const fs::path& dir){
        error_code ec;
        auto path=dir/plans[1].source;
        if(!fs::is_regular_file(path,ec))return false;
        for(const char* file:requiredData){
            if(!fs::is_regular_file(dir/file,ec)){
                if(!missing)missing=file;
                return false;
            }
        }
        menu=read(path);
        if(menu.size()!=menuSize || !matches(menu,menuHash)){
            wrongVersion=true;
            return false;
        }
        assets=dir;
        return true;
    };
    // Check the flat layout first, then the shallowest matching folder.
    deque<fs::path> pending{folder/"Data"};
    while(!pending.empty()){
        auto dir=move(pending.front());
        pending.pop_front();
        if(check(dir))return menu;
        for(auto& child:subfolders(dir))pending.push_back(move(child));
    }
    // Older installs and the sibling Android source tree use one direct child.
    for(const auto& dir:subfolders(folder))
        if(_wcsicmp(dir.filename().c_str(),L"Data") && check(dir))return menu;
    if(wrongVersion)fail("The data pack must match version 3.1.2.");
    fail("Missing %s. Extract the complete 3.1.2 data pack into GameFiles/Data or any subfolder.",
         missing?missing:plans[1].source);
}
static void prepare(){
    report("GangstarWCH-PC %s Windows x64",pcVersion);
    auto folder=gameRoot/"GameFiles";
    if(!fs::is_directory(folder)){
        // A source build runs in bin/ or build/. A portable copy has GameFiles/.
        if(fs::is_directory(gameRoot.parent_path()/"GameFiles"))folder=gameRoot.parent_path()/"GameFiles";
        else folder=gameRoot.parent_path().parent_path()/"GangstarWCH-Android";
    }
    fs::path apk;
    if(fs::is_directory(folder))for(const auto& entry:fs::directory_iterator(folder)){
        if(entry.is_regular_file() && !_wcsicmp(entry.path().extension().c_str(),L".apk")){
            if(!apk.empty())fail("Keep only one 3.1.2 APK in GameFiles.");
            apk=entry.path();
        }
    }
    if(apk.empty())fail("Missing APK. Put your original 3.1.2 APK in GameFiles beside GangstarWCH.exe.");
    auto bytes=read(apk);
    if(bytes.size()!=apkSize || !matches(bytes,apkHash))
        fail("Unsupported APK. Use the original, unmodified 3.1.2 APK listed in README.txt.");
    auto packed=Bytes(bytes).subspan(libOffset,packedSize);
    auto library=compression?inflate(packed,libSize,false):vector<B>(packed.begin(),packed.end());
    auto menu=findData(dataPath(folder));
    report("Data folder %s",reinterpret_cast<const char*>(assets.u8string().c_str()));
    auto info=FindResourceW(nullptr,MAKEINTRESOURCEW(2),MAKEINTRESOURCEW(10));
    if(!info)fail("Missing host resources");
    auto data=static_cast<const B*>(LockResource(LoadResource(nullptr,info)));
    Bytes resource(data,SizeofResource(nullptr,info));
    auto image=apply(resource,library,"libsanangeles.so");
    if(image.size()!=imageSize)fail("Unexpected game image size");
    memcpy(armImage,image.data(),imageSize);
    gameCache=gameRoot/"cache";
    U created=0;
    for(size_t i=1;i<size(plans);++i){
        const auto& plan=plans[i];
        auto target=gameCache/plan.target;
        target.make_preferred();
        if(plan.offset>resource.size() || resource.size()-plan.offset<72)fail("Missing host resource");
        auto recipe=resource.subspan(plan.offset);
        if(matches(read(target),recipe.data()+40))continue;
        auto source=i==1?inflate(Bytes(menu).subspan(8),streamSize,true):read(assets/plan.source);
        auto result=apply(recipe,source,plan.source);
        fs::create_directories(target.parent_path());
        ofstream out(target,ios::binary|ios::trunc);
        out.write((const char*)result.data(),result.size());out.close();
        if(!out)fail("Cannot write cache/%s. Extract the game to a writable folder.",plan.target);
        ++created;
    }
    report("3.1.2 APK and menu verified. Languages=%u cache rebuilt=%u",languageTotal,created);
}
}
