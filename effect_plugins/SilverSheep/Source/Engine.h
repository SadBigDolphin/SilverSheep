#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"

namespace silversheep
{
using Block = juce::dsp::AudioBlock<float>;

// Invert the static feedback law once, outside the audio callback. The voltage
// demand x is split between the linear feedback path and antiparallel diodes:
// x = v + 2 R Is sinh(v / nVt). Odd symmetry lets us store just one half.
struct Diodes
{
    std::array<float,8193> volts{};
    void prepare()
    {
        for (size_t i=0; i<volts.size(); ++i)
        {
            double lo=0, hi=1;
            for (int j=0; j<26; ++j)
            {
                const double v=(lo+hi)*.5;
                if (v + .00005*std::sinh(v/.046) < i/256.0) lo=v;
                else hi=v;
            }
            volts[i]=(float)lo;
        }
    }
    float operator()(float x) const
    {
        const float t=std::min(8191.f,std::abs(x)*256);
        const int i=(int)t;
        return std::copysign(volts[i]+(t-i)*(volts[i+1]-volts[i]),x);
    }
};

struct RC
{
    float z=0;
    float low(float x,float a)
    {
        const float v=a*(x-z), y=z+v;
        z=y+v;
        return y;
    }
    float high(float x,float a) { return x-low(x,a); }
};

inline float pole(float rate,float hz)
{
    const auto g=std::tan(juce::MathConstants<float>::pi*std::min(.43f,hz/rate));
    return g/(1+g);
}

struct Tuning
{
    float tight, loose, stage1, coupling, stage2, bass, treble, air, attack, release;
    void prepare(float rate,int voice)
    {
        const bool wool=voice==1, riot=voice==2;
        auto k=[rate](float hz){return pole(rate,hz);};
        tight=k(wool ? 45.f : riot ? 128.f : 79.f);
        loose=k(wool ? 18.f : 29.f);
        stage1=k(riot ? 10500.f : wool ? 4600.f : 6300.f);
        coupling=k(wool ? 34.f : riot ? 94.f : 56.f);
        stage2=k(riot ? 8600.f : wool ? 4050.f : 5250.f);
        bass=k(wool ? 410.f : riot ? 370.f : 315.f);
        treble=k(wool ? 1080.f : riot ? 1360.f : 1550.f);
        air=k(riot ? 2750.f : 2200.f);
        attack=1-std::exp(-1/(rate*.007f));
        release=1-std::exp(-1/(rate*.115f));
    }
};

struct Frame
{
    float tone, direct, drive, cloud, blend[3];
};

struct Voice
{
    RC input, first, interstage, second, low, high, soft;
    float envelope=0;

    float tick(float x,const Frame& f,int index,const Tuning& k,const Diodes& clip)
    {
        const float c=f.cloud;
        const float in=input.high(x,k.tight+c*(k.loose-k.tight));
        const float level=std::abs(in);
        envelope+=(level-envelope)*(level>envelope ? k.attack : k.release);
        const float bloom=1+c*(.68f-1.35f*envelope/(envelope+.105f));
        const float gain=f.drive*bloom;
        float y;
        if (index==2)
        {
            // Op amp voicing: bandwidth-limited gain, hard rail limiting,
            // then diode feedback with a small linear feedthrough.
            const float pre=first.low(in*4.8f,k.stage1);
            const float rail=std::clamp(pre*gain*(1.55f-.45f*c),-1.9f,1.9f);
            const float v=interstage.high(rail,k.coupling);
            y=second.low(clip(v*(1.38f+.9f*c))+.046f*v,k.stage2)*.86f;
        }
        else
        {
            const bool wool=index==1;
            // Soft transistor input headroom. Each subsequent feedback
            // stage has its own bandwidth, with AC coupling between stages.
            const float pre=in*4.2f/(1+.78f*std::abs(in));
            const float a=first.low(clip(pre*gain*(1-.36f*c)),k.stage1);
            const float b=interstage.high(a,k.coupling);
            y=second.low(clip(b*((wool ? 4.55f : 5.1f)+2.3f*c)),k.stage2);
            if (wool) y*=1.04f;
        }
        // Parallel low/high branches have deliberately separated corners.
        const float dark=low.low(y,k.bass), bright=high.high(y,k.treble);
        const float filtered=dark+f.tone*(bright-dark);
        // Keep both RC states warm. Match the direct path to the approximate
        // passband level at noon, leaving the recovered midrange intact.
        const float toneOut=(1-f.direct)*filtered+f.direct*(.52f*y);
        return toneOut+c*.86f*(soft.low(toneOut,k.air)-toneOut);
    }
};

struct Delay
{
    juce::AudioBuffer<float> data;
    int pos=0;
    void prepare(int n) { data.setSize(2,n); reset(); }
    void reset() { data.clear(); pos=0; }
    void process(Block block)
    {
        if (!data.getNumSamples()) return;
        for (size_t i=0; i<block.getNumSamples(); ++i)
        {
            for (size_t c=0; c<block.getNumChannels(); ++c)
                std::swap(block.getChannelPointer(c)[i],data.getWritePointer((int)c)[pos]);
            if (++pos==data.getNumSamples()) pos=0;
        }
    }
};

struct Path
{
    using OS=juce::dsp::Oversampling<float>;
    std::unique_ptr<OS> os;
    juce::AudioBuffer<float> output;
    juce::SmoothedValue<float> weight;
    Delay pad;
    Tuning tuning[3];
    Voice voices[2][3];
    int ratio=1, delay=0;

