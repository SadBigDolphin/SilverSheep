#include "../Source/Processor.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
using namespace juce;
using namespace silversheep;
static void check(bool ok, String msg)
{
    if (!ok) throw std::runtime_error(msg.toStdString());
}
static void saveImage(File f, Image image)
{
    FileOutputStream stream(f);
    stream.setPosition(0);
    stream.truncate();
    check(PNGImageFormat().writeImageToStream(image,stream),"PNG");
}
static void manifest(Processor& p,File path)
{
    auto doc = JSON::parse(path);
    auto* params = doc["parameters"].getArray();
    check(doc["plugin"].toString() == p.getName() && doc["version"].toString() == JucePlugin_VersionString
          && params && params->size() == p.getParameters().size(),"Manifest");
    StringArray seen;
    for (int i=0; i<params->size(); ++i)
    {
        auto item = params->getReference(i);
        auto* q = p.state.getParameter(item["id"].toString());
        check(q && p.getParameters()[i] == q && q->getName(64) == item["name"].toString(),"Name/ID");
        check(!seen.contains(q->getName(64),true) && q->isAutomatable(),"Duplicate name or missing automation");
        seen.add(q->getName(64));
        auto range = q->getNormalisableRange();
        auto close = [](float a, float b) { return std::abs(a-b)<.0001f; };
        check(close(q->convertFrom0to1(q->getDefaultValue()),(float)item["default"]),"Default");
        if (auto* choices = item["choices"].getArray())
        {
            check(item["type"].toString()=="choice" && dynamic_cast<AudioParameterChoice*>(q)
                  && q->getNumSteps() == choices->size(),"Choice count");
            for (int n=0; n<choices->size(); ++n)
                check(q->getText(q->convertTo0to1((float)n),64) == (*choices)[n].toString(),"Choice text");
        }
        else if (item["type"].toString()=="bool") check(q->isBoolean(),"Bool");
        else check(item["type"].toString()=="float" && dynamic_cast<AudioParameterFloat*>(q)
                   && close(range.start,item["min"]) && close(range.end,item["max"]) &&
                   close(range.skew,item["skew"]) && close(range.interval,item["step"]) &&
                   q->getLabel() == item["unit"].toString(),"Range");
        for (float t : {0.f,.5f,1.f})
            if (q->getNumSteps() > 2 || t != .5f)
                check(close(q->convertTo0to1(q->convertFrom0to1(t)),t),"Round trip");
    }
    auto previous=p.state.copyState();
    previous.removeChild(previous.getChildWithProperty("id","oversampling"),nullptr);
    MemoryBlock bytes;
    AudioProcessor::copyXmlToBinary(*previous.createXml(),bytes);
    p.state.getParameter("oversampling")->setValueNotifyingHost(0);
    p.setStateInformation(bytes.getData(),(int)bytes.getSize());
    check(p.settings().quality==1, "Missing oversampling should recover 4x");
}
constexpr int rate = 48000;
// Identical automation events split into different host buffer lengths.
static void partitions()
{
    auto render = [](int block)
    {
        Settings s{.4f,.3f,.5f,.65f,.8f,1,false,0};
        Engine fx;
        fx.prepare(rate,127,s);
        AudioBuffer<float> data(2,8192);
        Random noise(1983);
        for (int i=0; i<data.getNumSamples(); ++i)
            for (int c=0; c<2; ++c) data.setSample(c,i,noise.nextFloat()*.2f-.1f);
        for (int i=0; i<8192; i+=block)
        {
            s.quality = (i/1024)%3;
            s.mode = (i/1024+1)%3;
            s.sustain = .15f + (i/1024)*.12f;
            s.bypass = (i/1024)==3;
            s.toneBypass = (i/1024)%2==1;
            AudioBuffer<float> sub(data.getArrayOfWritePointers(),2,i,block);
            fx.process(sub,s);
        }
        return data;
    };
    auto a = render(32), b = render(1024);
    for (int c=0; c<2; ++c)
        for (int i=0; i<8192; ++i)
            check(std::abs(a.getSample(c,i) - b.getSample(c,i)) < .00002f,"Block-size dependent output");
}
static void demo(Processor& p,File f)
{
    // Short synthetic plucked-string riff. Repeat the exact same input for A/B.
    constexpr int beat = 12000, size = 12 * beat;
    AudioBuffer<float> riff(1,size);
    riff.clear();
    Random rnd(74);
    auto pluck = [&](int start,int note,int length,float gain,bool muted)
    {
        const int n = roundToInt(rate / MidiMessage::getMidiNoteInHertz(note) - .5);
        std::vector<float> ring(n);
        for (auto& v:ring) v = rnd.nextFloat()-.5f;
        float z=0;
        for (int i=0; i<length; ++i)
        {
            auto& s = ring[i%n];
            float current = s;
            s = (muted ? .91f : .993f)*.5f*(s + ring[(i+1)%n]);
            z += .24f*(current-z);
            float env = jmin(1.f,i/55.f,(length-i)/850.f);
            riff.addSample(0,start+i,z*gain*env);
        }
    };
    for (int i : {0,1,2,4,5,6,8})
    {
        int root = i == 2 ? 43 : i == 6 ? 45 : 40;
        bool muted = i%4 < 2;
        for (int s=0; s<3; ++s)
            pluck(i*beat+90*s,root+s*7-(s==2 ? 2 : 0),muted ? 9300 : i == 8 ? 42000 : 23000,.42f,muted);
    }
    AudioBuffer<float> result(1,size*6);
    MidiBuffer midi;
    // Dry, Velvet, Wool, Riot, Riot with Tone Bypass, Velvet with full Cloud.
    float riotGain=1, riotRms=0;
    for (int j=0; j<6; ++j)
    {
        AudioBuffer<float> audio(riff);
        if (j)
        {
            p.state.getParameter("mode")->setValueNotifyingHost(j==5 ? 0.f : jmin(2,j-1)*.5f);
            p.state.getParameter("cloud")->setValueNotifyingHost(j==5 ? 1.f : 0.f);
            p.state.getParameter("toneBypass")->setValueNotifyingHost(j==4 ? 1.f : 0.f);
            p.prepareToPlay(rate,257);
            p.processBlock(audio,midi);
        }
        const float rms=audio.getRMSLevel(0,0,size);
        std::cout<<"Demo "<<j<<" RMS "<<rms<<std::endl;
        check(rms>.005f,"Demo silent");
        auto gain=jmin(.82f/audio.getMagnitude(0,size),.095f/rms);
        if (j==3) { riotGain=gain; riotRms=rms; }
        if (j==4)
        {
            gain=riotGain;
            std::cout<<"Riot Tone Bypass RMS change (dB) "<<Decibels::gainToDecibels(rms/riotRms)<<std::endl;
            check(gain*audio.getMagnitude(0,size)<1,"Tone Bypass demo clipped");
        }
        audio.applyGain(gain);
        result.copyFrom(0,j*size,audio,0,0,size);
    }
    auto file = f.createOutputStream();
    check(file && file->setPosition(0) && file->truncate().wasOk(),"WAV file");
    std::unique_ptr<OutputStream> stream(std::move(file));
    auto writer = WavAudioFormat().createWriterFor(stream,AudioFormatWriterOptions()
                 .withSampleRate(rate).withNumChannels(1).withBitsPerSample(24));
    check(writer && writer->writeFromAudioSampleBuffer(result,0,result.getNumSamples()),"WAV");
}


