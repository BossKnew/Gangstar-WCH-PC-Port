#pragma once
// Menu state and host preferences. The engine still owns sound, language and
// the tutorial flag. Only user changes to individual PC keys are persisted.
namespace pcOptions {
namespace text {
struct Label {
    const char* localized[gameFiles::stockLanguages+size(gameFiles::locales)];
    const char* get() const {
        const U lang=selectedLanguage();
        return localized[lang<gameFiles::languageTotal?lang:0];
    }
};
#include "pc_text.h"
}
enum Setting : U {resolution,vsync,fullscreen,fps,aa,af,distance,density,xess,reflections,enhancedShadows,globalIllumination,count};
static_assert(count==3*4); // Display, Graphics and Advanced share four selectors.
enum XeMode : U { Native=0, Quality=1, Balanced=2, Performance=3 };
struct Row {
    const wchar_t* key;
    text::Label title;
    vector<U> choices;
};
static const Row rows[count]={
    {L"Width",text::resolution,{1280,1920,2560,3840}},
    {L"VSync",text::vsync,{0,1}},
    {L"Fullscreen",text::fullscreen,{0,1}},
    {L"FPS",text::fps,{30,60}},
    {L"SMAA",text::aa,{0,1}},
    {L"Anisotropy",text::af,{1,4,8,16}},
    {L"DrawDistance",text::distance,{1,2,4,6}},
    {L"NPCDensity",text::density,{1,2,3,4}},
    {L"XeSS",text::xess,{Native,Quality,Balanced,Performance}},
    {L"EnhancedReflections",text::reflections,{0,1}},
    // Keep the existing key so previously saved AO choices also control sunlight.
    {L"AmbientOcclusion",text::enhancedShadows,{0,1}},
    {L"GlobalIllumination",text::globalIllumination,{0,1}}
};
static vector<U> resolutions=rows[resolution].choices;
static U preferredWidth=2560,width=preferredWidth,cap=defaultFps;
static bool verticalSync=false,borderless=false,smaa=true;
// These can change without rebuilding the swap chain or restarting SR.
static bool reflect=true,shadows=true,ssgi=true;
static U height(){return width*9/16;}
// Keep the saved preference when a smaller monitor temporarily limits output.
static void setMonitorSize(U screenWidth,U screenHeight){
    resolutions.clear();
    for(U w:rows[resolution].choices)
        if(w<=screenWidth && w*9/16<=screenHeight)resolutions.push_back(w);
    // Even a desktop smaller than 720p needs one usable 16:9 mode.
    if(resolutions.empty())resolutions.push_back(16*max(1u,min(screenWidth/16,screenHeight/9)));
    width=min(preferredWidth,resolutions.back());
}
static fs::path config;
static U page=2;
static XeMode xeMode=Native;
static bool xeSupported=false;
static void validate(){
    if(!xeSupported)xeMode=Native;
}
static bool locked(Setting item){
    return (item==resolution && resolutions.size()==1) ||
           (item==aa && xeMode!=Native) || (item==xess && !xeSupported);
}

static float value(Setting item){
    switch(item){
    case resolution:return float(width);
    case vsync:return verticalSync;
    case fullscreen:return borderless;
    case fps:return float(cap);
    case aa:return smaa;
    case af:return float(worldSettings.anisotropy());
    case distance:return worldSettings.drawDistance;
    case density:return worldSettings.traffic;
    case xess:return float(xeMode);
    case reflections:return reflect;
    case enhancedShadows:return shadows;
    case globalIllumination:return ssgi;
    default:return 0;
    }
}
static string multiplier(float v){
    char buf[32];
    snprintf(buf,sizeof buf,"%.4g×",v);
    return buf;
}
static string format(Setting item){
    const auto v=value(item);
    switch(item){
    case resolution:return to_string(width)+"×"+to_string(height());
    case vsync:case fullscreen:case reflections:case enhancedShadows:case globalIllumination:
        return (v?text::on:text::off).get();
    case fps:return to_string(cap)+" FPS";
    case aa:if(locked(aa))return text::xess.get();
        return smaa?"SMAA":text::off.get();
    case xess:
        if(xeMode==Native)return selectedLanguage()==0?"OFF":text::off.get();
        return (xeMode==Quality?text::qualityMode:xeMode==Balanced?text::balanced:text::performance).get();
    case af:if(v==1)return text::off.get();break;
    case density:
        if(v!=worldSettings.pedestrians)return multiplier(v)+" / "+multiplier(worldSettings.pedestrians);
        [[fallthrough]];
    case distance:
        if(v==1)return text::original.get();
        break;
    }
    return multiplier(v);
}
static void setValue(Setting item,U v,bool save){
    switch(item){
    case resolution:preferredWidth=width=v;break;
    case vsync:verticalSync=v!=0;break;
    case fullscreen:borderless=v!=0;break;
    case fps:
        cap=v;
        if(!stepHz){fpsCap=cap;deadline=now();}
        break;
    case aa:smaa=v!=0;break;
    case xess:xeMode=XeMode(v);break;
    case reflections:reflect=v!=0;break;
    case enhancedShadows:shadows=v!=0;break;
    case globalIllumination:ssgi=v!=0;break;
    case af:worldSettings.setAnisotropy(v);break;
    case distance:worldSettings.drawDistance=float(v);break;
    case density:
        worldSettings.traffic=worldSettings.pedestrians=float(v);
        if(save)population::apply(worldSettings);
        break;
    }
    if(save){
        if(!WritePrivateProfileStringW(L"PC",rows[item].key,to_wstring(v).c_str(),config.c_str()))
            report("Could not save PC option %ls (%u)",rows[item].key,GetLastError());
        report("PC option %ls=%u",rows[item].key,v);
    }
}
static void load(const set<Setting>& overrides){
    config=fs::absolute(userdata/"pc-settings.ini");
    for(U i=0;i<count;++i){
        auto item=Setting(i);
        if(overrides.contains(item))continue;
        const Row& row=rows[i];
        if(item==enhancedShadows){
            // Reject malformed numeric prefixes such as "1x". Do not
            // rewrite a missing or invalid preference on launch.
            wchar_t raw[4]{};
            GetPrivateProfileStringW(L"PC",row.key,L"1",raw,4,config.c_str());
            if(wstring_view(raw)==L"0" || wstring_view(raw)==L"1")
                setValue(item,wstring_view(raw)==L"1",false);
            continue;
        }
        U v=GetPrivateProfileIntW(L"PC",row.key,-1,config.c_str());
        // Only old backend 3 was XeSS. Preserve its preset until the user
        // saves the combined selector. Retired backends stay at native size.
        if(item==xess && v==~0u && GetPrivateProfileIntW(L"PC",L"SuperResolution",0,config.c_str())==3){
            U preset=GetPrivateProfileIntW(L"PC",L"UpscaleQuality",2,config.c_str());
            v=preset==0?Performance:preset==1?Balanced:Quality;
        }
        if(find(row.choices.begin(),row.choices.end(),v)!=row.choices.end())setValue(item,v,false);
    }
}
static void cycle(Setting item,bool right){
    if(locked(item))return;
    const auto& levels=item==resolution?resolutions:rows[item].choices;
    auto it=find(levels.begin(),levels.end(),value(item));
    // A one-off CLI value can be outside the menu's allowed choices.
    if(it==levels.end())it=right?levels.begin():levels.end()-1;
    else if(right){if(++it==levels.end())it=levels.begin();}
    else{if(it==levels.begin())it=levels.end();--it;}
    setValue(item,*it,true);
}

// 3.1.2 Widgets::IGMenu, Widgets::Controls and RenderFX. The same movie
// handles the main menu and pause menu, including focus, hit testing and sound.
static U widget(U manager,U id){
    return manager && id<w(manager+0x1b4)?w(w(manager+0x1b0)+4*id):0;
}
static void setText(U fx,const string& path,const string& value){
    U id=stringG(path.c_str()),label=stringG(value.c_str());
    callG(0x3dd37d,{fx,id,label,1});
    freeG(label);freeG(id);
}
static void sidebarLabels(U menu){
    if(w(menu+0x64)!=0x1038)return; // Only the Options title.
    U fx=w(menu+8);
    const text::Label titles[]={text::general,text::display,text::graphics,text::advanced};
    for(U i=1;i<=4;i++)setText(fx,"widgetMapMenu.groupBoutons.btnMenu"+to_string(i)+".text",titles[i-1].get());
}
static void setupSidebar(U menu){
    static const U layout=stringG("PCOptions");
    callG(0x2d5e99,{menu,layout});
    // -1 skips the original string-table lookups for these PC-only entries.
    for(U index=1;index<=4;++index)callG(0x2d478d,{menu,index,~0u,1});
    sidebarLabels(menu);
}
static void refresh(U panel){
    if(!panel)return;
    U fx=w(panel+8);
    for(U i=0;i<4;++i){
        Setting item=Setting((page-2)*4+i);
        setText(fx,"widgetControls.txtTitle"+to_string(i),rows[item].title.get());
        setText(fx,"widgetControls.txtValue"+to_string(i),format(item));
        const bool off=locked(item);
        for(string_view part:{"txtTitle","txtValue","btnLeft","btnRight"}){
            U name=stringG(("widgetControls."+string(part)+to_string(i)).c_str());
            const bool button=part.starts_with("btn");
            if(button)callG(0x3dd411,{fx,name,!off});
            // RenderFX::SetColorTransform uses ARGB multiply then add.
            callG(0x3dd47d,{fx,name,off?(button?0xff7e7c7du:0xff000000u):0xffffffffu,off?0x00929292u:0u});
            freeG(name);
        }
    }
}
static void toggleFullscreen(){
    cycle(fullscreen,true);
    if(!ram || page!=2)return;
    U panel=widget(guest::menus,8);
    if(panel && ram[panel+0x10])refresh(panel);
}
static U select(U menu){
    U index=w(menu+0x70);
    if(index==1)return 2; // OptionLanguage hosts both General rows.
    if(index<2 || index>4)return index;
    page=index;
    if(verbose)report("PC page %s",page==2?"Display":page==3?"Graphics":"Advanced");
    if(w(menu+0x6c)>=2 && w(menu+0x6c)<=4){
        // All three pages use the same Options state. Refresh in place.
        callG(0x2d5eb9,{menu,index,1});
        refresh(widget(guest::menus,8));
        return ~0u;
    }
    return 1; // enter the repurposed OptionControls state
}
static void event(U panel,U e){
    if(w(e+8)!=6 || !w(e+4) || ram[e+0x24])return;
    string_view name=str(w(e+4));
    bool right=name.starts_with("btnRight");
    if(!right && !name.starts_with("btnLeft"))return;
    if(name.size()!=(right?9:8) || name.back()<'0' || name.back()>'3')return;
    ram[e+0x24]=1;
    auto item=Setting((page-2)*4+name.back()-'0');
    if(item>=count || locked(item))return;
    callG(0x2d7d7d,{callG(0x2c34a1),0xdc,0});
    cycle(item,right);
    refresh(panel);
}
static void tutorialRow(U fx,bool toggle){
    // Same ScriptManager flag and Preferences path as OptionGameSettings.
    B& enabled=ram[callG(0x328031)+0x4e];
    if(toggle){
        enabled=!enabled;
        callG(0x2d7d7d,{callG(0x2c34a1),0xdc,0});
        U prefs=allocG(12);
        callG(0x32dbdd,{prefs});
        callG(0x32df59,{prefs,callG(0x32db49)});
        callG(0x32db89,{prefs});freeG(prefs);
        report("Tutorial hints=%d",enabled);
    }
    setText(fx,"widgetLanguage.txtTutorial",text::tutorial.get());
    setText(fx,"widgetLanguage.txtTutorialValue",(enabled?text::on:text::off).get());
}
static void menuCall(U address,CPU& c){
    U obj=c.r[0];
    switch(address){
    case 0x3001c:{
        callG(0x2d3a65,{widget(guest::menus,18),1,0,1});
        refresh(widget(guest::menus,8));
        break;
    }
    case 0x30020:refresh(obj);break;
    case 0x30024:event(obj,c.r[1]);break;
    case 0x30028:
        sidebarLabels(c.r[11]);
        callG(0x2cb995,{obj});
        break;
    case 0x3002c:setupSidebar(obj);break;
    case 0x30030:c.r[0]=select(obj);break;
    case 0x30034:callG(0x2d5eb9,{obj,page,1});break;
    case 0x3004c:
        callG(0x3dd37d,{obj,c.r[1],c.r[2],c.r[3]});
        tutorialRow(obj,false);break;
    case 0x30050:{
        U e=c.r[1];
        string_view name=str(w(e+4));
        if(name=="btnTutorialLeft" || name=="btnTutorialRight"){
            if(!ram[e+0x24])tutorialRow(w(obj+8),true);
            ram[e+0x24]=1;c.r[15]=0x2d8a39;
        }else{c.r[2]=w(obj+0x14);c.r[15]=0x2d8a49;}
        break;
    }
    }
}
}
