#include "Processor.h"
#include "Panel.h"

namespace silversheep
{
class Editor final : public juce::AudioProcessorEditor
{
    std::unique_ptr<juce::Component> panel;
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p)
    {
        Bindings bindings;
        for (int i=0; i<Control::count; ++i)
            bindings[i]=p.state.getParameter(definitions[i].id);
        panel=makePanel(bindings,p.activity);
        addAndMakeVisible(*panel);
        setResizable(true,true);
        getConstrainer()->setFixedAspectRatio(double(panelWidth)/panelHeight);
        setResizeLimits(360,520,900,1300);
        setSize(486,702);
    }
    void resized() override
    {
        panel->setTransform(juce::AffineTransform::scale(getWidth()/float(panelWidth),getHeight()/float(panelHeight)));
    }
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
