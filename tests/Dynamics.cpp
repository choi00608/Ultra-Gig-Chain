#include "../Source/Processor.h"
#include <chrono>
#include <iostream>

namespace
{
using namespace ugc;
using Params = std::array<float, comp::count>;
constexpr Kind compressor = Kind::compressor;

void expect(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "Dynamics check failed: " << message << std::endl;
        std::exit(1);
    }
}

void bypass(Kind k)
{
    auto processor = std::make_unique<UGCProcessor>();
    auto &rig = *processor;
    const bool isGate = k == Kind::gate;
    const int s = isGate ? 0 : 1;
    for (int i=0; i<slots; ++i)
        if (i != s && rig.present(i)) rig.remove(i);
    rig.setValue("output",0);
    rig.prepareToPlay(48000,64);
    expect(rig.getLatencySamples() == 0, "no extra dynamics latency");
    juce::AudioBuffer<float> b(2,64);
    juce::MidiBuffer midi;
    auto feed = [&](int blocks, float level, bool on)
    {
        rig.setValue(commonId(s,"enabled"),on);
        double x=0, y=0;
        for (int i=0; i<blocks; ++i)
        {
            for (int j=0; j<64; ++j)
            {
                float v = level*std::sin((i*64+j)*220*juce::MathConstants<double>::twoPi/48000);
                x += v*v;
                for (int c=0; c<2; ++c) b.setSample(c,j,v);
            }
            rig.processBlock(b,midi);
            for (int j=0;j<64;++j) y += b.getSample(0,j)*b.getSample(0,j);
        }
        return x>0 ? 10*std::log10(y/x) : 0.;
    };
    for (int blocks : {750,15})
    {
        double response[2]{};
        for (int loud=0;loud<=1;++loud)
        {
            feed(375,loud ? .4f : 0.f,true);
            feed(blocks,0,false);
            expect(rig.moduleReduction[s] == 0 && rig.reductionPeak[s] == 0, "bypass clears GR and peak");
            response[loud] = feed(75,isGate ? .00025f : .02f,true);
            if (isGate) expect(rig.moduleReduction[s]>50,"resumed gate closes on low input");
        }
        std::cout << name(k) << " after " << blocks*64 << " bypass samples, quiet/loud history, first 100 ms "
                  << response[0] << " / " << response[1] << " dB" << std::endl;
        expect(std::abs(response[0]-response[1]) < .001,"re-enable independent of pre-bypass level");
        expect(isGate ? response[1]<-10 : std::abs(response[1])<.01, "no stale attenuation or open gate");
    }
    feed(100,isGate ? 0.f : .4f,true);
    rig.processBlockBypassed(b,midi);
    expect(rig.moduleReduction[s] == 0 && rig.reductionPeak[s] == 0, "host bypass clears GR");
    rig.releaseResources();
}

struct Result
{
    float gr=0, peak=0, end=0;
    double delta[3]{}, energy=0, fingerprint=0;
};

Result measure(const Params &p, float mix=1, bool decaying=true, double rate=48000)
{
    SlotDSP dsp;
    dsp.prepare(rate);
    dsp.primeCommon(compressor,0,0,mix,1-mix,true,false);
    dsp.setSmoothing(0);
    Result result;
    juce::AudioBuffer<float> b(2,64),raw(2,64);
    double before[3]{}, after[3]{};
    for (int i=0; i<750; ++i)
    {
        for (int j=0; j<64; ++j)
        {
            const int n = i*64+j;
            const float amplitude = !decaying ? .4f : n<24000 ? .15f+.45f*std::exp(-n/672.f) : .007f;
            const float x = amplitude * std::sin(220*n*juce::MathConstants<double>::twoPi/rate);
            for (int c=0; c<2; ++c) b.setSample(c,j,x);
        }
        raw.makeCopyOf(b);
        dsp.process(b,raw,compressor,p.data(),0,0,mix,true,false,120,nullptr);
        for (int j=0;j<64;++j)
        {
            const int n=i*64+j;
            int window = n<480 ? 0 : n>=4800 && n<9600 ? 1 : n>=38400 ? 2 : -1;
            const float x=raw.getSample(0,j), y=b.getSample(0,j);
            expect(std::isfinite(y) && std::abs(y)<20,"bounded finite response");
            result.energy += y*y;
            result.fingerprint += y*std::sin(.0576*n);
            if (window>=0)
            {
                before[window] += x*x;
                after[window] += y*y;
            }
        }
        if (i==374) result.gr=dsp.gainReduction();
        if (i==380) result.peak=dsp.reductionPeak();
    }
    for (int i=0;i<3;++i) result.delta[i]=10*std::log10(after[i]/before[i]);
    result.end = dsp.gainReduction();
    return result;
}

