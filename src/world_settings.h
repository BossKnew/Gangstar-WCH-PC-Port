#pragma once
#include <array>
#include <string_view>

// Shared by the PC menu, command line and the active world.
struct WorldSettings {
    static constexpr float minDensity=1.f, maxDensity=4.f;
    static constexpr bool validDensity(float v){return v>=minDensity && v<=maxDensity;}
    float traffic=2.f;
    float pedestrians=2.f;
    float drawDistance=6.f;

    // Mirrored in the scene constant buffer. Distances are in world units.
    struct HazeCurve {float start,softness,halfDistance,opacity;};
    struct HazePreset {std::string_view key; HazeCurve curve;};
    static constexpr float hazeStart=4000.f;
    static constexpr std::array<HazePreset,4> hazePresets{{
        {"off",{}},
        {"light", {hazeStart,2700.f,24500.f,.79f}},
        {"medium",{hazeStart,2200.f,14200.f,.87f}},
        {"strong",{hazeStart,1850.f, 8800.f,.94f}}
    }};
    HazePreset haze=hazePresets[1]; // A (light), 4,000 world units
    bool selectHaze(std::string_view key){
        for(const auto& preset:hazePresets){
            if(key==preset.key){haze=preset;return true;}
        }
        return false;
    }
    const HazePreset& effectiveHaze() const {return drawDistance==1.f?hazePresets[0]:haze;}

    // The menu can store the level, independent of its translated label.
    // 1 selects the original ES sampler. Only validated indices reach the GPU.
    static constexpr std::array<unsigned,5> anisotropyLevels{1,2,4,8,16};
    unsigned anisotropy() const {return anisotropyLevels[afIndex];}
    unsigned anisotropyIndex() const {return afIndex;}
    bool setAnisotropy(unsigned level){
        for(unsigned i=0;i<anisotropyLevels.size();++i){
            if(level==anisotropyLevels[i]){afIndex=i;return true;}
        }
        return false;
    }
private:
    unsigned afIndex=unsigned(anisotropyLevels.size()-1);
};
inline WorldSettings worldSettings;
