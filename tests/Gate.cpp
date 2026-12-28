#include "../Source/GateMonitor.h"
#include <iostream>
#include <chrono>

namespace
{
using namespace ugc;
void check(bool condition, const char *why)
{
    if (!condition)
    {
        std::cerr << "Gate check failed: " << why << std::endl;
        std::exit(1);
    }
}
void setUpMetalRig(UGCProcessor &p, bool enabled)
{
    for(int s=0;s<slots;++s)
        if (s!=0 && s!=2 && s!=3 && s!=4 && p.present(s)) p.remove(s);
    p.factoryModule(2,4);
    p.factoryModule(3,15);
    p.factoryModule(4,8);
    p.factoryModule(0,8); // Tight Metal
    p.placeBefore(0,-1);
    p.setValue(commonId(2,"enabled"),1);
    p.setValue(commonId(0,"enabled"),enabled);
    p.setValue(id(0,Kind::gate,"source"),1);
    p.prepareToPlay(48000,64);
}
struct Probe
{
    SlotDSP dsp;
    juce::AudioBuffer<float> signal{2,48}, raw{2,48};
    std::array<float,gate::count> p{};
    int n=0;
    Probe(bool guitar=true)
    {
        dsp.prepare(48000);
        dsp.primeCommon(Kind::gate,0,0,1,0,true,false);
        dsp.setSmoothing(0);
        int i=0;
        for (auto &spec:specs(Kind::gate)) p[i++]=spec.def;
        p[gate::threshold]=-40;
        p[gate::attack]=1;
        p[gate::release]=60;
        p[gate::hold]=10;
        p[gate::rms]=1;
        p[gate::hysteresis]=5;
        p[gate::mode]=1;
        p[gate::rmsWindow]=1;
        p[gate::response]=guitar;
    }
    float feed(int ms,float db,float hz=1000,bool enabled=true)
    {
        const float a=1.41421356f*std::pow(10.f,db/20);
        while(ms-- > 0)
        {
            for(int j=0;j<48;++j,++n)
            {
                float x=a*std::sin(n*juce::MathConstants<double>::twoPi*hz/48000.);
                for(int c=0;c<2;++c)
                {
                    signal.setSample(c,j,x);
                    raw.setSample(c,j,.1f*x);
                }
            }
            dsp.process(signal,raw,Kind::gate,p.data(),0,0,1,enabled,false,120,nullptr);
            check(std::isfinite(signal.getMagnitude(0,48)) && signal.getMagnitude(0,48)<4,"finite gate output");
        }
        return dsp.gainReduction();
    }
};
float scenario(int test,bool guitar,float amount)
{
    Probe x(guitar);
    if (test==0) x.p[gate::sensitivity]=amount;
    if (test==1) x.p[gate::sustain]=amount;
    if (test==2) x.p[gate::adaptive]=amount;
    if (test==3) { x.p[gate::hold]=30; x.p[gate::sustain]=0; x.p[gate::sensitivity]=0; }
    x.feed(600,-72);
    if (test==0) return x.feed(10,-44);
    if (test==1)
    {
        for(int ms=0;ms<=640;ms++) x.feed(1,-18-.05f*ms);
        return x.dsp.gainReduction();
    }
    if (test==2)
    {
        x.feed(250,-18);
        return x.feed(100,-68);
    }
    x.feed(200,-24);
    x.feed(20,-59);
    x.feed(22,-42);
    auto result=x.feed(23,-59);
    if (guitar)
    {
        check(x.dsp.gateReading().phase==gate::holding,"fresh hold after signal returns into hysteresis");
        check(x.feed(25,-59)>0,"continuous drop closes after hold");
    }
    return result;
}
}
void gateChecks()
{
    using namespace ugc;
    check(specs(Kind::gate).size()==gate::count,"parameter order");
    {
        UGCProcessor::GateMeter meter;
        ugc::ui::GateMonitor view;
        view.start();
        for (int i=0;i<30;++i)
        {
            meter.publish({i<3 ? -21.f : -65.f,-55,-59,gate::closed});
            view.update(meter,45);
            view.update(meter,45);
            if (i<29) check(!view.ready(),"no learning on a stalled audio callback");
        }
        check(view.ready() && view.suggested(4)==-55,"noise estimate ignores three outliers");
        meter.publish({});
        view.update(meter,0);
        check(!view.ready(),"bypass cancels learned value");
        view.start();
        for (int i=0;i<30;++i)
        {
            meter.publish({-120,-55,-59,gate::closed});
            view.update(meter,60);
        }
        check(!view.ready() && !view.learning(),"no threshold learned from digital silence");
        Probe x;
        check(x.feed(1,-70)>59,"closed at transport start");
    }
    const float baseline[]{59.6725f,12.9458f,12.0689f,1.1628f};
    for(int test=0;test<4;++test)
    {
        float old=scenario(test,false,0), off=scenario(test,true,0), strong=scenario(test,true,1);
        std::cout<<"Gate "<<test<<" legacy / guitar 0 / 100% GR "<<old<<" / "<<off<<" / "<<strong<<std::endl;
        check(std::abs(old-baseline[test])<.025f,"0.20 reference");
        if(test==0) check(strong<1 && off>50,"weak pick");
        if(test==1) check(strong<off-3,"tail preserved");
        if(test==2) check(strong>off+12,"muted rest");
        if(test==3) check(strong<.001f,"uninterrupted hold");
    }
    {
        Probe x;
        x.p[gate::tracking]=1;
        x.feed(1800,-47);
        auto r=x.dsp.gateReading();
        check(r.openDb > -38 && r.openDb <= -34 && r.phase == gate::closed,"bounded floor tracking");
        x.feed(400,-15);
        check(std::abs(x.dsp.gateReading().openDb-r.openDb)<.05,"no tracking while playing");
        x.feed(50,-15,1000,false);
        check(x.dsp.gateReading().phase==gate::idle,"bypass clears gate meter");
        x.feed(60,-70);
        check(x.dsp.gateReading().openDb==-40,"no stale noise correction");
    }
    {
        Probe x;
        x.p[gate::sensitivity]=0;
        x.p[gate::focusHz]=1000;
        x.p[gate::emphasis]=9;
        check(x.feed(500,-45)<.05f,"detector focus opens gate");
        check(std::abs(x.signal.getMagnitude(0,48)-.0079527f)<.0001f,"focus does not colour audio");
        x.p[gate::source]=1;
        check(x.feed(600,-45)>50,"chain detector independent from processed signal");
        x.p[gate::source]=0;
        x.p[gate::hp]=250;
        check(x.feed(300,-30,60)>50,"detector filters reject low hum");
    }
    {
        auto proc=std::make_unique<UGCProcessor>();
        auto &p=*proc;
        auto read=[&](int s,const char *key){return p.state.getRawParameterValue(id(s,Kind::gate,key))->load();};
        p.setValue(id(0,Kind::gate,"source"),1);
        juce::TemporaryFile file(".ugcp");
        for(int i=0;i<(int)std::size(gate::presets);++i)
        {
            p.factoryModule(0,i+3);
            check(read(0,"source")==1 && read(0,"response")==1 && read(0,"mode")==float(i>=5),"preset routing");
            const float db=read(0,"threshold");
            check(p.saveModule(0,file.getFile()),"save gate");
            p.resetModule(0);
            check(p.loadModule(0,file.getFile()) && std::abs(read(0,"threshold")-db)<.001f,"restore gate");
            Probe x;
            int j=0;
            for(auto &spec:specs(Kind::gate)) x.p[j++]=read(0,spec.key.toRawUTF8());
            x.p[gate::source]=0;
            x.feed(500,-80);
            check(x.feed(150,-19,220)<.05f,"preset passes notes");
            const float rest=x.feed(1200,-80,220);
            std::cout<<gate::presets[i]<<" rest GR "<<rest<<std::endl;
            check(rest>10,"preset rejects noise");
            // Exercise the three DI-tuned presets even when the local takes are absent.
            if (i == 0 || i == 2)
            {
                check(x.feed(6,-55,800) < .4f, "clean and blues recover a soft pick");
                if (i == 2)
                {
                    x.feed(250,-30,800);
                    for (int ms=0; ms<4800; ++ms)
                        x.feed(1,-30.f-.008f*ms,800);
                    check(x.dsp.gainReduction() < .3f, "Blues Sustain lets a slow decay reach -68 dB");
                    check(x.feed(1200,-88,800) > 20.f, "Blues Sustain closes after the tail");
                }
            }
            if (i == 5)
            {
                check(x.feed(5,-46,220) < .4f, "Tight Metal admits a light muted pick");
                check(x.feed(130,-86,220) > 65.f, "Tight Metal still closes in a short rest");
            }
        }
        const int copy=p.duplicate(0);
        check(copy>=0 && read(copy,"response")==1 && read(copy,"mode")==1,"gate duplicate");
        juce::MemoryBlock data;
        p.getStateInformation(data);
        auto tree=juce::ValueTree::readFromData(data.getData(),data.getSize());
        for(const auto &spec:specs(Kind::gate))
            if(spec.version==21) tree.removeChild(tree.getChildWithProperty("id",id(0,Kind::gate,spec.key)),nullptr);
        juce::MemoryOutputStream stream;
        tree.writeToStream(stream);
        p.setStateInformation(stream.getData(),(int)stream.getDataSize());
        check(read(0,"response")==0 && read(copy,"response")==1,"legacy and new rig");
        juce::ValueTree old("UGC_MODULE");
        old.setProperty("kind",(int)Kind::gate,nullptr);
        old.setProperty("threshold",-52,nullptr);
        juce::MemoryOutputStream m;
        old.writeToStream(m);
        check(file.getFile().replaceWithData(m.getData(),m.getDataSize()) && p.loadModule(copy,file.getFile()) &&
              read(copy,"response")==0 && std::abs(read(copy,"threshold")+52)<.001,"legacy module");
    }
    // Real chain routing: compare the same noisy source through a high-gain
    // amp and cabinet with the downstream gate bypassed and keyed from dry DI.
    {
        double energy[2][2]{};
        for(int on=0;on<2;++on)
        {
            auto proc=std::make_unique<UGCProcessor>();
            auto &p=*proc;
            setUpMetalRig(p,on != 0);
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> b(2,64);
            for(int i=0;i<1200;++i)
            {
                for(int j=0;j<64;++j)
                {
                    const double t=(64*i+j)*juce::MathConstants<double>::twoPi/48000;
                    float x=(float)(.0005*std::sin(t*60)+.00024*std::sin(t*1733));
                    if (i>=300 && i<600)
                        x+=(float)(.085*std::sin(t*110)+.016*std::sin(t*330));
                    b.setSample(0,j,x); b.setSample(1,j,x);
                }
                p.processBlock(b,midi);
                if ((i>=380 && i<580) || i>=1000)
                {
                    const double rms=b.getRMSLevel(0,0,64);
                    energy[on][i>=1000]+=rms*rms;
                }
            }
            p.releaseResources();
        }
        double note=10*std::log10(energy[1][0]/energy[0][0]);
        double rest=10*std::log10(energy[1][1]/energy[0][1]);
        std::cout<<"Tight Metal dry-key high gain note / rest dB "<<note<<" / "<<rest<<std::endl;
        check(std::abs(note)<.1 && rest<-50,"gate after distortion follows clean input");
    }
    for (int legacy=0;legacy<2;++legacy)
    {
        Probe x(legacy==0);
        x.p[gate::tracking]=1;
        x.p[gate::emphasis]=3;
        for(double rate : {44100.,48000.,96000.})
        {
            x.dsp.prepare(rate);
            x.dsp.primeCommon(Kind::gate,0,0,1,0,true,false);
            juce::AudioBuffer<float> audio(2,64);
            double total=0, peak=0;
            for(int block=0;block<2100;++block)
            {
                for(int j=0;j<64;++j)
                {
                    auto s = .02f*std::sin((float)((block*64+j)*2*juce::MathConstants<double>::pi*220/rate));
                    audio.setSample(0,j,(block%250<150 ? s : .01f*s));
                    audio.setSample(1,j,.005f*s);
                }
                auto start=std::chrono::steady_clock::now();
                x.dsp.process(audio,audio,Kind::gate,x.p.data(),0,0,1,true,false,120,nullptr);
                auto elapsed=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
                if (block>=100) {total+=elapsed; peak=std::max(peak,elapsed);}
                check(std::isfinite(audio.getMagnitude(0,64)) && audio.getMagnitude(0,64)<.1,"sample rates");
            }
            if (rate==48000) std::cout<<"Gate "<<(legacy?"Legacy":"Guitar")<<" mean/max us "<<total/2000<<" / "<<peak<<std::endl;
        }
    }
    std::cout<<"Gate checks passed"<<std::endl;
}

