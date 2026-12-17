#pragma once
#include <array>

namespace silversheep
{
enum Control { volume, tone, sustain, mids, cloud, mode, bypass, oversampling, toneBypass, count };
struct Definition
{
    const char* id;
    const char* name;
    float initial;
};
inline constexpr Definition definitions[count] {
    {"volume","Volume",.50f}, {"tone","Tone",.45f}, {"sustain","Sustain",.72f},
    {"mids","Mids",.50f}, {"cloud","Cloud",.0f}, {"mode","Mode",0},
    {"bypass","Bypass",0}, {"oversampling","Oversampling",1},
    {"toneBypass","Tone Bypass",0}
};
inline constexpr const char* modes[] {"Velvet","Wool","Riot"};
inline constexpr const char* qualities[] {"Off","4x","8x"};

struct Settings
{
    float volume, tone, sustain, mids, cloud;
    int mode;
    bool bypass;
    int quality;
    bool toneBypass=false;
};
}