static void views(File out)
{
    Processor p;
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    editor->setSize(540,780);
    saveImage(out.getChildFile("SilverSheep.png"), editor->createComponentSnapshot(editor->getLocalBounds()));
    constexpr int height=230;
    Image portraits(Image::RGB,1000,2*height,true);
    auto portrait=[&]{ return editor->createComponentSnapshot({20,335,500,height}); };
    auto different=[](const Image& a,const Image& b,Rectangle<int> region)
    {
        int changed=0;
        for (int y=region.getY(); y<region.getBottom(); ++y)
            for (int x=region.getX(); x<region.getRight(); ++x)
                if (a.getPixelAt(x,y)!=b.getPixelAt(x,y)) ++changed;
        return changed;
    };
    auto normal=portrait();
    p.state.getParameter("cloud")->setValueNotifyingHost(1);
    auto fluffy=portrait();
    check(different(normal,fluffy,{141,75,60,33})<50,"Cloud displaced face");
    check(different(normal,fluffy,{5,130,78,73})>500,"Missing fleece");
    Image clouds(Image::RGB,1000,height,true);
    Graphics(clouds).drawImageAt(normal,0,0);
    Graphics(clouds).drawImageAt(fluffy,500,0);
    saveImage(out.getChildFile("Cloud.png"),clouds);
    Image prev;
    for (int i=0; i<4; ++i)
    {
        p.state.getParameter("mode")->setValueNotifyingHost(.5f*jmin(i,2));
        p.state.getParameter("cloud")->setValueNotifyingHost(i==1 ? 1.f : 0.f);
        p.state.getParameter("bypass")->setValueNotifyingHost(i==3 ? 1.f : 0.f);
        auto frame=portrait();
        if (i) check(different(prev,frame,{140,65,90,55})>1000,"Expression did not change");
        Graphics(portraits).drawImageAt(frame,(i%2)*500,(i/2)*height);
        prev=frame;
    }
    saveImage(out.getChildFile("Expressions.png"),portraits);
    p.state.getParameter("bypass")->setValueNotifyingHost(0);
    auto* direct=p.state.getParameter("toneBypass");
    direct->setValueNotifyingHost(1);
    saveImage(out.getChildFile("ToneBypass.png"),editor->createComponentSnapshot(editor->getLocalBounds()));
    editor.reset();
    p.state.getParameter("cloud")->setValueNotifyingHost(.861f);
    p.state.getParameter("mode")->setValueNotifyingHost(1);
    p.state.getParameter("oversampling")->setValueNotifyingHost(0);
    editor.reset(p.createEditor());
    auto* panel=editor->getChildComponent(0);
    int k=0, options=0;
    Slider* toneDial=nullptr;
    for (auto* c: panel->getChildren())
    {
        if (auto* dial=dynamic_cast<Slider*>(c))
        {
            if (dial->getName()=="Tone") toneDial=dial;
            auto* param=p.state.getParameter(definitions[k++].id);
            check(std::abs(dial->getValue()-param->getValue())<.001,"Reopen");
            dial->setValue(.648,sendNotificationSync);
            check(std::abs(param->getValue()-.648f)<.001,"Knob");
        }
        if (auto* key=dynamic_cast<Button*>(c); key && key->getName()!="Bypass")
        {
            if (key->getName()=="Tone Bypass")
            {
                check(key->getToggleState() && toneDial && !toneDial->isEnabled(),"Tone Bypass reopen");
                key->setToggleState(false,sendNotificationSync);
                check(!p.settings().toneBypass && toneDial->isEnabled(),"Tone Bypass click");
                direct->setValueNotifyingHost(1);
                check(!toneDial->isEnabled() && !p.settings().bypass,"Tone Bypass automation");
                continue;
            }
            auto* q=p.state.getParameter(options<3 ? "mode":"oversampling");
            check(key->getToggleState()==(q->getValue()==.5f*(options%3)),"Choice sync");
            key->onClick();
            check(q->getValue()==.5f*(options%3) && key->getToggleState(),"Choice");
            ++options;
        }
    }
    check(k==5 && options==6 && toneDial && !toneDial->isEnabled(),"UI controls");
}