void presetChecks()
{
    auto processor=std::make_unique<UGCProcessor>();
    auto &r=*processor;
    const auto &list=specs(compressor);
    auto values=[&](int slot)
    {
        Params p{};
        for (size_t i=0;i<p.size();++i)
            p[i]=r.state.getRawParameterValue(id(slot,compressor,list[i].key))->load();
        return p;
    };
    // Normalised host values are round-tripped through skewed float ranges.
    auto same = [&](const Params &a, const Params &b)
    {
        for (size_t i=0; i<list.size(); ++i)
        {
            float tolerance = list[i].step ? 0 : 2.e-6f * std::max(1.f,std::abs(a[i]));
            if (!std::isfinite(b[i]) || std::abs(a[i]-b[i]) > tolerance)
            {
                std::cerr << list[i].key << " " << a[i] << " versus " << b[i] << std::endl;
                return false;
            }
        }
        return true;
    };
    std::vector<double> fingerprints;
    juce::TemporaryFile file(".ugcp");
    for (int i=0;i<(int)std::size(comp::presets);++i)
    {
        r.factoryModule(1,3+i);
        auto p=values(1);
        const float mix=r.state.getRawParameterValue(commonId(1,"mix"))->load();
        auto result=measure(p,mix);
        expect(result.energy>.1,"compressor preset audible");
        if (i == 4)
            expect(result.delta[0] > result.delta[1] && result.delta[0] > -2,
                   "Open Pick retains the initial transient relative to the body");
        if (i == 7)
            expect(result.delta[0] < result.delta[1] - 1 && p[comp::recovery] == 1,
                   "Smooth Level controls the initial peak with dual recovery");
        for (double other : fingerprints)
            expect(std::abs(other-result.fingerprint)>.001,"different preset outputs");
        fingerprints.push_back(result.fingerprint);
        std::cout << comp::presets[i] << " pick/body dB " << result.delta[0] << " / " << result.delta[1] << std::endl;
        expect(r.saveModule(1,file.getFile()),"save compressor");
        r.resetModule(1);
        expect(r.loadModule(1,file.getFile()) && same(p,values(1)),"module recall");
    }
    auto current=values(1);
    const int copy=r.duplicate(1);
    expect(copy>=0 && same(current,values(copy)),"duplicate compressor");
    juce::MemoryBlock saved;
    r.getStateInformation(saved);
    r.resetModule(1);
    r.setStateInformation(saved.getData(),(int)saved.getSize());
    expect(same(current,values(1)),"rig recall");
    auto old=juce::ValueTree::readFromData(saved.getData(),saved.getSize());
    for (const auto &sp : list)
        if (sp.version==19)
            old.removeChild(old.getChildWithProperty("id",id(1,compressor,sp.key)),nullptr);
    juce::MemoryBlock legacy;
    {
        juce::MemoryOutputStream out(legacy,false);
        old.writeToStream(out);
    }
    r.setStateInformation(legacy.getData(),(int)legacy.getSize());
    auto restored=values(1);
    expect(restored[comp::compensation]==0 && restored[comp::colour]==0 && restored[comp::topology]==0 &&
           restored[comp::autoMakeup]==1 && restored[comp::threshold]==current[comp::threshold],
           "pre-0.19 rigs retain legacy makeup and neutral new controls");
}

