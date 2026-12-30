#include "GearUI.h"
namespace ugc::ui
{
static const juce::Colour ink(0xff171a1c), cream(0xfff5f1e8);
juce::Colour accent(Kind k)
{
    switch (k)
    {
    case Kind::drive:
        return juce::Colour(0xffd8a33c);
    case Kind::compressor:
        return juce::Colour(0xff88d5bf);
    case Kind::gate:
        return juce::Colour(0xffbc7962);
    case Kind::chorus:
        return juce::Colour(0xff6996bf);
    case Kind::delay:
        return juce::Colour(0xff5aada5);
    case Kind::reverbPlus:
        return juce::Colour(0xff65e7d3);
    case Kind::reverb:
        return juce::Colour(0xffaa83b4);
    case Kind::eq:
        return juce::Colour(0xff748b9d);
    case Kind::nam:
        return juce::Colour(0xff89c9ff);
    case Kind::amp:
        return juce::Colour(0xffd1b17c);
    case Kind::preamp:
        return juce::Colour(0xffbec9cf);
    case Kind::cabinet:
        return juce::Colour(0xffb79f76);
    default:
        return juce::Colour(0xffa6b6a4);
    }
}
juce::String deviceName(Kind k)
{
    switch (k)
    {
    case Kind::amp:
        return "ULTRA / AMPLIFIER";
    case Kind::cabinet:
        return "CAB / SPEAKERS + MICS";
    case Kind::preamp:
        return "CHANNEL / MIC PREAMP";
    case Kind::nam:
        return "NAM / NEURAL AMP MODELER";
    case Kind::ir:
        return "CAPTURE / CAB & MIC IR";
    case Kind::eq:
        return "FIVE / GRAPHIC EQ";
    case Kind::drive:
        return "GRIT / DRIVE";
    case Kind::compressor:
        return "PRESS / COMPRESSOR";
    case Kind::gate:
        return "HUSH / GATE";
    case Kind::chorus:
        return "TIDE / PHASE SHIFTER";
    case Kind::delay:
        return "ECHO / DELAY";
    case Kind::reverbPlus:
        return "AURORA / REVERB+";
    case Kind::reverb:
        return "SPACE / REVERB";
    default:
        return "ULTRA GIG CHAIN";
    }
}
using C = juce::Colour;
using R = juce::Rectangle<float>;
static const C amber(0xffffb53e), dark(0xff111112);
static void gradient(juce::Graphics &g,R r,C top,C bottom,float radius)
{
    g.setGradientFill(juce::ColourGradient(top,r.getX(),r.getY(),bottom,r.getX(),r.getBottom(),false));
    g.fillRoundedRectangle(r,radius);
}
static void disc(juce::Graphics &g,float x,float y,float radius,C top,C bottom)
{
    g.setGradientFill(juce::ColourGradient(top,x-radius,y-radius,bottom,x+radius,y+radius,false));
    g.fillEllipse(x-radius,y-radius,2*radius,2*radius);
}
void logo(juce::Graphics &g, R area)
{
    static const auto mark = []
    {
        auto p=juce::Drawable::parseSVGPath("M0 0H10V23H22V0H32V26L27 31H5L0 26Z M41 0H69V8H46V23H59V19H52V12H69V26L64 31H41L36 26V5Z M78 0H105V8H83V23H105V31H78L73 26V5Z");
        p.applyTransform(juce::AffineTransform::shear(-.23f,0));
        return p;
    }();
    g.setColour(cream);
    g.fillPath(mark,mark.getTransformToScaleToFit(area,true));
}
static void knob(juce::Graphics &g,float x,float y,float radius,bool gold=false)
{
    disc(g,x,y+2,radius+1,C(0x88000000),C(0xbb000000));
    disc(g,x,y,radius,C(0xff474444),C(0xff060607));
    for (int i=0;i<36;++i)
    {
        const float a=i*juce::MathConstants<float>::twoPi/36;
        float dx=radius*std::sin(a),dy=radius*std::cos(a);
        g.setColour(C(0xff0d0d0e));
        g.drawLine(x+dx*.8f,y+dy*.8f,x+dx,y+dy,.9f);
    }
    disc(g,x,y,radius*.82f,gold?C(0xfff8daa0):C(0xff393738),gold?C(0xffad6d35):dark);
    g.setColour(gold?dark:cream);
    g.drawLine(x,y-radius*.96f,x,y-radius*.44f,1.8f);
}
static void led(juce::Graphics &g,float x,float y,bool enabled)
{
    disc(g,x,y,5.8f,cream,dark);
    disc(g,x,y,4.8f,dark,C(0xff191714));
    if (enabled)
    {
        disc(g,x,y,3.9f,C(0xffffa561),C(0xffba1704));
        disc(g,x-1,y-1,2,cream,C(0xffff7542));
    }
}
static void stomp(juce::Graphics &g,float x,float y)
{
    disc(g,x,y+3,17,dark,C(0x99000000));
    disc(g,x,y,16,cream,C(0xff403c38));
    juce::Path nut;
    nut.addPolygon({x,y},6,15,juce::MathConstants<float>::halfPi);
    g.setGradientFill(juce::ColourGradient(C(0xff544e49),x-10,y-10,cream,x+9,y+8,false));
    g.fillPath(nut);
    disc(g,x,y,11,dark,C(0xff736862));
    disc(g,x,y,9.5f,cream,C(0xff575450));
    disc(g,x,y,7,C(0xff807f7d),cream);
}
void chassis(juce::Graphics &g, R area)
{
    const auto y=area.getCentreY();
    for (int side : {0,1})
    {
        juce::Graphics::ScopedSaveState state(g);
        if (side) g.addTransform(juce::AffineTransform::scale(-1,1).translated(area.getCentreX()*2,0));
        auto edge=area.getX();
        gradient(g,{-2,y-9,edge+3,18},C(0xff363638),C(0xff060607),3);
        gradient(g,{edge-44,y-12,46,24},C(0xff555456),dark,4);
        for (int i=0;i<6;++i)
        {
            g.setColour(dark);
            g.drawVerticalLine((int)edge-42+i*3,y-11,y+11);
        }
        R steel(edge-24,y-14,27,28);
        juce::ColourGradient metal(C(0xff29292a),0,y-14,C(0xff272729),0,y+14,false);
        metal.addColour(.4,cream);
        metal.addColour(.56,C(0xff898785));
        g.setGradientFill(metal);
        g.fillRoundedRectangle(steel,3);
        g.setColour(dark);
        for (int i:{5,17,20}) g.drawLine(edge-i,y-13,edge-i,y+13);
    }
    gradient(g,area,C(0xff575757),C(0xff0a0a0b),16);
    gradient(g,area.reduced(3),C(0xff212122),C(0xff19191a),13);
    g.setColour(C(0xff080809));
    g.drawRoundedRectangle(area.reduced(2),14,2);
    for (float x:{area.getX()+19,area.getRight()-19})
        for(float cy:{area.getY()+18,area.getBottom()-18})
        {
            disc(g,x,cy,5,C(0xfffbf6ed),C(0xff39383c));
            g.setColour(dark);
            g.drawLine(x-3,cy-2,x+3,cy+2,1.4f);
            g.drawLine(x+2,cy-3,x-2,cy+3,1.4f);
        }
}
juce::Point<int> hardwareSize(Kind k)
{
    if (k == Kind::amp) return {204, 134};
    if (k == Kind::cabinet) return {172, 178};
    if (k == Kind::preamp) return {144, 178};
    if (k == Kind::eq) return {166, 178};
    if (k == Kind::ir || k == Kind::nam) return {160, 178};
    if (k == Kind::drive) return {134, 178};
    if (k == Kind::gate) return {116, 178};
    return {126, 178};
}

// Miniature indicators are fixed at noon. Only actual status values are printed.
void hardware(juce::Graphics &g,R r,Kind k,bool selected,bool enabled,const juce::String &display,
              const CabinetView &cabinet,const std::array<float,6> &bands,int count)
{
    juce::Graphics::ScopedSaveState state(g);
    const bool amp=k==Kind::amp, cab=k==Kind::cabinet;
    const auto size = hardwareSize(k);
    const float w = (float) size.x, h = (float) size.y, x = w * .5f;
    g.addTransform(juce::AffineTransform::scale(r.getWidth()/w,r.getHeight()/h).translated(r.getX(),r.getY()));
    const R box(0,0,w,h);
    const C paint = k==Kind::drive ? C(0xffbf3c1c) : k==Kind::compressor ? C(0xff317481) :
        k==Kind::delay ? C(0xff21618f) : k==Kind::preamp ? C(0xff3c485d) :
        k==Kind::chorus ? C(0xffc3752d) : k==Kind::reverb ? C(0xff295778) :
        k==Kind::reverbPlus ? C(0xff5c4078) : k==Kind::eq ? C(0xffa29f96) :
        k==Kind::nam ? C(0xff304b65) : k==Kind::ir ? C(0xff506463) : C(0xff302f30);
    g.setColour(C(0x99000000));
    g.fillRoundedRectangle(box.translated(0,5).expanded(2),10);
    if (selected)
    {
        g.setColour(amber);
        g.drawRoundedRectangle(box.expanded(5),12,2.3f);
    }
    gradient(g,box,paint.brighter(.13f),paint.darker(.66f),9);
    g.setColour(C(0xff09090a));
    g.drawRoundedRectangle(box,9,2);
    g.setColour(C(0x5fffffff));
    g.drawRoundedRectangle(box.reduced(2),7,1.1f);
    auto label=[&](juce::String text,float y,float size,C c=cream,bool italic=false)
    {
        g.setColour(c);
        g.setFont(juce::FontOptions(size,juce::Font::bold | (italic?juce::Font::italic:0)));
        g.drawText(text,R(5,y-size*.64f,w-10,size*1.28f),juce::Justification::centred);
    };
    if (amp || cab)
    {
        R grille(9,10,w-18,amp?74:h-20);
        g.setColour(C(0xff141414));
        g.fillRoundedRectangle(grille,4);
        if(cab)
            for(int i=0;i<cabinet.speakers;++i)
            {
                float size=cabinet.speakers==1?58:35, cx=(i+.5f)*w/cabinet.speakers;
                disc(g,cx,99,size,C(0xff3d3932),dark);
                disc(g,cx,99,size*.42f,dark,C(0xff2f2a23));
            }
        g.setColour(C(0x554f473e));
        for(float j=12;j<grille.getRight();j+=3) g.drawLine(j,12,j,grille.getBottom()-2,1.3f);
        g.setColour(C(0x66837662));
        for(float j=13;j<grille.getBottom();j+=4) g.drawLine(11,j,w-11,j,.8f);
        if (amp)
        {
            gradient(g,{22,-8,w-44,13},C(0xff424243),dark,6);
            logo(g,{x-34,34,68,24});
            gradient(g,{10,90,w-20,30},C(0xfff7cf86),C(0xffb77841),3);
            for (int j=0;j<7;++j) knob(g,46+22*j,105,8,true);
            led(g,23,105,enabled);
        }
        else
        {
            label(cabinet.speakers==1?"1 x 12":"2 x 12",34,21);
            for(int i=0;i<cabinet.microphones;++i)
            {
                juce::Graphics::ScopedSaveState scope(g);
                const float cx=x+(i?1:-1)*(12+cabinet.positions[i]*37);
                const float cy=88+std::min(36.f,cabinet.distances[i]*.5f);
                g.addTransform(juce::AffineTransform::rotation((i?1:-1)*(.18f+cabinet.angles[i]*.005f),cx,cy));
                g.setColour(dark);
                g.drawLine(cx,cy,cx,h+1,7);
                gradient(g,{cx-5,cy,10,48},cream,C(0xff4b4a48),3);
                gradient(g,{cx-9,cy-11,18,26},C(0xff5b5e60),dark,4);
                g.setColour(cream);
                g.drawLine(cx-9,cy+2,cx+9,cy+2,2);
            }
        }
    }
    else if(k==Kind::preamp)
    {
        gradient(g,{14,14,w-28,56},C(0xffc08645),C(0xffffd793),5);
        g.setColour(dark);
        for(int i=-10;i<=10;++i)
        {
            auto a=i*.073f;
            g.drawLine(x+std::sin(a)*55,83-std::cos(a)*55,x+std::sin(a)*60,83-std::cos(a)*60);
        }
        label("VU",54,12,dark);
        float angle=std::clamp(display.getFloatValue()/26+.62f,-.75f,.75f);
        g.drawLine(x,69,x+std::sin(angle)*47,69-std::cos(angle)*47,1.8f);
        label("PREAMP",91,19);
        for(int i:{-1,1}) knob(g,x+29*i,131,21);
        disc(g,x-29,131,16,C(0xffc8482a),C(0xff58190d));
        g.setColour(cream);g.drawLine(x-29,113,x-29,126,2);
        led(g,x,163,enabled);
    }
    else
    {
        if(k==Kind::eq)
        {
            for(int j=0;j<count;++j)
            {
                float cx=22+j*(w-44)/(count-1);
                g.setColour(dark);
                g.fillRoundedRectangle(cx-2,20,4,82,1);
                for(int n=-3;n<=3;++n)g.drawLine(cx-9,61+n*11,cx+9,61+n*11);
                const float y=61-40*bands[j];
                gradient(g,{cx-11,y-6,22,12},C(0xff454544),dark,2);
                g.setColour(cream);g.drawLine(cx-10,y,cx+10,y,2);
            }
            label(count==5?"FIVE  /  EQ":"SIX  /  EQ",118,15);
        }
        else if(k==Kind::nam)
        {
            gradient(g,{12,13,w-24,35},C(0xff08111a),C(0xff102232),4);
            label(display,30,13,accent(k));
            for(int i=-1;i<=1;++i) knob(g,x+i*43,70,13);
            label("IN             MIX           OUT",92,10);
            label("NAM",114,24);
        }
        else if(k==Kind::ir || k==Kind::delay)
        {
            gradient(g,{12,13,w-24,38},C(0xff050e0e),C(0xff0d1d20),4);
            label(display,32,k==Kind::ir?14:21,C(0xff9bdedb));
            for(int i=-1;i<=1;++i) knob(g,x+i*32,75,12);
            label(k==Kind::ir?"IR / WAV":"DELAY",111,23);
        }
        else if(k==Kind::gate || k==Kind::compressor)
        {
            if(k==Kind::gate) knob(g,x,44,27);
            else for(int i:{-1,1}) knob(g,x+26*i,38,20);
            label(k==Kind::gate?"HUSH":"Press",89,31,cream,k==Kind::compressor);
            label(k==Kind::gate?"NOISE GATE":"COMPRESSOR",111,11);
        }
        else if(k==Kind::drive)
        {
            for(int i=-1;i<=1;++i) knob(g,x+i*41,28,16);
            label("DRIVE       MIX       LEVEL",54,10);
            g.setColour(C(0xff301e17));
            g.fillRect(5.f,68.f,w-10,52.f);
            logo(g,{x-39,74,78,23});
            g.setColour(cream);
            for (int y:{68,120}) g.drawLine(5,y,w-5,y,1.5f);
            for (float dx:{13.f,18.f,w-14,w-19}) g.drawLine(dx+2,76,dx-2,94,2);
            label("D R I V E",108,12);
        }
        else
        {
            int n=k==Kind::chorus?2:k==Kind::reverb?3:4;
            for(int i=0;i<n;++i) knob(g,(i+.5f)*w/n,32,n==4?12:17);
            for(int i=0;i<6;++i)
            {
                juce::Path wave;
                wave.startNewSubPath(8,68+i*5);
                wave.cubicTo(45,26+i*7,85,119-i*4,w-8,66+i*5);
                g.setColour(i%2?C(0x99fff1d6):C(0x997acdea));
                g.strokePath(wave,juce::PathStrokeType(1.4f));
            }
            label(k==Kind::chorus?"PHASE":k==Kind::reverb?"REVERB":"REVERB+",110,19);
        }
        stomp(g,x,h-29);
        led(g,21,h-29,enabled);
    }
    if(!enabled)
    {
        g.setColour(C(0x85080809));
        g.fillRoundedRectangle(box,9);
    }
}
Theme::Theme()
{
    setColour(juce::Slider::thumbColourId, juce::Colour(0xffffb53e));
    setColour(juce::Slider::textBoxTextColourId, C(0xffffc367));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff141415));
    setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff565558));
    setColour(juce::ComboBox::textColourId, cream);
    setColour(juce::Label::textColourId, cream);
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xff28282a));
    setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff647e6a));
    setColour(juce::TextButton::textColourOffId, cream);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff232325));
    setColour(juce::PopupMenu::textColourId, cream);
}
void Theme::drawRotarySlider(juce::Graphics &g, int x, int y, int w, int h, float value, float start,
                             float end, juce::Slider &slider)
{
    auto r = std::clamp(std::min(w,h)*.405f, 6.f, 65.f);
    if (!slider.isEnabled())
        g.setOpacity(.35f);
    auto cx = x + w * .5f, cy = y + h * .5f;
    auto col = slider.findColour(juce::Slider::thumbColourId);
    g.setColour(juce::Colour(0xff0c1011));
    g.fillEllipse(cx - r + 1, cy - r + 4, r * 2, r * 2);
    g.setColour(C(slider.isEnabled()?0xffb6b2ab:0xff615e59));
    const int steps = r < 27 ? 20 : 40;
    for(int i=0;i<=steps;++i)
    {
        float a=start+(end-start)*i/steps;
        float dx=std::sin(a),dy=-std::cos(a);
        float outer=r*(i%(steps/10)==0?1.21f:1.14f);
        g.drawLine(cx+dx*r*1.08f,cy+dy*r*1.08f,cx+dx*outer,cy+dy*outer,1);
    }
    r*=.92f;
    juce::Path background, arc;
    background.addCentredArc(cx, cy, r + 2, r + 2, 0, start, end, true);
    g.setColour(juce::Colour(0xff535957));
    g.strokePath(background, juce::PathStrokeType(2));
    arc.addCentredArc(cx, cy, r + 2, r + 2, 0, start, start + value * (end - start), true);
    g.setColour(col);
    g.strokePath(arc, juce::PathStrokeType(std::max(2.f,r*.09f)));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff454443), cx - r, cy - r, juce::Colour(0xff262627),
                                           cx + r, cy + r, false));
    g.fillEllipse(cx - r + 4, cy - r + 4, (r - 4) * 2, (r - 4) * 2);
    auto angle = start + value * (end - start);
    g.setColour(cream);
    g.drawLine(cx + std::sin(angle) * r * .40f, cy - std::cos(angle) * r * .40f,
               cx + std::sin(angle) * r * .76f, cy - std::cos(angle) * r * .76f, 2.8f);
}
void Theme::drawLinearSlider(juce::Graphics &g, int x, int y, int w, int h, float pos, float min, float max,
                             juce::Slider::SliderStyle style, juce::Slider &s)
{
    if (style != juce::Slider::LinearVertical)
    {
        juce::LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, min, max, style, s);
        return;
    }
    auto cx = x + w * .5f;
    if (s.getProperties().contains("graphicEQ"))
    {
        const float zero = y + h * .5f;
        g.setColour(juce::Colour(0xff14212c));
        g.fillRoundedRectangle(cx - 6, y - 5.f, 12.f, h + 10.f, 5.f);
        g.setColour(juce::Colour(0xff0a1017));
        g.fillRoundedRectangle(cx - 3, (float)y, 6.f, (float)h, 3.f);
        g.setFont(juce::FontOptions(12.f, juce::Font::bold));
        for (int db = -12; db <= 12; db += 2)
        {
            const float py = zero - db * h / 24.f;
            const float length = db % 6 == 0 ? 30.f : 20.f;
            g.setColour(juce::Colour(db == 0 ? 0xfff5c573 : 0xff8fa6b7));
            g.drawLine(cx - length, py, cx - 10, py);
            g.drawLine(cx + 10, py, cx + length, py);
            if (db % 6 == 0)
                g.drawText((db > 0 ? "+" : "") + juce::String(db),
                           (int)cx - 65, (int)py - 9, 30, 18, juce::Justification::centredRight);
        }
        g.setColour(juce::Colour(0xffffc261));
        g.fillRect(cx - 2, std::min(zero, pos), 4.f, std::abs(zero - pos));
        g.setColour(juce::Colours::black.withAlpha(.58f));
        g.fillRoundedRectangle(cx - 24, pos - 7, 48.f, 20.f, 4);
        g.setGradientFill(juce::ColourGradient(cream, cx, pos - 9, juce::Colour(0xff86929d), cx, pos + 9, false));
        g.fillRoundedRectangle(cx - 23, pos - 9, 46.f, 18.f, 3);
        g.setColour(ink);
        g.fillRect(cx - 23, pos - 2, 46.f, 4.f);
        g.setColour(juce::Colour(0xffffc261));
        g.fillRect(cx - 20, pos - 1, 40.f, 2.f);
        return;
    }
    if (!s.isEnabled())
        g.setOpacity(.35f);
    g.setColour(juce::Colour(0xff0b1013));
    g.fillRoundedRectangle(cx - 3, (float)y, 6, (float)h, 3);
    g.setColour(juce::Colour(0xff596366));
    for (int i = 0; i < 9; ++i)
    {
        auto py = y + i * h / 8.f;
        g.drawLine(cx - 16, py, cx - 8, py, 1);
        g.drawLine(cx + 8, py, cx + 16, py, 1);
    }
    g.setGradientFill(
        juce::ColourGradient(cream, cx - 12, pos - 6, juce::Colour(0xff8e9798), cx + 12, pos + 6, false));
    g.fillRoundedRectangle(cx - 13, pos - 6, 26, 12, 2);
    g.setColour(s.findColour(juce::Slider::thumbColourId));
    g.fillRect(cx - 10, pos - 1, 20.f, 2.f);
}
void Theme::drawScrollbar(juce::Graphics &g, juce::ScrollBar &bar, int x, int y, int width, int height,
                          bool vertical, int start, int length, bool over, bool down)
{
    if (vertical || bar.getComponentID() != "chain-scroll")
        return juce::LookAndFeel_V4::drawScrollbar(g, bar, x, y, width, height, vertical, start, length, over, down);

    g.fillAll(C(0xff141415));
    g.setColour(C(0xff3b3b3e));
    g.fillRoundedRectangle(R(x, y, width, height).reduced(2), 5);
    const auto thumb = R(start, y, length, height).reduced(2);
    g.setColour(down ? cream : over ? C(0xffffce76) : amber);
    g.fillRoundedRectangle(thumb, 5);
    g.setColour(C(0xff674318));
    for (int dx : {-5, 0, 5})
        g.fillRoundedRectangle(thumb.getCentreX() + dx - 1, thumb.getCentreY() - 4, 2, 8, 1);
}