static void independence()
{
    Processor a,b,reference;
    MidiBuffer midi;
    for (auto* p: {&a,&b,&reference}) p->prepareToPlay(rate,128);
    for (int j=0; j<8; ++j)
    {
        AudioBuffer<float> x(2,128);
        for (int i=0; i<128; ++i)
            for (int c=0; c<2; ++c)
                x.setSample(c,i,.21f*std::sin(.045f*(i+128*j)+c));
        AudioBuffer<float> y(x), z(x);
        b.processBlock(y,midi);
        a.state.getParameter("cloud")->setValueNotifyingHost(.12f*j);
        a.state.getParameter("mode")->setValueNotifyingHost(.5f*(j%3));
        a.processBlock(x,midi);
        a.reset();
        reference.processBlock(z,midi);
        for (int c=0; c<2; ++c)
            for (int i=0; i<128; ++i)
                check(y.getSample(c,i)==z.getSample(c,i),"Instance isolation");
    }
    MemoryBlock bytes;
    a.getStateInformation(bytes);
    b.setStateInformation(bytes.getData(),(int)bytes.getSize());
    check(b.settings().mode==1 && std::abs(b.settings().cloud-.84f)<.001,"State");
    b.reset();
    AudioBuffer<float> x(2,1024);
    x.clear();
    x.setSample(0,0,.2f);
    AudioBuffer<float> y(x);
    a.processBlock(x,midi);
    b.processBlock(y,midi);
    for (int i=0; i<1024; ++i)
        check(x.getSample(0,i)==y.getSample(0,i),"Audible recall");
}

