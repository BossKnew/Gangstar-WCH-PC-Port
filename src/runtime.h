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
static uint16_t u16(const B* p){
    uint16_t v;memcpy(&v,p,sizeof v);return v;
}
static U u32(const B* p){
    U v;memcpy(&v,p,sizeof v);return v;
}
static Q u64(const B* p){
    Q v;memcpy(&v,p,sizeof v);return v;
}
static U number(const B* p){
    return u32(p);
}
static bool sameZipPath(string_view a,string_view b){
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i){
        unsigned char x=a[i]=='\\'?'/':a[i], y=b[i]=='\\'?'/':b[i];
        if(x>='A' && x<='Z')x+=32;
        if(y>='A' && y<='Z')y+=32;
        if(x!=y)return false;
    }
    return true;
}
static bool extractLibrary(const fs::path& apkPath,vector<B>& out,bool& sawEntry){
    ifstream in(apkPath,ios::binary|ios::ate);
    const auto endPos=in.tellg();
    if(!in || endPos<22)return false;
    const Q fileSize=static_cast<Q>(endPos);
    auto readAt=[&](Q offset,B* dst,size_t n){
        if(offset>fileSize || n>fileSize-offset)return false;
        in.clear();
        in.seekg(static_cast<streamoff>(offset),ios::beg);
        return bool(in.read(reinterpret_cast<char*>(dst),static_cast<streamsize>(n)));
    };
    const size_t tailLen=static_cast<size_t>(min<Q>(fileSize,65535+22));
    vector<B> tail(tailLen);
    if(!readAt(fileSize-tailLen,tail.data(),tailLen))return false;
    Q cdOffset=0, cdSize=0;
    bool foundCd=false;
    for(size_t i=tailLen-22;;--i){
        if(u32(tail.data()+i)==0x06054b50u && u16(tail.data()+i+20)==tailLen-i-22 &&
           u16(tail.data()+i+4)==0 && u16(tail.data()+i+6)==0){
            Q sz=u32(tail.data()+i+12), off=u32(tail.data()+i+16);
            bool ok=true;
            if(sz==0xffffffffu || off==0xffffffffu){
                ok=false;
                if(i>=20 && u32(tail.data()+i-20)==0x07064b50u){
                    B z64[56];
                    if(readAt(u64(tail.data()+i-12),z64,sizeof z64) && u32(z64)==0x06064b50u){
                        sz=u64(z64+40);off=u64(z64+48);ok=true;
                    }
                }
            }
            if(ok && sz>=46 && sz<=64*1024*1024 && off<=fileSize && sz<=fileSize-off){
                B sig[4];
                if(readAt(off,sig,sizeof sig) && u32(sig)==0x02014b50u){
                    cdOffset=off;cdSize=sz;foundCd=true;break;
                }
            }
        }
        if(!i)break;
    }
    if(!foundCd)return false;
    vector<B> cd(static_cast<size_t>(cdSize));
    if(!readAt(cdOffset,cd.data(),cd.size()))return false;
    for(size_t pos=0;pos+46<=cd.size();){
        if(u32(cd.data()+pos)!=0x02014b50u)break;
        const U flags=u16(cd.data()+pos+8), method=u16(cd.data()+pos+10);
        Q compSize=u32(cd.data()+pos+20), uncompSize=u32(cd.data()+pos+24);
        const U nameLen=u16(cd.data()+pos+28), extraLen=u16(cd.data()+pos+30), commentLen=u16(cd.data()+pos+32);
        Q localOffset=u32(cd.data()+pos+42);
        const size_t next=pos+46+nameLen+extraLen+commentLen;
        if(next>cd.size())break;
        string_view entryName(reinterpret_cast<const char*>(cd.data()+pos+46),nameLen);
        if(sameZipPath(entryName,libraryPath)){
            sawEntry=true;
            if(uncompSize==0xffffffffu || compSize==0xffffffffu || localOffset==0xffffffffu){
                size_t ep=pos+46+nameLen, eend=ep+extraLen;
                while(ep+4<=eend){
                    const U hid=u16(cd.data()+ep), hsz=u16(cd.data()+ep+2);
                    ep+=4;
                    if(hsz>eend-ep)break;
                    if(hid==0x0001u){
                        size_t zp=ep;
                        if(uncompSize==0xffffffffu && zp+8<=ep+hsz){uncompSize=u64(cd.data()+zp);zp+=8;}
                        if(compSize==0xffffffffu && zp+8<=ep+hsz){compSize=u64(cd.data()+zp);zp+=8;}
                        if(localOffset==0xffffffffu && zp+8<=ep+hsz){localOffset=u64(cd.data()+zp);zp+=8;}
                        break;
                    }
                    ep+=hsz;
                }
            }
            if(!(flags&1u) && (method==0 || method==8) && uncompSize==libSize &&
               (method!=0 || compSize==libSize) && compSize<=64*1024*1024){
                B lfh[30];
                if(readAt(localOffset,lfh,sizeof lfh) && u32(lfh)==0x04034b50u){
                    const Q dataOffset=localOffset+30+u16(lfh+26)+u16(lfh+28);
                    vector<B> packed(static_cast<size_t>(compSize));
                    if(packed.empty() || readAt(dataOffset,packed.data(),packed.size())){
                        vector<B> candidate;
                        if(method==0)candidate=move(packed);
                        else{
                            candidate.resize(libSize);
                            if(stbi_zlib_decode_noheader_buffer(reinterpret_cast<char*>(candidate.data()),int(libSize),
                                   reinterpret_cast<const char*>(packed.data()),int(packed.size()))!=int(libSize))
                                candidate.clear();
                        }
                        if(candidate.size()==libSize && matches(candidate,libHash)){
                            out=move(candidate);
                            return true;
                        }
                    }
                }
            }
        }
        pos=next;
    }
    return false;
}
// The PE resource contains copy, fill and replacement runs. Only the user's
// checked core library provides the original image. No input is loaded as a Windows DLL.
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
    error_code ec;
    fs::path full=fs::absolute(path,ec);
    if(ec)full=path;
    full=full.lexically_normal();
    full.make_preferred();
    const auto& name=full.native();
    if(name.starts_with(L"\\\\?\\"))return full;
    if(name.starts_with(L"\\\\"))return L"\\\\?\\UNC\\"+name.substr(2);
    return L"\\\\?\\"+name;
}
static vector<fs::path> subfolders(const fs::path& parent){
    vector<fs::path> result;
    error_code ec;
    fs::directory_iterator it(parent,fs::directory_options::skip_permission_denied,ec),end;
    while(!ec && it!=end){
        error_code entryEc;
        if(it->is_directory(entryEc) && !entryEc){
            const auto& path=it->path();
            // Don't follow junctions or symbolic links back into the search tree.
            const DWORD attrs=GetFileAttributesW(path.c_str());
            if(attrs!=INVALID_FILE_ATTRIBUTES && !(attrs&FILE_ATTRIBUTE_REPARSE_POINT))
                result.push_back(path);
        }
        it.increment(ec);
    }
    sort(result.begin(),result.end(),[](const fs::path& a,const fs::path& b){
        return a.filename().native()<b.filename().native();
    });
    return result;
}
static vector<B> findApk(const fs::path& folder){
    constexpr unsigned maxDepth=64;
    bool sawApk=false, sawEntry=false;
    deque<pair<fs::path,unsigned>> pending{{folder,0}};
    while(!pending.empty()){
        auto [dir,depth]=move(pending.front());
        pending.pop_front();
        vector<fs::path> apks;
        error_code ec;
        fs::directory_iterator it(dir,fs::directory_options::skip_permission_denied,ec),end;
        while(!ec && it!=end){
            error_code entryEc;
            if(it->is_regular_file(entryEc) && !entryEc &&
               !_wcsicmp(it->path().extension().c_str(),L".apk"))
                apks.push_back(it->path());
            it.increment(ec);
        }
        sort(apks.begin(),apks.end(),[](const fs::path& a,const fs::path& b){
            return a.filename().native()<b.filename().native();
        });
        for(const auto& apk:apks){
            sawApk=true;
            vector<B> library;
            if(extractLibrary(apk,library,sawEntry)){
                report("APK %s",reinterpret_cast<const char*>(apk.u8string().c_str()));
                return library;
            }
        }
        if(depth<maxDepth)
            for(auto& child:subfolders(dir))pending.emplace_back(move(child),depth+1);
    }
    if(!sawApk)fail("Missing APK. Put a 3.1.2 APK in GameFiles beside GangstarWCH.exe.");
    if(sawEntry)fail("Unsupported APK. lib/armeabi/libsanangeles.so must match version 3.1.2.");
    fail("Unsupported APK. Could not find lib/armeabi/libsanangeles.so in the APK inside GameFiles.");
}
static vector<B> findData(const fs::path& folder){
    constexpr unsigned maxDepth=64;
    const char* missing=nullptr;
    bool wrongVersion=false, sawArchive=false;
    fs::path fallbackDir;
    vector<B> fallbackMenu;
    vector<const char*> planSources;
    set<string_view> seenSources;
    for(size_t i=2;i<size(plans);++i)
        if(seenSources.insert(plans[i].source).second)planSources.push_back(plans[i].source);
    auto checkArchive=[&](const fs::path& dir){
        if(sawArchive)return;
        error_code ec;
        fs::directory_iterator it(dir,fs::directory_options::skip_permission_denied,ec),end;
        while(!ec && it!=end){
            error_code entryEc;
            if(it->is_regular_file(entryEc) && !entryEc){
                const auto ext=it->path().extension();
                if(!_wcsicmp(ext.c_str(),L".zip") || !_wcsicmp(ext.c_str(),L".obb") ||
                   !_wcsicmp(ext.c_str(),L".rar") || !_wcsicmp(ext.c_str(),L".7z")){
                    sawArchive=true;
                    return;
                }
            }
            it.increment(ec);
        }
    };
    auto check=[&](const fs::path& dir,vector<B>& out){
        error_code ec;
        auto path=dir/plans[1].source;
        if(!fs::is_regular_file(path,ec)){
            checkArchive(dir);
            return false;
        }
        for(const char* file:requiredData){
            if(!fs::is_regular_file(dir/file,ec)){
                if(!missing)missing=file;
                return false;
            }
        }
        auto candidate=read(path);
        if(candidate.size()!=menuSize || !matches(candidate,menuHash)){
            wrongVersion=true;
            return false;
        }
        for(const char* file:planSources){
            if(!fs::is_regular_file(dir/file,ec)){
                if(!missing)missing=file;
                return false;
            }
        }
        if(fs::is_regular_file(dir/"allscripts.gmap",ec)){
            assets=dir;
            out=move(candidate);
            return true;
        }
        if(fallbackMenu.empty()){
            fallbackDir=dir;
            fallbackMenu=move(candidate);
        }
        return false;
    };
    auto searchTree=[&](const fs::path& start,bool skipDataChild,vector<B>& out){
        deque<pair<fs::path,unsigned>> pending{{start,0}};
        while(!pending.empty()){
            auto [dir,depth]=move(pending.front());
            pending.pop_front();
            if(check(dir,out))return true;
            if(depth>=maxDepth)continue;
            for(auto& child:subfolders(dir)){
                if(depth==0 && skipDataChild && !_wcsicmp(child.filename().c_str(),L"Data"))continue;
                pending.emplace_back(move(child),depth+1);
            }
        }
        return false;
    };
    vector<B> menu;
    error_code ec;
    const auto dataDir=folder/"Data";
    const bool hasData=fs::is_directory(dataDir,ec);
    if(hasData && searchTree(dataDir,false,menu))return menu;
    if(searchTree(folder,hasData,menu))return menu;
    if(!fallbackMenu.empty()){
        assets=move(fallbackDir);
        return fallbackMenu;
    }
    if(wrongVersion)fail("The data pack must match version 3.1.2.");
    if(missing)fail("Missing %s. Extract the complete 3.1.2 data pack into GameFiles.",missing);
    if(sawArchive)fail("Missing %s. Extract the 3.1.2 data pack archive into GameFiles instead of leaving it compressed.",plans[1].source);
    fail("Missing %s. Extract the complete 3.1.2 data pack into GameFiles.",plans[1].source);
}
static void prepare(){
    report("GangstarWCH-PC %s Windows x64",pcVersion);
    auto folder=gameRoot/"GameFiles";
    if(!fs::is_directory(folder)){
        // A source build runs in bin/ or build/. A portable copy has GameFiles/.
        if(fs::is_directory(gameRoot.parent_path()/"GameFiles"))folder=gameRoot.parent_path()/"GameFiles";
        else folder=gameRoot.parent_path().parent_path()/"GangstarWCH-Android";
    }
    const auto root=dataPath(folder);
    if(!fs::is_directory(root))
        fail("Missing GameFiles folder. Put your 3.1.2 APK and extracted data pack in GameFiles beside GangstarWCH.exe.");
    auto library=findApk(root);
    auto menu=findData(root);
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
    report("3.1.2 core library and menu verified. Languages=%u cache rebuilt=%u",languageTotal,created);
}
}
