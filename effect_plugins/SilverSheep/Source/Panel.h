#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

namespace silversheep
{
inline constexpr int panelWidth=540, panelHeight=780;
using Bindings=std::array<juce::RangedAudioParameter*,count>;
std::unique_ptr<juce::Component> makePanel(Bindings,std::atomic<float>& activity);
}