static void automation()
{
    Settings s{.5f,.5f,.32f,.5f,0,0,false,0};
    Engine fx;
    fx.prepare(rate,64,s);
    int sample=0;
    float previous=0, step=0;
    for (int n: {2100,523,725,413,850,1255,2000,2000})
    {
        AudioBuffer<float> b(1,n);
        for (int i=0; i<n; ++i)
            b.setSample(0,i,.07f*std::sin(MathConstants<double>::twoPi*(sample+i)*100/rate));
        fx.process(b,s);
        for (int i=0; i<n; ++i)
        {
            float y=b.getSample(0,i);
            step=jmax(step,std::abs(y-previous));
            previous=y;
        }
        sample+=n;
        s.quality=(s.quality+1)%3;
        s.mode=(s.mode+2)%3;
        s.cloud=1-s.cloud;
    }
    std::cout<<"100 Hz switching max step "<<step<<std::endl;
    check(step<.035f,"Switching transient");
    AudioBuffer<float> silence(1,(int)(rate*fx.tailSeconds())+1024);
    silence.clear();
    fx.process(silence,s);
    check(silence.getMagnitude(silence.getNumSamples()-1024,1024)<1.e-5f,"Tail");
}

// A quality change during a quiet note must not restart the Cloud attack.
static void cloudRecall()
{
    for (int mode=0; mode<3; ++mode)
    {
        Settings s{.5f,.45f,.46f,.5f,1,mode,false,1};
        Engine ref, switched;
        for (auto* e: {&ref,&switched}) e->prepare(rate,128,s);
        AudioBuffer<float> before(1,6000), after(1,4096);
        for (int i=0; i<6000; ++i)
            before.setSample(0,i,(i<4800 ? .28f : .003f)*std::sin(MathConstants<double>::twoPi*i/120));
        for (int i=0; i<4096; ++i)
            after.setSample(0,i,.003f*std::sin(MathConstants<double>::twoPi*i/120));
        AudioBuffer<float> a(before), b(after);
        ref.process(before,s);
        switched.process(a,s);
        ref.process(after,s);
        s.quality=2;
        switched.process(b,s);
        float drift=Decibels::gainToDecibels(b.getRMSLevel(0,1200,1920)/after.getRMSLevel(0,1200,1920));
        std::cout<<"Cloud 4x -> 8x drift (dB), mode "<<mode<<": "<<drift<<std::endl;
        check(std::abs(drift)<.15f,"Cloud gain reset");
    }
}

static void performance()
{
    ScopedNoDenormals guard;
    Engine fx;
    Settings s{.5f,.45f,.72f,.5f,1,0,false,1};
    fx.prepare(rate,128,s);
    AudioBuffer<float> in(2,128), block(2,128);
    for (int i=0; i<128; ++i)
        for (int c=0; c<2; ++c)
            in.setSample(c,i,.21f*std::sin(MathConstants<double>::twoPi*i/128+c));
    for (int q=0; q<3; ++q)
    {
        s.quality=q;
        fx.reset(s);
        const double start=Time::getMillisecondCounterHiRes();
        for (int i=0; i<750; ++i)
        {
            for (int c=0;c<2;++c) block.copyFrom(c,0,in,c,0,128);
            fx.process(block,s);
        }
        std::cout<<qualities[q]<<" stereo 2 s (ms): "<<Time::getMillisecondCounterHiRes()-start<<std::endl;
    }
}

