#pragma once
#include "Processor.h"

namespace ugc::ui
{
// Message-thread only. New audio sequence numbers prevent a stopped host
// from being counted as a noise measurement.
struct GateMonitor
{
    struct Point { float level = -120, gr = 0; };
    std::array<Point, 80> history{};
    std::array<float, 30> samples{};
    unsigned sequence = 0;
    int write = 0, collected = -1;
    bool measured = false;
    float floor = -120;
    bool learning() const { return collected >= 0; }
    bool ready() const { return floor > -110 && floor < -12; }
    float suggested(float hysteresis) const
    {
        return std::clamp(std::ceil(floor + hysteresis + 6.f), -80.f, -1.f);
    }
    void start()
    {
        collected = 0;
        measured = false;
        floor = -120;
    }
    void update(const UGCProcessor::GateMeter &meter, float gr)
    {
        auto next = meter.sequence.load();
        if (next == sequence) return;
        sequence = next;
        if (meter.phase.load() == gate::idle)
        {
            history = {};
            measured = false;
            collected = -1;
            floor = -120;
            return;
        }
        const float level = meter.level.load();
        history[write] = {level, gr};
        write = (write + 1) % (int)history.size();
        if (!learning()) return;
        samples[collected++] = level;
        if (collected == (int)samples.size())
        {
            std::sort(samples.begin(), samples.end());
            measured = true;
            floor = samples[26]; // Ignore the three loudest frames.
            collected = -1;
        }
    }

    void paint(juce::Graphics &g, juce::Rectangle<int> area, UGCProcessor &p, int slot) const
    {
        auto get = [&](const char *key){ return p.state.getRawParameterValue(id(slot,Kind::gate,key))->load(); };
        const bool enabled = p.state.getRawParameterValue(commonId(slot,"enabled"))->load() > .5f;
        const auto &meter = p.gateMeters[slot];
        const int phase = enabled ? meter.phase.load() : gate::idle;
        const float open = phase ? meter.openDb.load() : get("threshold");
        const float close = phase ? meter.closeDb.load() : open - get("hysteresis");
        const float level = phase ? meter.level.load() : -120;
        const float gr = phase ? p.moduleReduction[slot].load() : 0;
        const auto mint = juce::Colour(0xff89edc3), amber = juce::Colour(0xffffb879);
        const auto quiet = juce::Colour(0xffb6bfc4);
        const char *names[]{"IDLE", "CLOSED", "CLOSING", "HOLD", "OPEN"};
        g.setColour(juce::Colour(0xff10191d));
        g.fillRoundedRectangle(area.toFloat(), 8.f);
        g.setColour(juce::Colour(0xff655851));
        g.drawRoundedRectangle(area.toFloat(), 8.f, 1.f);
        area.reduce(14, 12);
        auto line = [&](juce::Rectangle<int> row, const juce::String &left, const juce::String &right,
                        juce::Colour a, juce::Colour b)
        {
            g.setColour(a);
            g.drawText(left, row, juce::Justification::centredLeft);
            g.setColour(b);
            g.drawText(right, row, juce::Justification::centredRight);
        };
        g.setFont(juce::FontOptions(14, juce::Font::bold));
        const juce::String mode = get("mode") > .5f ? "HARD GATE" : "EXPANDER";
        line(area.removeFromTop(21), mode, !enabled ? "BYPASS" : get("listen") > .5f ? "LISTEN" : names[phase],
             quiet, phase == gate::opened ? mint : amber);
        g.setFont(juce::FontOptions(12, juce::Font::bold));
        line(area.removeFromTop(24), get("source") > .5f ? "CHAIN INPUT" : "MODULE INPUT",
             get("response") < .5f ? "LEGACY" : get("tracking") > .5f ? "GUITAR + TRACK" : "GUITAR",quiet,quiet);
        auto bar = [&](const char *name, float db, float width, juce::Colour color)
        {
            auto row=area.removeFromTop(22);
            g.setColour(color);
            g.drawText(name,row.removeFromLeft(29),juce::Justification::centredLeft);
            g.drawText(db <= -110 ? "-inf" : juce::String(db,1),row.removeFromRight(43),juce::Justification::centredRight);
            auto rail=row.withSizeKeepingCentre(row.getWidth(),7).toFloat();
            g.setColour(juce::Colour(0xff334144));
            g.fillRect(rail);
            g.setColour(color);
            g.fillRect(rail.withWidth(rail.getWidth()*std::clamp(width,0.f,1.f)));
        };
        bar("DET",level,1+level/100,mint);
        bar("GR",gr,gr/90,amber);
        line(area.removeFromTop(25),"Open "+juce::String(open,1),"Close "+juce::String(close,1)+" dB",mint,amber);
        auto info=area.removeFromBottom(25);
        auto scale=area.removeFromBottom(20);
        line(scale,"Detector  /  dBFS","GR  /  dB",mint,amber);
        line(info, learning() ? "Mute strings" : ready() ? "Noise "+juce::String(floor,1)+" dB" :
             floor>=-12 ? "Input too loud" : measured ? "No signal" : "Noise learn", learning() ? juce::String(collected)+"/30" :
             ready() ? "Suggested "+juce::String(suggested(get("hysteresis")),0)+" dB" : "Mute strings first", quiet,quiet);
        auto graph = area.reduced(0,4).toFloat();
        g.setColour(juce::Colour(0xff0a1014));
        g.fillRect(graph);
        auto y=[&](float db){ return graph.getY()+graph.getHeight()*std::clamp(-db/100,0.f,1.f); };
        for (int db=-20;db>=-80;db-=20)
        {
            g.setColour(juce::Colour(0xff233236));
            g.drawLine(graph.getX(),y((float)db),graph.getRight(),y((float)db));
        }
        for (float threshold : {open,close})
        {
            g.setColour((threshold==open ? mint : amber).withAlpha(.65f));
            g.drawLine(graph.getX(),y(threshold),graph.getRight(),y(threshold));
        }
        juce::Path det, reduction;
        for (int i=0;i<(int)history.size();++i)
        {
            auto point = history[(write+i)%history.size()];
            float x=graph.getX()+i*graph.getWidth()/(history.size()-1);
            if (i==0) { det.startNewSubPath(x,y(point.level)); reduction.startNewSubPath(x,y(-point.gr)); }
            else { det.lineTo(x,y(point.level)); reduction.lineTo(x,y(-point.gr)); }
        }
        g.setColour(mint);
        g.strokePath(det,juce::PathStrokeType(1.6f));
        g.setColour(amber);
        g.strokePath(reduction,juce::PathStrokeType(1.5f));
    }
};
}
