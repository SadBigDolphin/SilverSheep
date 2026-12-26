#include "Processor.h"

namespace silversheep
{
using namespace juce;
static AudioProcessorValueTreeState::ParameterLayout layout()
{
    AudioProcessorValueTreeState::ParameterLayout result;
    const auto percent = AudioParameterFloatAttributes()
        .withLabel("%")
        .withStringFromValueFunction([](float v,int) { return String(v*100,1); })
        .withValueFromStringFunction([](const String& s) { return s.getFloatValue()*.01f; });
    for (int i=0; i<Control::count; ++i)
    {
        const auto& d = definitions[i];
        ParameterID id{d.id,1};
        if (i == bypass || i == toneBypass)
            result.add(std::make_unique<AudioParameterBool>(id,d.name,d.initial > .5f));
        else if (i == mode || i == oversampling)
            result.add(std::make_unique<AudioParameterChoice>(id,d.name,
                StringArray(i == mode ? modes : qualities,3),(int)d.initial));
        else
            result.add(std::make_unique<AudioParameterFloat>(id,d.name,
                NormalisableRange<float>(0,1,.001f),d.initial,percent));
    }
    return result;
}

Processor::Processor() : AudioProcessor(BusesProperties()
    .withInput("Input",AudioChannelSet::stereo(),true)
    .withOutput("Output",AudioChannelSet::stereo(),true)), state(*this,nullptr,"SilverSheep",layout())
{
    for (int i=0; i<Control::count; ++i)
        params[i] = state.getRawParameterValue(definitions[i].id);
}
Settings Processor::settings() const
{
    return {params[volume]->load(),params[tone]->load(),params[sustain]->load(),
            params[mids]->load(),params[cloud]->load(),roundToInt(params[mode]->load()),
            params[bypass]->load()>.5f,roundToInt(params[oversampling]->load()),
            params[toneBypass]->load()>.5f};
}
bool Processor::isBusesLayoutSupported(const BusesLayout& b) const
{
    auto s = b.getMainOutputChannelSet();
    return s == b.getMainInputChannelSet() && (s == AudioChannelSet::mono() || s == AudioChannelSet::stereo());
}
void Processor::prepareToPlay(double sr,int n)
{
    engine.prepare((float)sr,n,settings());
    setLatencySamples(engine.latencySamples());
    activity.store(0);
}
void Processor::reset()
{
    engine.reset(settings());
    activity.store(0);
}
void Processor::processBlock(AudioBuffer<float>& audio,MidiBuffer&)
{
    ScopedNoDenormals guard;
    const auto s=settings();
    engine.process(audio,s);
    // Meter the pick attack before clipping and Volume. The UI drains it at 30 Hz.
    const float peak=s.bypass ? 0.f : engine.lastInputPeak();
    auto seen=activity.load(std::memory_order_relaxed);
    if (peak>seen && !activity.compare_exchange_strong(seen,peak,std::memory_order_relaxed))
        activity.store(peak,std::memory_order_relaxed);
}
void Processor::processBlockBypassed(AudioBuffer<float>& audio,MidiBuffer&)
{
    ScopedNoDenormals guard;
    auto s = settings();
    s.bypass = true;
    engine.process(audio,s);
}
void Processor::getStateInformation(MemoryBlock& data)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml,data);
}
void Processor::setStateInformation(const void* data,int size)
{
    if (auto xml = getXmlFromBinary(data,size); xml && xml->hasTagName(state.state.getType()))
    {
        auto restored = ValueTree::fromXml(*xml);
        for (const auto& d : definitions)
            if (!restored.getChildWithProperty("id",d.id).isValid())
                restored.appendChild(ValueTree("PARAM", {{"id",d.id},{"value",&d == &definitions[oversampling] ? 1.f : d.initial}}),nullptr);
        state.replaceState(restored);
    }
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new silversheep::Processor; }