// Coherent 4.7 kHz input. Remove every in-band harmonic and measure
// the remaining energy, including foldback, relative to the total.
static void spectralResidual()
{
    Engine fx;
    Settings s{.5f,.65f,.72f,.5f,0,0,false,0};
    fx.prepare(rate,128,s);
    constexpr int window=4800;
    AudioBuffer<float> b(1,window*3);
    const double w=MathConstants<double>::twoPi*4700/rate;
    for (s.mode=0; s.mode<3; ++s.mode)
    {
        double native=0;
        for (s.quality=0; s.quality<3; ++s.quality)
        {
            fx.reset(s);
            for (int i=0; i<3*window; ++i) b.setSample(0,i,.16f*std::sin(w*i));
            fx.process(b,s);
            const auto* y=b.getReadPointer(0,2*window);
            double total=0, harmonic=0;
            for (int i=0; i<window; ++i) total+=double(y[i])*y[i];
            for (int h=1; h<=5; ++h)
            {
                double re=0, im=0;
                for (int i=0; i<window; ++i)
                {
                    re+=y[i]*std::cos(w*h*i);
                    im+=y[i]*std::sin(w*h*i);
                }
                harmonic+=2*(re*re+im*im)/window;
            }
            check(total>0 && std::isfinite(total),"Spectral test signal");
            const double residual=10*std::log10(std::max(1.e-15,(total-harmonic)/total));
            std::cout<<modes[s.mode]<<" "<<qualities[s.quality]<<" residual dB "<<residual<<std::endl;
            if (!s.quality) native=residual;
            else check(residual<native-6,"In-band residual");
        }
    }
}

static void extremes()
{
    ScopedNoDenormals guard;
    Processor p;
    MidiBuffer midi;
    p.state.getParameter("volume")->setValueNotifyingHost(0);
    p.prepareToPlay(rate,128);
    AudioBuffer<float> b(2,257);
    b.clear();
    b.setSample(1,64,.2f);
    p.processBlock(b,midi);
    check(p.activity.load()==.2f && b.getMagnitude(0,257)==0,"Pre-fuzz input meter");
    Random rnd(104);
    Engine fx;
    Settings s{1,1,1,1,1,0,false,0};
    for (int sr: {32000,44100,48000,88200,96000,192000})
    {
        fx.prepare(sr,1,s);
        for (int j=0; j<96; ++j)
        {
            s.quality=(j/12)%3;
            s.mode=(j/8)%3;
            s.tone=float((j/9)%2);
            s.cloud=float((j/11)%2);
            for (int i=0; i<257; ++i) b.setSample(0,i,2*rnd.nextFloat()-1);
            b.clear(1,0,257);
            b.setSample(0,3,std::numeric_limits<float>::max());
            b.setSample(0,7,std::numeric_limits<float>::infinity());
            b.setSample(0,15,std::numeric_limits<float>::quiet_NaN());
            fx.process(b,s);
            check(b.getMagnitude(1,0,257)==0,"Channel leakage");
            for (int i=0; i<257; ++i)
                check(std::isfinite(b.getSample(0,i)) && std::abs(b.getSample(0,i))<12,"Stability");
        }
    }
}