void benchmark(Params p)
{
    SlotDSP dsp;
    dsp.prepare(48000);
    dsp.primeCommon(compressor,0,0,1,0,true,false);
    juce::AudioBuffer<float> b(2,64),raw(2,64);
    double total=0, maximum=0;
    for (int block=-80;block<2000;++block)
    {
        for (int n=0;n<64;++n)
            for (int c=0;c<2;++c)
                b.setSample(c,n,.16f*std::sin(.031f*(64*block+n)));
        raw.makeCopyOf(b);
        const auto start=std::chrono::steady_clock::now();
        dsp.process(b,raw,compressor,p.data(),0,0,1,true,false,120,nullptr);
        const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
        if (block>=0)
        {
            total+=us;
            maximum=std::max(maximum,us);
        }
    }
    std::cout << "Compressor " << (p[comp::colour] ? "extended" : "default")
              << " mean/max us " << total/2000 << " / " << maximum << std::endl;
}
}

void dynamicsChecks()
{
    juce::ScopedNoDenormals guard;
    bypass(compressor);
    bypass(Kind::gate);
    const auto &list=specs(compressor);
    expect(list.size()==comp::count,"compressor parameter count");
    Params base{};
    for (size_t i=0;i<list.size();++i) base[i]=list[i].def;
    auto p=base;
    auto regular=measure(p,1,false);
    expect(std::abs(regular.delta[2]+regular.end)<.1 && regular.peak>=regular.gr-.1f,"GR matches wet attenuation");
    auto parallel=measure(p,.5f,false);
    expect(parallel.end==regular.end && parallel.delta[2]>regular.delta[2]+3,"parallel GR remains wet-only");
    p[comp::autoMakeup]=1;
    auto tracked=measure(p,1,false);
    expect(tracked.delta[2]>regular.delta[2]+3 && tracked.delta[2]<0,"bounded measured makeup");
    p[comp::range]=0;
    auto zero=measure(p,1,false);
    expect(std::abs(zero.delta[2])<.001,"no automatic boost for zero reduction");
    p[comp::compensation]=0;
    auto legacy=measure(p,1,false);
    expect(std::abs(legacy.delta[2]-9)<.01,"legacy makeup");
    std::cout << "Wet gain / GR " << regular.delta[2] << " / " << regular.end << " dB, tracked "
              << tracked.delta[2] << " dB, zero range tracked/legacy " << zero.delta[2] << " / " << legacy.delta[2] << std::endl;
    p=base;
    p[comp::attack]=1;
    auto fast=measure(p);
    p[comp::preserve]=1;
    auto pick=measure(p);
    expect(pick.delta[0]>fast.delta[0]+1,"preserve first pick");
    p[comp::sustain]=8;
    auto sustain=measure(p);
    expect(sustain.delta[1]>pick.delta[1]+.5,"sustain extends body");
    std::cout << "Pick before/after " << fast.delta[0] << " / " << pick.delta[0] << " dB, body before/after "
              << pick.delta[1] << " / " << sustain.delta[1] << std::endl;
    p=base;
    p[comp::release]=40;
    auto single=measure(p);
    p[comp::recovery]=1;
    expect(measure(p).end>single.end+.15f,"dual recovery remembers held notes");
    p=base;
    p[comp::knee]=0;
    for (int feedback : {0,1})
    {
        p[comp::topology]=(float)feedback;
        expect(std::abs(comp::staticReduction(-12,p.data())-9)<.002,"steady ratio and graph");
    }
    expect(std::abs(measure(p,1,false).end-regular.end)>.05,"feedback changes detector");
    p[comp::recovery]=p[comp::colour]=p[comp::autoMakeup]=p[comp::adaptive]=1;
    p[comp::preserve]=.6f;
    p[comp::sustain]=4;
    p[comp::harmonics]=.4f;
    p[comp::tone]=3;
    p[comp::headroom]=-12;
    benchmark(base);
    benchmark(p);
    for (float sign : {-1.f,1.f})
    {
        p[comp::ratio]=30;
        p[comp::attack]=.1f;
        p[comp::release]=5;
        p[comp::harmonics]=p[comp::contour]=sign;
        p[comp::headroom]=-24;
        for (double rate : {44100.,48000.,96000.})
            for (int curve=0;curve<3;++curve)
            {
                p[comp::attackCurve]=p[comp::releaseCurve]=(float)curve;
                measure(p,1,true,rate);
            }
    }
    presetChecks();
    std::cout << "Dynamics checks passed" << std::endl;
}