// Opt-in local corpus test. Keep recordings and float intermediates out of the bundles.
void gateDI(const juce::File &root)
{
    using namespace ugc;
    juce::ScopedNoDenormals noDenormals;
    auto files = root.getChildFile("Test Audio/DI").findChildFiles(juce::File::findFiles, false, "*.wav");
    files.sort();
    check(!files.isEmpty(), "DI recordings present");
    const auto out = root.getChildFile("build/gate-di");
    check(out.createDirectory().wasOk(), "render folder");
    auto processor = std::make_unique<UGCProcessor>();
    juce::WavAudioFormat wav;
    constexpr int rate = 48000, block = 64;
    for (auto &file : files)
    {
        auto stream = file.createInputStream();
        check(stream != nullptr, "read DI file");
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(stream.release(), true));
        check(reader && reader->sampleRate == rate && reader->numChannels <= 2 &&
              reader->lengthInSamples >= rate * 10 && reader->lengthInSamples < INT_MAX, "48 kHz DI format");
        const int size = (int)reader->lengthInSamples;
        juce::AudioBuffer<float> input(2, size);
        check(reader->read(&input, 0, size, 0, true, true), "read samples");
        if (reader->numChannels == 2)
            check(std::equal(input.getReadPointer(0), input.getReadPointer(0)+size, input.getReadPointer(1)),
                  "mono or identical channels");
        for (int preset : {0, 2, 5})
        {
            processor->factoryModule(0, 3 + preset);
            std::array<float,gate::count> params{};
            int index = 0;
            for (const auto &spec : specs(Kind::gate))
                params[index++] = processor->state.getRawParameterValue(id(0,Kind::gate,spec.key))->load();
            auto dsp = std::make_unique<SlotDSP>();
            dsp->prepare(rate);
            dsp->primeCommon(Kind::gate, 0, 0, 1, 0, true, false);
            dsp->setSmoothing(0);
            UGCProcessor::GateMeter meter;
            ui::GateMonitor noise[2];
            int frame = 0;
            juce::AudioBuffer<float> signal(2,block), raw(2,block);
            std::vector<float> result(size);
            for (int pos = 0; pos < size; pos += block)
            {
                const int n = std::min(block, size-pos);
                if (n < block)
                {
                    signal.setSize(2,n);
                    raw.setSize(2,n);
                }
                for (int ch : {0,1})
                {
                    signal.copyFrom(ch,0,input,0,pos,n);
                    raw.copyFrom(ch,0,input,0,pos,n);
                }
                dsp->process(signal,raw,Kind::gate,params.data(),0,0,1,true,false,96,nullptr);
                std::copy_n(signal.getReadPointer(0),n,result.data()+pos);
                // Simulate editor updates at 20 Hz. Two independent 1.5 s estimates.
                if (pos+n >= (frame+1)*(rate/20))
                {
                    meter.publish(dsp->gateReading());
                    for (int j : {0,1})
                    {
                        if (frame == (j ? 7 : 1)*20) noise[j].start();
                        if (noise[j].learning()) noise[j].update(meter,dsp->gainReduction());
                    }
                    ++frame;
                }
            }
            check(std::all_of(result.begin(),result.end(),[](float v){return std::isfinite(v);}),"finite DI render");
            const auto stem = file.getFileNameWithoutExtension() + "-" + juce::String(preset);
            check(out.getChildFile(stem+".f32").replaceWithData(result.data(),result.size()*sizeof(float)), "render file");
            std::cout << stem << "," << params[gate::threshold];
            for (const auto &learn : noise)
                std::cout << "," << learn.floor << "," << (learn.ready() ? learn.suggested(params[gate::hysteresis]) : 0);
            std::cout << std::endl;
        }
        // Also drive the production high-gain chain, keying the final gate from
        // the original DI. Retain the 38–54 s interval, including lead-in.
        if (size < 54*rate) continue;
        for (int enabled : {0,1})
        {
            auto rig = std::make_unique<UGCProcessor>();
            setUpMetalRig(*rig, enabled != 0);
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> audio(2,block);
            std::vector<float> chain(16*rate);
            for (int pos=0; pos<(int)chain.size(); pos+=block)
            {
                for (int ch : {0,1})
                    audio.copyFrom(ch,0,input,0,38*rate+pos,block);
                rig->processBlock(audio,midi);
                std::copy_n(audio.getReadPointer(0),block,chain.data()+pos);
            }
            rig->releaseResources();
            check(std::all_of(chain.begin(),chain.end(),[](float v){return std::isfinite(v);}), "finite rig render");
            auto name = file.getFileNameWithoutExtension() + (enabled ? "-rig.f32" : "-bypass.f32");
            check(out.getChildFile(name).replaceWithData(chain.data(),chain.size()*sizeof(float)), "rig file");
        }
    }
}