static void circuit()
{
    float nativeAlias=0;
    for (int q=0; q<3; ++q)
    {
        Engine fx;
        Settings s{.5f,.5f,.5f,.5f,0,0,true,q};
        fx.prepare(rate,70,s);
        const int latency=fx.latencySamples();
        AudioBuffer<float> b(1,8192);
        b.clear();
        b.setSample(0,0,.75f);
        fx.process(b,s);
        for (int i=0;i<8192;++i)
            check(b.getSample(0,i)==(i==latency?.75f:0.f),"Bypass alignment");
        s.bypass=false;
        auto response = [&](int hz,float amplitude)
        {
            fx.reset(s);
            for (int i=0;i<8192;++i)
                b.setSample(0,i,amplitude*std::sin(MathConstants<double>::twoPi*i*hz/rate));
            fx.process(b,s);
            return b.getRMSLevel(0,4096,4096);
        };
        const float velvet=response(82,.003f);
        s.mode=1;
        const float wool=response(82,.003f);
        s.mode=2;
        const float riot=response(82,.003f);
        std::cout<<"82 Hz Velvet, Wool, Riot "<<velvet<<" "<<wool<<" "<<riot<<std::endl;
        check(wool>velvet && riot<velvet && riot>0,"Voice response");
        s.mode=0;
        s.tone=0;
        const auto dark=response(6000,.01f);
        s.tone=1;
        check(response(6000,.01f)>dark*3,"Tone");
        s.tone=.5f;
        const auto mid=response(880,.001f);
        check(response(250,.001f)>mid && response(2500,.001f)>mid,"Scooped tone");
        s.mids=0;
        check(response(880,.001f)<mid*.6f,"Mid cut");
        s.mids=1;
        check(response(880,.001f)>mid*2,"Mid boost");
        s.mids=.5f;
        for (int m=0; m<3; ++m)
        {
            s.mode=m;
            s.cloud=0;
            const auto bass=response(82,.003f);
            const auto top=response(6500,.18f);
            s.cloud=1;
            check(response(82,.003f)>bass && response(6500,.18f)<top,"Cloud direction");
        }
        s.sustain=0;
        const auto quiet=response(700,.001f);
        s.sustain=1;
        check(response(700,.001f)>10*quiet,"Sustain");
        // At 48 kHz a 7 kHz sine's fifth harmonic folds to 13 kHz.
        s.tone=1;
        s.cloud=0;
        response(7000,.22f);
        double re=0,im=0;
        for (int i=4800; i<7200; ++i)
        {
            auto a=MathConstants<double>::twoPi*13000*i/rate;
            re+=b.getSample(0,i)*std::cos(a);
            im+=b.getSample(0,i)*std::sin(a);
        }
        const float alias=(float)std::hypot(re,im)/1200;
        std::cout<<"13 kHz alias "<<alias<<std::endl;
        if (q==0) nativeAlias=alias;
        else check(alias<nativeAlias*.3f,"Oversampling rejection");
        s.volume=0;
        check(response(700,.5f)==0,"Mute");
    }
}

static void toneSwitch()
{
    Engine fx;
    Settings s{.5f,.5f,.65f,.5f,.4f,0,false,1};
    fx.prepare(rate,128,s);
    AudioBuffer<float> input(1,4800);
    for (int i=0; i<input.getNumSamples(); ++i)
        input.setSample(0,i,.03f*std::sin(MathConstants<double>::twoPi*880*i/rate));
    auto render=[&](bool direct,float t)
    {
        s.toneBypass=direct;
        s.tone=t;
        fx.reset(s);
        AudioBuffer<float> b(input);
        fx.process(b,s);
        return b;
    };
    for (s.quality=0; s.quality<3; ++s.quality)
        for (s.mode=0; s.mode<3; ++s.mode)
        {
            auto normal=render(false,.5f);
            auto a=render(true,0);
            auto b=render(true,1);
            for (int i=0; i<4800; ++i)
                check(a.getSample(0,i)==b.getSample(0,i),"Tone leaked through bypass");
            check(a.getRMSLevel(0,2400,2400)>normal.getRMSLevel(0,2400,2400)*1.05f,
                  "Tone Bypass did not recover mids");
            s.bypass=true;
            auto dry=render(true,1);
            for (int i=0; i<4800; ++i)
                check(dry.getSample(0,i)==(i<fx.latencySamples() ? 0.f : input.getSample(0,i-fx.latencySamples())),
                      "Footswitch must take priority");
            s.bypass=false;
        }
}
int main(int argc,char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc==2,"Pass project directory");
    const auto root=File::getCurrentWorkingDirectory().getChildFile(argv[1]);
    const auto out=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("checks");
    check(out.createDirectory().wasOk(),"Output dir");
    Processor p;
    check(p.state.getRawParameterValue("oversampling")->load()==0, "Oversampling must start off");
    manifest(p,root.getChildFile("parameters.json"));
    views(out);
    partitions();
    independence();
    automation();
    cloudRecall();
    performance();
    extremes();
    spectralResidual();
    circuit();
    toneSwitch();
    demo(p,out.getChildFile("SilverSheep.wav"));
    std::cout<<"All checks passed"<<std::endl;
    return 0;
}
catch (const std::exception& e) { std::cerr<<e.what()<<std::endl; return 1; }