// Optional dry guitar renders. The normal test suite requires no local audio files.
void compressorDI(const juce::File &root)
{
    using namespace ugc;
    juce::ScopedNoDenormals noDenormals;
    auto files = root.getChildFile("Test Audio/DI").findChildFiles(juce::File::findFiles, false, "*.wav");
    files.sort();
    const auto output = root.getChildFile("build/compressor-di");
    expect(!files.isEmpty() && output.createDirectory().wasOk(), "DI corpus and output folder");
    auto processor = std::make_unique<UGCProcessor>();
    juce::WavAudioFormat wav;
    constexpr int block = 64, rate = 48000;
    for (const auto &file : files)
    {
        auto stream = file.createInputStream();
        expect(stream != nullptr, "open DI");
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(stream.release(), true));
        expect(reader && reader->sampleRate == rate && reader->numChannels <= 2 &&
               reader->lengthInSamples > 0 && reader->lengthInSamples < INT_MAX, "48 kHz DI source");
        const int size = (int)reader->lengthInSamples;
        juce::AudioBuffer<float> input(2, size);
        expect(reader->read(&input, 0, size, 0, true, true), "decode DI");
        if (reader->numChannels == 2)
            expect(std::equal(input.getReadPointer(0), input.getReadPointer(0)+size, input.getReadPointer(1)),
                   "mono or dual mono");
        for (int index : {4, 7})
        {
            processor->factoryModule(1, index + 3);
            Params p{};
            int i = 0;
            for (const auto &spec : specs(compressor))
                p[i++] = processor->state.getRawParameterValue(id(1,compressor,spec.key))->load();
            const float mix = processor->state.getRawParameterValue(commonId(1,"mix"))->load();
            auto dsp = std::make_unique<SlotDSP>();
            dsp->prepare(rate);
            dsp->primeCommon(compressor, 0, 0, mix, 1-mix, true, false);
            juce::AudioBuffer<float> audio(2, block), raw(2, block);
            std::vector<float> result(size);
            for (int pos = 0; pos < size; pos += block)
            {
                const int n = std::min(block, size-pos);
                if (n != block)
                {
                    audio.setSize(2,n);
                    raw.setSize(2,n);
                }
                for (int ch : {0,1})
                {
                    audio.copyFrom(ch,0,input,0,pos,n);
                    raw.copyFrom(ch,0,input,0,pos,n);
                }
                dsp->process(audio,raw,compressor,p.data(),0,0,mix,true,false,96,nullptr);
                std::copy_n(audio.getReadPointer(0), n, result.data()+pos);
            }
            expect(std::all_of(result.begin(),result.end(),[](float v){return std::isfinite(v);}),"finite compressor DI");
            const auto name = file.getFileNameWithoutExtension() + "-" + juce::String(index) + ".f32";
            expect(output.getChildFile(name).replaceWithData(result.data(),result.size()*sizeof(float)), "DI render");
            std::cout << name << " " << comp::presets[index] << " mix " << mix << std::endl;
        }
    }
}
