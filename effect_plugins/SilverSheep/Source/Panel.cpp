#include "Panel.h"
#include <SheepArt.h>

namespace silversheep
{
namespace
{
using namespace juce;
const Colour ink(0xff252243), rose(0xffa14773), pearl(0xfff9f7ff);

void label(Graphics& g,const String& s,int x,int y,int w,float h,Colour c=ink)
{
    g.setColour(c);
    g.setFont(Font(FontOptions("Trebuchet MS",h,Font::bold)).withExtraKerningFactor(.075f));
    g.drawText(s,x-w/2,y-12,w,24,Justification::centred,false);
}

void star(Graphics& g,float x,float y,float r,Colour c)
{
    Path p;
    p.startNewSubPath(x,y-r);
    p.quadraticTo(x,y,x+.76f*r,y);
    p.quadraticTo(x,y,x,y+r);
    p.quadraticTo(x,y,x-.76f*r,y);
    p.quadraticTo(x,y,x,y-r);
    g.setColour(c);
    g.fillPath(p);
}

ColourGradient metal(float r)
{
    ColourGradient grad(Colour(0xff646177),-r,-r,Colour(0xff757284),r,r,false);
    grad.addColour(.18,Colours::white);
    grad.addColour(.39,Colour(0xff9f9cb1));
    grad.addColour(.52,Colour(0xfff9fcff));
    grad.addColour(.78,Colour(0xff817e92));
    grad.addColour(.88,Colour(0xffebebf6));
    return grad;
}
void disc(Graphics& g,float r) { g.fillEllipse(-r,-r,2*r,2*r); }

struct Knob final : Slider
{
    void paint(Graphics& g) override
    {
        const float angle=((float)getValue()-.5f)*4.84f;
        const bool over=isMouseOverOrDragging() || hasKeyboardFocus(true);
        g.addTransform(AffineTransform::scale(getWidth()/120.f));
        g.addTransform(AffineTransform::translation(60,60));
        for (int j=-6; j<=6; ++j)
        {
            auto pt=[](float a,float r){ return Point<float>(std::sin(a)*r,-std::cos(a)*r); };
            const float a=j*2.42f/6;
            g.setColour(j==0 ? rose : ink);
            g.drawLine({pt(a,49),pt(a,j%3==0 ? 57 : 53)},j%3==0 ? 2.8f : 1.6f);
        }
        g.setColour(ink.withAlpha(.24f));
        g.fillEllipse(-44,-38,90,90);
        g.setColour(ink);
        disc(g,45);
        g.setGradientFill(ColourGradient(Colour(0xff6c687e),0,-43,Colour(0xff181528),0,41,false));
        disc(g,43);
        for (int i=0; i<44; ++i)
        {
            const auto a=i*MathConstants<float>::twoPi/44;
            g.setColour(pearl.withAlpha(.23f));
            g.drawLine(std::sin(a)*37,std::cos(a)*37,std::sin(a)*42,std::cos(a)*42,1.3f);
        }
        g.setGradientFill(metal(37));
        disc(g,37);
        g.setColour(ink);
        disc(g,34);
        g.setGradientFill(ColourGradient(Colour(0xff494563),-16,-35,Colour(0xff201e35),10,30,false));
        disc(g,33);
        g.setColour(over ? Colour(0xffffb3ce) : pearl);
        g.drawLine(std::sin(angle)*13,-std::cos(angle)*13,std::sin(angle)*41,-std::cos(angle)*41,5);
        if (over)
        {
            g.setColour(ink);
            disc(g,31);
            label(g,String(getValue()*100,1)+"%",0,0,61,17,pearl);
        }
    }
    void mouseEnter(const MouseEvent& e) override { Slider::mouseEnter(e); repaint(); }
    void mouseExit(const MouseEvent& e) override { Slider::mouseExit(e); repaint(); }
};

struct Key final : Button
{
    Key() : Button("") { setMouseCursor(MouseCursor::PointingHandCursor); }
    void paintButton(Graphics& g,bool over,bool down) override
    {
        const auto b=getLocalBounds().toFloat().reduced(1.5f);
        const bool on=getToggleState();
        g.setColour(on ? ink : pearl.withAlpha(over ? .96f : .45f));
        g.fillRoundedRectangle(b,5);
        g.setColour(down || hasKeyboardFocus(true) ? rose : ink);
        g.drawRoundedRectangle(b,5,1.4f);
        label(g,getName().toUpperCase(),getWidth()/2,getHeight()/2,getWidth(),15,on ? pearl : ink);
    }
};

struct ToneSwitch final : Button
{
    ToneSwitch() : Button("Tone Bypass")
    {
        setClickingTogglesState(true);
        setMouseCursor(MouseCursor::PointingHandCursor);
    }
    void paintButton(Graphics& g,bool hover,bool down) override
    {
        const bool on=getToggleState();
        label(g,"TONE BYPASS",59,17,116,15,on ? rose : ink);
        g.setColour(on ? rose : ink);
        g.fillRoundedRectangle(119,7,38,20,10);
        g.setColour(pearl);
        g.fillEllipse(on ? 139.f : 121.f,9,16,16);
        if (hover || down || hasKeyboardFocus(true))
        {
            g.setColour(rose);
            g.drawRoundedRectangle(116,4,44,26,13,1.5f);
        }
    }
};

struct Stomp final : Button
{
    Stomp() : Button("Bypass")
    {
        setClickingTogglesState(true);
        setMouseCursor(MouseCursor::PointingHandCursor);
    }
    void paintButton(Graphics& g,bool over,bool down) override
    {
        g.addTransform(AffineTransform::translation(52,51));
        Path nut;
        nut.addPolygon({0,0},6,48,MathConstants<float>::halfPi);
        g.setColour(ink.withAlpha(.23f));
        g.fillPath(nut,AffineTransform::translation(1,5));
        g.setGradientFill(metal(46));
        g.fillPath(nut);
        g.setColour(ink);
        g.strokePath(nut,PathStrokeType(1.2f));
        disc(g,39);
        g.setGradientFill(metal(34));
        disc(g,37);
        g.setColour(ink);
        disc(g,31);
        g.addTransform(AffineTransform::translation(0,down ? 1.f : -4.f));
        g.setGradientFill(metal(30));
        disc(g,30);
        g.setGradientFill(ColourGradient(pearl,-18,-26,Colour(0xff9896ac),11,25,false));
        disc(g,25);
        g.setColour(over || hasKeyboardFocus(true) ? rose : pearl.withAlpha(.8f));
        g.drawEllipse(-26,-26,52,52,1.6f);
    }
};

class Panel final : public Component, private Timer
{
    std::atomic<float>& activity;
    Image sheep[4], fleece;
    Knob knobs[5];
    Key keys[2][3];
    ToneSwitch toneSwitch;
    Stomp foot;
    std::unique_ptr<SliderParameterAttachment> sliders[5];
    std::unique_ptr<ParameterAttachment> switches[2];
    std::unique_ptr<ButtonParameterAttachment> power, toneLink;
    float energy=0, pulse=0;