    void prepare(int power,float rate,int n)
    {
        ratio=1<<power;
        output.setSize(2,n);
        weight.reset(rate,.012);
        for (int i=0; i<3; ++i) tuning[i].prepare(rate*ratio,i);
        if (power)
        {
            os=std::make_unique<OS>(2,power,OS::filterHalfBandFIREquiripple,true,true);
            os->initProcessing(n);
            delay=juce::roundToInt(os->getLatencyInSamples());
        }
    }
    void reset()
    {
        if (os) os->reset();
        pad.reset();
        for (auto& ch: voices) for (auto& v: ch) v={};
    }
    void render(Block input,const Frame* controls,const Diodes& clip)
    {
        const auto n=input.getNumSamples(), channels=input.getNumChannels();
        auto result=Block(output).getSubsetChannelBlock(0,channels).getSubBlock(0,n);
        auto work=os ? os->processSamplesUp(input) : result;
        if (!os) work.copyFrom(input);
        for (size_t ch=0; ch<channels; ++ch)
        {
            auto* x=work.getChannelPointer(ch);
            for (size_t i=0; i<n; ++i)
            {
                const Frame& f=controls[i];
                for (int j=0; j<ratio; ++j,++x)
                {
                    float sum=0;
                    for (int m=0; m<3; ++m)
                        if (f.blend[m]>0)
                            sum+=f.blend[m]*voices[ch][m].tick(*x,f,m,tuning[m],clip);
                    *x=sum;
                }
            }
        }
        if (os) os->processSamplesDown(result);
        pad.process(result);
    }
};

// State-variable bandpass with unit gain at 880 Hz. At noon the band
// contributes zero, leaving the two-branch passive tone response intact.
struct Recovery
{
    float s1=0,s2=0;
    RC dc;
    float tick(float x,float g,float trim,float hp)
    {
        const float v=(s1+g*(x-s2))/(1+g*(g+1.25f));
        const float low=s2+g*v;
        s1=2*v-s1;
        s2=2*low-s2;
        return dc.high(x+trim*1.25f*v,hp);
    }
};

class Engine
{
    Diodes clip;
    Path paths[3];
    Delay dry;
    Recovery recovery[2];
    std::vector<Frame> frames;
    juce::SmoothedValue<float> level, colour, direct, drive, middle, fluff, wet, mix[3];
    int capacity=0, latency=0, warmup=0, prime=0, quality=0, voice=0;
    float hp=0, g=0;
    float inputPeak=0;

