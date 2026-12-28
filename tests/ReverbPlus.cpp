#include "../Source/Processor.h"
#include <iostream>
#include <chrono>

namespace
{
using namespace ugc;
constexpr auto fx = Kind::reverbPlus;
using Params = std::array<float, plus::parameterCount>;
using Stereo = std::array<std::vector<float>, 2>;
void verify(bool ok, const char *what)
{
    if (!ok)
    {
        std::cerr << "FAIL Reverb+ " << what << std::endl;
        std::exit(1);
    }
}
Params defaults(int mode)
{
    Params p;
    verify(specs(fx).size() == p.size(), "layout");
    for (size_t i = 0; i < p.size(); ++i) p[i] = specs(fx)[i].def;
    p[plus::mode] = (float)mode;
    return p;
}
template<typename Source>
Stereo render(Params p, int frames, Source signal, float wet = 1, bool changeTempo = false)
{
    SlotDSP dsp;
    dsp.prepare(48000);
    dsp.setSmoothing(0);
    dsp.primeCommon(fx, 0, 0, wet, 1-wet, true, false);
    Stereo result;
    for (auto &channel : result) channel.resize(frames);
    juce::AudioBuffer<float> b(2,64), raw(2,64);
    raw.clear();
    for (int offset = 0; offset < frames; offset += 64)
    {
        for (int n = 0; n < 64; ++n)
            for (int c = 0; c < 2; ++c)
                b.setSample(c, n, signal(offset+n));
        const double bpm = changeTempo && offset >= 12032 ? 90 : 120;
        dsp.process(b,raw,fx,p.data(),0,0,wet,true,false,bpm,nullptr);
        for (int c = 0; c < 2; ++c)
            for (int n = 0; n < std::min(64,frames-offset); ++n)
            {
                const float y = b.getSample(c,n);
                verify(std::isfinite(y) && std::abs(y) < 4, "finite bounded output");
                result[c][offset+n] = y;
            }
    }
    return result;
}
double power(const std::vector<float> &v, int a, int b)
{
    double e = 0;
    for (int i = a; i < b; ++i) e += v[i]*v[i];
    return e;
}
double bin(const std::vector<float> &v, int hz)
{
    double x = 0, y = 0;
    for (int i = 48000; i < 96000; ++i)
    {
        double phase = juce::MathConstants<double>::twoPi * hz * i / 48000;
        x += v[i]*std::cos(phase);
        y += v[i]*std::sin(phase);
    }
    return std::hypot(x,y) / 24000;
}
struct Transport : juce::AudioPlayHead
{
    bool playing = true;
    double bpm = 120;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo position;
        position.setBpm(bpm);
        position.setIsPlaying(playing);
        return position;
    }
};
void reverseTransport()
{
    Transport host;
    auto rig = std::make_unique<UGCProcessor>();
    auto &r = *rig;
    const int s = r.add(fx);
    for (int slot = 0; slot < 8; ++slot) r.remove(slot);
    r.factoryModule(s,4);
    r.setValue(commonId(s,"mix"),1);
    r.setValue(id(s,fx,"forward"),0);
    r.setValue(id(s,fx,"reverse_decay"),.3f);
    r.setValue(id(s,fx,"division"),5);
    r.setValue(id(s,fx,"crossfade"),100);
    host.bpm = 60; // Two seconds, maximum lookback.
    r.setPlayHead(&host);
    r.prepareToPlay(48000,64);
    r.setNonRealtime(true);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> b(2,64);
    auto block = [&](bool impulse)
    {
        b.clear();
        if (impulse) b.setSample(0,0,.7f);
        r.processBlock(b,midi);
        auto level = b.getMagnitude(0,64);
        verify(std::isfinite(level), "offline finite");
        return level;
    };
    for (int i = 0; i < 300; ++i) block(i == 150);
    host.playing = false;
    r.reset();
    for (int i = 0; i < 16; ++i) block(false);
    host.playing = true;
    for (int i = 0; i < 3200; ++i)
        verify(block(false) < 1.e-7f, "reset clears both reverse readers");
    const int tailBlocks = (int)std::ceil(r.getTailLengthSeconds()*750);
    verify(tailBlocks >= 3000 && tailBlocks < 4500, "bounded offline tail report");
    // Restart on a clean window. Continue sending silence after the last note.
    r.reset();
    float peak = 0, end = 0;
    for (int i = 0; i < tailBlocks+150; ++i)
    {
        const float level = block(i == 150);
        if (i >= 1500) peak = std::max(peak,level);
        if (i >= tailBlocks) end = std::max(end,level);
    }
    verify(peak > .01f && end < 1.e-5f, "offline reverse tail fits host report");
    std::cout << "Two-second window offline tail " << r.getTailLengthSeconds()
              << " s peak/end " << peak << " / " << end << std::endl;
    r.setPlayHead(nullptr);
    r.releaseResources();
}
void stateAndPerformance()
{
    auto rig = std::make_unique<UGCProcessor>();
    auto &r = *rig;
    const int s = r.add(fx);
    verify(s >= 0 && r.kind(7) == Kind::reverb, "independent pedal");
    auto get = [&](int slot, const char *key) { return r.state.getRawParameterValue(id(slot,fx,key))->load(); };
    for (int i = 0; i < 6; ++i)
    {
        r.factoryModule(s,i);
        verify(get(s,"mode") == i/2, "factory mode");
    }
    verify(get(s,"pitch1") == -12 && get(s,"division") == 8, "inactive bank retained");
    r.setLevelsSeparate(s,true);
    r.setValue(id(s,fx,"dry"), .17f);
    juce::TemporaryFile module(".ugcp");
    verify(r.saveModule(s,module.getFile()), "module save");
    r.resetModule(s);
    verify(r.loadModule(s,module.getFile()) && get(s,"mode") == 2 && get(s,"pitch1") == -12, "module recall");
    const int t = r.duplicate(s);
    verify(t >= 0 && std::abs(get(t,"dry")-.17f) < .001f, "duplicate");
    r.factoryModule(t,2);
    r.placeBefore(t,s);
    const auto order = r.order();
    juce::MemoryBlock data;
    r.getStateInformation(data);
    r.remove(t);
    r.setStateInformation(data.getData(), (int)data.getSize());
    verify(r.kind(t) == fx && r.present(t) && r.order() == order && get(t,"mode") == 1 &&
           get(s,"mode") == 2 && get(s,"pitch1") == -12, "rig order and independent recall");
    for (int i=0;i<8;++i) r.remove(i);
    r.remove(t);
    r.prepareToPlay(48000,64);
    verify(r.getLatencySamples() == 0, "no reported latency");
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> b(2,64);
    auto bench = [&](const char *tag, bool change = false)
    {
        double total = 0, maximum = 0, energy = 0;
        for (int block = -80; block < 1500; ++block)
        {
            if (change && block >= 0 && block % 100 == 0)
                r.setValue(id(s,fx,"mode"),(float)((block/100)%3));
            for (int n=0;n<64;++n)
                for (int c=0;c<2;++c) b.setSample(c,n,.07f*std::sin(.041f*(block*64+n)));
            auto start = std::chrono::steady_clock::now();
            r.processBlock(b,midi);
            double elapsed = std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
            if (block < 0) continue;
            total += elapsed;
            maximum = std::max(maximum,elapsed);
            energy += b.getRMSLevel(0,0,64);
        }
        verify(std::isfinite(energy) && energy > 0, "live chain");
        std::cout << tag << " mean/max us " << total/1500 << " / " << maximum << std::endl;
    };
    r.factoryModule(s,0);
    bench("Cloud");
    r.factoryModule(s,2);
    r.setValue(id(s,fx,"voice2"),1);
    bench("Shimmer x2");
    r.factoryModule(s,4);
    bench("Reverse");
    r.restore(t);
    r.placeBefore(s,t);
    r.factoryModule(s,0);
    bench("Cloud > Shimmer");
    bench("switch > Shimmer",true);
    r.remove(t);
    r.restore(7);
    r.factoryModule(7,7);
    r.placeBefore(7,s);
    r.factoryModule(s,0);
    bench("Plate > Cloud");
    r.factoryModule(7,5);
    r.factoryModule(s,4);
    for (int i : {2,3,4})
    {
        r.restore(i);
        r.setValue(commonId(i,"enabled"),1);
    }
    r.placeBefore(s,2);
    r.placeBefore(7,-1);
    bench("Reverse > Drive > Amp > Cab > Hall");
    r.releaseResources();
}
}
void reverbPlusChecks()
{
    auto impulse = [](int n) { return n == 0 ? .5f : 0.f; };
    auto p = defaults(plus::cloud);
    auto cloud = render(p,96000,impulse);
    verify(power(cloud[0],0,860) == 0 && power(cloud[0],864,14400) > .0001 &&
           power(cloud[1],48000,96000) > 1.e-8, "Cloud pre-delay and tail");
    auto sustained = [](int n){return .2f*std::sin(.027f*n);};
    auto moving = render(p,96000,sustained);
    p[plus::mod] = 0;
    auto still = render(p,96000,sustained);
    double delta = 0;
    for (int i = 48000; i < 96000; ++i)
    {
        double d = moving[0][i] - still[0][i];
        delta += d*d;
    }
    verify(delta > .01 * power(still[0],48000,96000), "Cloud modulation moves a sustained note");
    p[plus::diffusion] = p[plus::tank] = p[plus::mod] = p[plus::width] = 0;
    auto discrete = render(p,48000,impulse);
    verify(discrete[0] == discrete[1] && power(discrete[0],0,2400) < 1.e-10, "Cloud diffusion and mono");
    p = defaults(plus::shimmer);
    p[plus::routing] = 0;
    p[plus::amount] = 1;
    p[plus::pitch2] = -12;
    for (int i : {0,1})
    {
        p[plus::voice1] = 1-i;
        p[plus::voice2] = i;
        auto tone = render(p,96000,[](int n){ return .12f*std::sin(juce::MathConstants<double>::twoPi*n/192.); });
        double desired = bin(tone[0], i ? 125 : 500), direct = bin(tone[0],250);
        std::cout << "Shimmer " << (i ? 125 : 500) << " Hz amplitude " << desired << " residual " << direct << std::endl;
        verify(desired > .0001 && desired > 8*direct, "independent octave shifts");
    }
    p[plus::voice1] = p[plus::feedback] = 1;
    p[plus::routing] = 2;
    p[plus::shimmerDecay] = 20;
    p[plus::pitch1] = 24;
    auto extreme = render(p,480000,[](int n){ return n<48000 ? .15f*(std::sin(.035f*n)+std::sin(.047f*n)+std::sin(.051f*n)) : 0.f; });
    verify(power(extreme[0],432000,480000) < .001*power(extreme[0],0,48000), "high feedback fades");
    p[plus::voice1] = p[plus::voice2] = 0;
    auto off = render(p,24000,impulse);
    p[plus::voice1] = 1;
    p[plus::amount] = 0;
    verify(off == render(p,24000,impulse), "disabled pitch path");
    p = defaults(plus::reverse);
    p[plus::forward] = p[plus::attack] = p[plus::release] = 0;
    auto pulses = [](int n){ return n == 3600 ? .5f : n == 14300 ? .8f : 0.f; };
    auto rev = render(p,66000,pulses);
    p[plus::sync] = 1;
    verify(rev == render(p,66000,pulses), "quarter sync equals free 500 ms");
    auto &l = rev[0];
    verify(power(l,0,24000) == 0 && power(l,33699,33723) > .02 && power(l,44399,44423) > .01, "reversed pulse order");
    auto changed = render(p,66000,pulses,1,true);
    verify(std::equal(l.begin(),l.begin()+48000,changed[0].begin()) && changed != rev, "tempo latched at boundary");
    auto edge = p;
    edge[plus::reverseDecay] = .1f;
    auto boundary = render(edge,50000,[](int n){return n == 23880 ? 1.f : 0.f;});
    verify(power(boundary[0],24119,24143) > .0001 && power(boundary[0],48119,48143) < 1.e-8,
           "overlap continues previous reader without a spurious second transient");
    auto mix = render(p,128,impulse,.5f);
    verify(std::abs(mix[0][0]-.25f)<.00001, "dry instant");
    auto first = std::find_if(l.begin(),l.end(),[](float x){return std::abs(x)>1.e-7f;});
    std::cout << "Reverse first wet sample " << first-l.begin() << " dry 0" << std::endl;
    reverseTransport();
    stateAndPerformance();
    std::cout << "Reverb+ checks passed" << std::endl;
}