void Theme::drawButtonText(juce::Graphics &g,juce::TextButton &button,bool,bool)
{
    auto text=button.getButtonText();
    auto voice=button.getProperties()["voice"].toString();
    auto col=voice.isNotEmpty()?C(0xffffc575):button.findColour(button.getToggleState()?
        juce::TextButton::textColourOnId:juce::TextButton::textColourOffId);
    g.setColour(col.withMultipliedAlpha(button.isEnabled()?1.f:.42f));
    g.setFont(juce::FontOptions(button.getHeight()>=32?14.f:12.f,juce::Font::bold));
    g.drawFittedText(voice.isEmpty()?text:voice+"    ▾",button.getLocalBounds().reduced(5,1),juce::Justification::centred,1,.75f);
}
void Theme::drawButtonBackground(juce::Graphics &g, juce::Button &button, const juce::Colour &colour,
                                 bool over, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced(.5f);
    auto c = colour;
    if (!button.isEnabled())
        g.setOpacity(.35f);
    if (button.getToggleState())
        c = juce::Colour(0xff674318);
    if (over)
        c = c.brighter(.12f);
    if (down)
        c = c.darker(.2f);
    if (button.getProperties().contains("tab"))
    {
        if (over || down) g.fillAll(C(0x16ffffff));
        if (button.getToggleState())
        {
            g.setColour(amber);
            g.fillRect(r.removeFromBottom(3).reduced(9,0));
        }
        return;
    }
    g.setColour(c);
    g.fillRoundedRectangle(r, 5);
    g.setColour(c.brighter(.25f));
    g.drawRoundedRectangle(r, 5, 1);
}
} // namespace ugc::ui