    static void fade(juce::SmoothedValue<float>& w,bool active)
    {
        w.setCurrentAndTargetValue(w.getCurrentValue());
        w.setTargetValue(active ? 1.f : 0.f);
    }
    // A second switch can arrive mid-fade. Seed slow detector state from
    // the loudest running branch, never from a path still warming up.
    template <typename Weight>
    static int dominant(Weight weight)
    {
        int best=0;
        for (int i=1; i<3; ++i)
            if (weight(i)>weight(best)) best=i;
        return best;
    }
public:
    int latencySamples() const { return latency; }
    float lastInputPeak() const { return inputPeak; }
    double tailSeconds() const { return .25; }
    void prepare(float rate,int blockSize,Settings s)
    {
        capacity=juce::jlimit(64,4096,blockSize);
        frames.resize(capacity);
        clip.prepare();
        latency=0;
        for (int i=0; i<3; ++i)
        {
            paths[i].prepare(i ? i+1 : 0,rate,capacity);
            latency=std::max(latency,paths[i].delay);
            mix[i].reset(rate,.018);
        }
        for (auto& p: paths) p.pad.prepare(latency-p.delay);
        dry.prepare(latency);
        prime=2*latency+(int)(.008f*rate);
        hp=pole(rate,13);
        g=std::tan(juce::MathConstants<float>::pi*880/rate);
        for (auto* v: {&level,&colour,&drive,&middle,&fluff}) v->reset(rate,.016);
        wet.reset(rate,.006);
        direct.reset(rate,.012);
        reset(s);
    }
    void reset(Settings s)
    {
        for (auto& r: recovery) r={};
        dry.reset();
        inputPeak=0;
        quality=s.quality;
        voice=s.mode;
        warmup=0;
        for (int i=0; i<3; ++i)
        {
            paths[i].reset();
            paths[i].weight.setCurrentAndTargetValue(i==quality ? 1.f : 0.f);
            mix[i].setCurrentAndTargetValue(i==voice ? 1.f : 0.f);
        }
        level.setCurrentAndTargetValue(s.volume);
        colour.setCurrentAndTargetValue(s.tone);
        direct.setCurrentAndTargetValue(s.toneBypass ? 1.f : 0.f);
        drive.setCurrentAndTargetValue(s.sustain);
        middle.setCurrentAndTargetValue(s.mids);
        fluff.setCurrentAndTargetValue(s.cloud);
        wet.setCurrentAndTargetValue(s.bypass ? 0.f : 1.f);
    }
    void process(juce::AudioBuffer<float>& audio,Settings s)
    {
        inputPeak=0;
        if (!capacity || !audio.getNumChannels() || audio.getNumChannels()>2) return;
        level.setTargetValue(s.volume);
        colour.setTargetValue(s.tone);
        direct.setTargetValue(s.toneBypass ? 1.f : 0.f);
        drive.setTargetValue(s.sustain);
        middle.setTargetValue(s.mids);
        fluff.setTargetValue(s.cloud);
        wet.setTargetValue(s.bypass ? 0.f : 1.f);
        if (voice!=s.mode)
        {
            voice=s.mode;
            if (mix[voice].getCurrentValue()==0)
            {
                const int from=dominant([this](int i){ return mix[i].getCurrentValue(); });
                for (auto& p: paths) for (auto& ch: p.voices)
                {
                    ch[voice]={};
                    ch[voice].envelope=ch[from].envelope;
                }
            }
            for (int i=0; i<3; ++i) fade(mix[i],i==voice);
        }
        if (quality!=s.quality)
        {
            quality=s.quality;
            warmup=0;
            // Keep the previous blend until the new FIR and delay have filled.
            if (paths[quality].weight.getCurrentValue()==0)
            {
                const int from=dominant([this](int i){ return paths[i].weight.getCurrentValue(); });
                paths[quality].reset();
                for (int ch=0; ch<2; ++ch)
                    for (int m=0; m<3; ++m)
                        paths[quality].voices[ch][m].envelope=paths[from].voices[ch][m].envelope;
                warmup=prime;
            }
            for (int i=0; i<3; ++i) fade(paths[i].weight,i==quality);
        }
        for (int i=0; i<audio.getNumSamples(); i+=capacity)
            chunk(Block(audio).getSubBlock(i,std::min(capacity,audio.getNumSamples()-i)));
    }
private:
    void chunk(Block audio)
    {
        const auto n=audio.getNumSamples();
        for (size_t i=0; i<n; ++i)
        {
            for (size_t ch=0; ch<audio.getNumChannels(); ++ch)
            {
                auto& x=audio.getChannelPointer(ch)[i];
                // Drop corrupt samples before even the first FIR multiply.
                if (!std::isfinite(x) || std::abs(x)>1.e12f) x=0;
                inputPeak=std::max(inputPeak,std::abs(x));
            }
            auto& f=frames[i];
            f.tone=colour.getNextValue();
            f.direct=direct.getNextValue();
            const float d=drive.getNextValue();
            f.drive=.085f+13.f*d*d*d;
            f.cloud=fluff.getNextValue();
            for (int m=0; m<3; ++m) f.blend[m]=mix[m].getNextValue();
        }
        for (auto& p: paths)
            if (p.weight.getTargetValue()>0 || p.weight.getCurrentValue()>0)
                p.render(audio,frames.data(),clip);
        dry.process(audio);
        for (size_t i=0; i<n; ++i)
        {
            float sum[2]{};
            for (auto& p: paths)
            {
                const float w=warmup ? p.weight.getCurrentValue() : p.weight.getNextValue();
                if (w>0)
                    for (size_t ch=0; ch<audio.getNumChannels(); ++ch)
                        sum[ch]+=w*p.output.getReadPointer((int)ch)[i];
            }
            if (warmup) --warmup;
            const float v=level.getNextValue(), blend=wet.getNextValue();
            const float m=middle.getNextValue()-.5f;
            const float trim=m*(m<0 ? 1.25f : 4.3f);
            for (size_t ch=0; ch<audio.getNumChannels(); ++ch)
            {
                const float y=recovery[ch].tick(sum[ch],g,trim,hp);
                auto& x=audio.getChannelPointer(ch)[i];
                x=(1-blend)*x+blend*y*(2.45f*v*v);
            }
        }
    }
};
}