    void timerCallback() override
    {
        const float peak=activity.exchange(0);
        const float next=foot.getToggleState() ? 0 : jlimit(0.f,1.f,peak*4);
        const float old=energy;
        energy+=(next>energy ? .65f : .14f)*(next-energy);
        if (energy<.005f) energy=0;
        if (energy>0) pulse=std::fmod(pulse+.45f,MathConstants<float>::twoPi);
        if (old!=energy || energy>0) repaint(15,331,510,284);
    }

    void drawSheep(Graphics& g,int pose,float lift,float cloudSize)
    {
        const bool asleep=pose==3;
        const float drive=(float)knobs[sustain].getValue();
        const float y=456-lift;
        const float w=asleep ? 416.f : 425+29*drive;
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        if (!asleep)
        {
            // Independent curls emerge from behind the body. No deformation
            // of the face, horns, orbit or panel when Cloud changes.
            const float bounce=energy*std::sin(pulse);
            const float puff=.38f*drive*drive+.62f*cloudSize;
            const float span=145+96*puff+8*bounce;
            g.setOpacity(std::min(1.f,2.4f*puff));
            for (int side: {-1,1})
            {
                const float x=270+side*(70+53*puff+3*bounce);
                const float cy=y+31+14*puff+side*4*bounce;
                g.drawImage(fleece,Rectangle<float>(x-span*.5f,cy-span*.25f,span,span*.5f));
            }
        }
        g.setOpacity(asleep ? .85f : 1.f);
        g.drawImage(sheep[pose],Rectangle<float>(270-w*.5f,y-w*.25f,w,w*.5f));
        g.setOpacity(1);
    }
public:
    Panel(Bindings params,std::atomic<float>& meter) : activity(meter)
    {
        setSize(panelWidth,panelHeight);
        setOpaque(true);
        sheep[0]=ImageCache::getFromMemory(SheepArt::Sheep_png,SheepArt::Sheep_pngSize);
        const auto poses=ImageCache::getFromMemory(SheepArt::Poses_png,SheepArt::Poses_pngSize);
        const int w=poses.getWidth()/2, h=poses.getHeight()/2;
        sheep[1]=poses.getClippedImage({0,0,w,h});
        sheep[2]=poses.getClippedImage({w,0,w,h});
        sheep[3]=poses.getClippedImage({0,h,w,h});
        fleece=poses.getClippedImage({w,h,w,h});
        constexpr int x[]={99,270,441,99,441};
        for (int i=0; i<5; ++i)
        {
            auto& k=knobs[i];
            k.setName(definitions[i].name);
            k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle(Slider::NoTextBox,false,0,0);
            const int r=i<3 ? 60 : 46;
            k.setBounds(x[i]-r,(i<3 ? 146 : 275)-r,2*r,2*r);
            addAndMakeVisible(k);
            sliders[i]=std::make_unique<SliderParameterAttachment>(*params[i],k);
            k.setDoubleClickReturnValue(true,definitions[i].initial);
            k.onValueChange=[this] { repaint(15,331,510,284); };
        }
        for (int row=0; row<2; ++row)
        {
            auto& p=*params[row==0 ? mode : oversampling];
            const int width=row==0 ? 76 : 55;
            for (int i=0; i<3; ++i)
            {
                auto& key=keys[row][i];
                key.setName(p.getText(i*.5f,32));
                key.setTitle(p.getName(64)+" "+key.getName());
                key.setBounds(270-width*3/2+i*width,row==0 ? 265 : 722,width,33);
                key.onClick=[this,row,i]{ switches[row]->setValueAsCompleteGesture((float)i); };
                addAndMakeVisible(key);
            }
            switches[row]=std::make_unique<ParameterAttachment>(p,[this,row](float v)
            {
                for (int i=0; i<3; ++i) keys[row][i].setToggleState(i==roundToInt(v),dontSendNotification);
                repaint();
            });
            switches[row]->sendInitialUpdate();
        }
        toneSwitch.setBounds(188,301,164,34);
        addAndMakeVisible(toneSwitch);
        toneSwitch.onStateChange=[this]
        {
            knobs[tone].setEnabled(!toneSwitch.getToggleState());
            knobs[tone].setAlpha(toneSwitch.getToggleState() ? .4f : 1.f);
        };
        toneLink=std::make_unique<ButtonParameterAttachment>(*params[toneBypass],toneSwitch);
        foot.setBounds(218,600,104,104);
        addAndMakeVisible(foot);
        power=std::make_unique<ButtonParameterAttachment>(*params[bypass],foot);
        foot.onStateChange=[this]{ repaint(); };
        activity.store(0);
        startTimerHz(30);
    }
    ~Panel() override { stopTimer(); }
    void paint(Graphics& g) override
    {
        g.fillAll(ink);
        ColourGradient silver(Colour(0xffb7b5c9),0,100,Colour(0xffaaa8be),540,680,false);
        silver.addColour(.21,Colour(0xfff4f3fa));
        silver.addColour(.52,Colour(0xffcccddd));
        silver.addColour(.79,Colour(0xffececf4));
        g.setGradientFill(silver);
        g.fillRoundedRectangle(2,2,536,776,21);
        g.setColour(pearl);
        g.drawRoundedRectangle(5,5,530,770,18,2.5f);
        g.setColour(ink);
        g.drawRoundedRectangle(12,12,516,756,12,1.5f);
        for (int x: {31,509}) for (int y: {31,749})
        {
            Graphics::ScopedSaveState save(g);
            g.addTransform(AffineTransform::translation((float)x,(float)y));
            g.setColour(ink);
            disc(g,8);
            g.setGradientFill(metal(7));
            disc(g,7);
            g.setColour(ink);
            g.drawLine(-4,3,4,-3,2);
        }
        g.setFont(Font(FontOptions("Georgia",57,Font::bold|Font::italic)));
        g.setColour(pearl);
        g.drawText("Silver Sheep",1,19,540,61,Justification::centred);
        g.setColour(ink);
        g.drawText("Silver Sheep",0,17,540,61,Justification::centred);
        for (int sign: {-1,1})
        {
            star(g,270.f+sign*176,48,14,rose);
            star(g,270.f+sign*194,37,6,ink);
        }
        for (int i=0; i<5; ++i)
            label(g,knobs[i].getName().toUpperCase(),knobs[i].getBounds().getCentreX(),
                  i<3 ? 209 : 324,135,i<3 ? 19.f : 16.f);
        label(g,"VOICE",270,250,120,14);
        const bool on=!foot.getToggleState();
        const float cloudSize=on ? (float)knobs[cloud].getValue() : 0.f;
        const float lift=on ? energy*5 : 0;
        const int pose=!on ? 3 : keys[0][2].getToggleState() ? 2 : keys[0][1].getToggleState() ? 1 : 0;
        drawSheep(g,pose,lift,cloudSize);
        const Colour light(keys[0][2].getToggleState() ? 0xffff634d :
                           keys[0][1].getToggleState() ? 0xff7752ff : 0xffff488c);
        for (int sign: {-1,1})
        {
            star(g,270.f+sign*189,379,7+lift+cloudSize*6,on ? light : ink);
            star(g,270.f+sign*208,391,4+lift,ink);
            star(g,270.f+sign*148,550,8+lift,rose);
        }
        if (on)
        {
            g.setGradientFill(ColourGradient(light,270,586,light.withAlpha(0.f),298+lift,586,true));
            g.fillEllipse(236,552,68,68);
        }
        g.setColour(ink);
        g.fillEllipse(259,575,22,22);
        g.setGradientFill(ColourGradient(on ? pearl : Colour(0xff978598),267,583,
                                         on ? light : ink,273,590,true));
        g.fillEllipse(261,577,18,18);
        label(g,"OVERSAMPLING",270,711,165,13);
        g.setColour(ink.withAlpha(.74f));
        g.setFont(Font(FontOptions("Georgia",12.5f,Font::italic)));
        g.drawText("Melancholy Dolphin",362,739,128,20,Justification::centredRight);
    }
};
}
std::unique_ptr<juce::Component> makePanel(Bindings params,std::atomic<float>& activity)
{
    return std::make_unique<Panel>(params,activity);
}
}
