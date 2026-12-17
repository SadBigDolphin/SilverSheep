#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;
static void check(bool ok, String s)
{
    if (!ok) throw std::runtime_error(s.toStdString());
}
int main(int argc, char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc == 2 || argc == 3, "Pass bundle path and optional previous bundle");
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile(found,File::getCurrentWorkingDirectory().getChildFile(argv[1]).getFullPathName());
    check(found.size() == 1 && found[0]->name == "Silver Sheep" && !found[0]->isInstrument, "Scan");
    String error;
    auto p = format.createInstanceFromDescription(*found[0],48000,257,error);
    check(p != nullptr,error);
    StringArray names;
    for (auto* q : p->getParameters()) names.add(q->getName(128));
    std::cout << names.joinIntoString(", ") << std::endl;
    for (auto name : {"Volume","Tone","Sustain","Mids","Cloud","Mode","Bypass","Oversampling","Tone Bypass"})
    {
        int i = names.indexOf(name);
        check(i >= 0 && names.indexOf(name,false,i + 1) < 0, String("Missing or duplicate ") + name);
        auto* q = p->getParameters()[i];
        check(q->isAutomatable(), name);
        if (q->getName(128) == "Volume")
            check(std::abs(q->getDefaultValue() - .5f) < .001f && std::abs(q->getValue() - .5f) < .001f,
                  "Volume must start at 50%");
        const float goal = q->getNumSteps() == 2 ? 1.f : q->getNumSteps() == 3 ? .5f : .35f;
        q->setValueNotifyingHost(goal);
        MemoryBlock state;
        p->getStateInformation(state);
        q->setValueNotifyingHost(.0f);
        p->setStateInformation(state.getData(),(int)state.getSize());
        check(std::abs(q->getValue() - goal) < .002f,String("Recall ") + name);
        q->setValueNotifyingHost(q->getDefaultValue());
    }
    if (argc==3)
    {
        OwnedArray<PluginDescription> previous;
        format.findAllTypesForFile(previous,File::getCurrentWorkingDirectory().getChildFile(argv[2]).getFullPathName());
        check(previous.size()==1 && previous[0]->uniqueId==found[0]->uniqueId,"Changed VST3 ID");
        auto old=format.createInstanceFromDescription(*previous[0],48000,257,error);
        check(old!=nullptr && old->getParameters().size()==8,"Expected a 0.1.0 or 0.1.1 bundle");
        MemoryBlock original;
        p->getStateInformation(original);
        constexpr float patch[]{.41f,.62f,.79f,.39f,.85f,1.f,0.f,1.f};
        check(names.size()==(int)std::size(patch)+1 && names[8]=="Tone Bypass","Parameter count/order");
        for (int i=0; i<old->getParameters().size(); ++i)
        {
            auto* q=old->getParameters()[i];
            check(q->getName(128)==names[i],"Parameter order");
            q->setValueNotifyingHost(patch[i]);
        }
        MemoryBlock saved;
        old->getStateInformation(saved);
        p->getParameters()[8]->setValueNotifyingHost(1.f);
        p->setStateInformation(saved.getData(),(int)saved.getSize());
        check(p->getParameters()[8]->getValue()==0.f,"Legacy Tone Bypass must be off");
        for (int i=0; i<old->getParameters().size(); ++i)
            check(std::abs(p->getParameters()[i]->getValue()-patch[i])<.001f,"Legacy state: "+names[i]);
        for (auto* plugin: {p.get(),old.get()}) plugin->prepareToPlay(48000,257);
        float delta=0;
        AudioBuffer<float> a(2,257), b(2,257);
        MidiBuffer midi;
        for (int k=0; k<120; ++k)
        {
            for (int ch=0; ch<2; ++ch)
                for (int i=0; i<257; ++i)
                    a.setSample(ch,i,.17f*std::sin((257*k+i)*(.031f+ch*.012f)));
            b.makeCopyOf(a);
            old->processBlock(a,midi);
            p->processBlock(b,midi);
            for (int ch=0; ch<2; ++ch)
                for (int i=0; i<257; ++i)
                    delta=std::max(delta,std::abs(a.getSample(ch,i)-b.getSample(ch,i)));
        }
        std::cout<<"Previous "<<previous[0]->version<<" -> "<<found[0]->version
                 <<" Riot / 8x, max difference "<<delta<<std::endl;
        check(delta<.00001f && a.getMagnitude(0,257)>.01f,"Legacy audio");
        old->releaseResources();
        p->releaseResources();
        p->setStateInformation(original.getData(),(int)original.getSize());
    }
    for (int channels : {1,2})
    for (int rate : {44100,48000,96000})
    {
        p->setPlayConfigDetails(channels,channels,rate,257);
        check(p->getTotalNumInputChannels() == channels && p->getTotalNumOutputChannels() == channels,"Bus");
        p->prepareToPlay(rate,257);
        AudioBuffer<float> b(channels,257);
        MidiBuffer m;
        float peak = 0;
        const int latency = p->getLatencySamples();
        for (int k = 0; k < 120; ++k)
        {
            b.clear();
            for (int i = 0; i < 257; ++i)
                b.setSample(0,i,.13f * std::sin(MathConstants<double>::twoPi * 136 * (k*257+i) / rate));
            p->getParameters()[names.indexOf("Sustain")]->setValueNotifyingHost(k / 119.f);
            p->getParameters()[names.indexOf("Mode")]->setValueNotifyingHost(float((k/21)%3)*.5f);
            p->getParameters()[names.indexOf("Cloud")]->setValueNotifyingHost(1-k/119.f);
            p->getParameters()[names.indexOf("Tone Bypass")]->setValueNotifyingHost(float((k/7)%2));
            p->getParameters()[names.indexOf("Oversampling")]->setValueNotifyingHost(float((k/15)%3) * .5f);
            p->processBlock(b,m);
            check(p->getLatencySamples() == latency && latency > 0, "Latency changed");
            if (channels == 2) check(b.getMagnitude(1,0,257) == 0, "Crosstalk");
            for (int i = 0; i < 257; ++i)
            {
                const float v = b.getSample(0,i);
                check(std::isfinite(v) && std::abs(v) < 1, "Invalid output");
                peak = std::max(peak,std::abs(v));
            }
        }
        check(peak > .06f, "Silent or bypassed");
        std::cout << rate << " Hz, " << channels << " ch, latency " << latency << ", peak " << peak << std::endl;
        p->releaseResources();
    }
    return 0;
}
catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
