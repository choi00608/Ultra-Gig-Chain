#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace
{
void check(bool ok, const char *what)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << what << '\n';
        std::exit(1);
    }
}
void call(OSStatus status, const char *what)
{
    if (status != noErr)
        std::cerr << "OSStatus " << status << " ";
    check(status == noErr, what);
}
struct Source
{
    bool impulse = false, fault = false;
    double rate = 48000;
    static OSStatus render(void *user, AudioUnitRenderActionFlags *, const AudioTimeStamp *time, UInt32,
                           UInt32 frames, AudioBufferList *buffers)
    {
        auto &source = *static_cast<Source *>(user);
        for (UInt32 c = 0; c < buffers->mNumberBuffers; ++c)
        {
            auto *out = static_cast<float *>(buffers->mBuffers[c].mData);
            for (UInt32 j = 0; j < frames; ++j)
                out[j] = source.impulse
                             ? (j == 0 ? .25f : 0.f)
                             : .1f * (float)std::sin((time->mSampleTime + j) * 691.1503838 / source.rate);
            if (source.fault && frames > 7)
                out[7] = std::numeric_limits<float>::max();
        }
        return noErr;
    }
};
} // namespace
int main()
{
    const AudioComponentDescription description{kAudioUnitType_Effect, 'Ugc1', 'Ugch', 0, 0};
    auto component = AudioComponentFindNext(nullptr, &description);
    check(component != nullptr, "installed Ultra Gig Chain AU found");
    UInt32 version = 0;
    call(AudioComponentGetVersion(component, &version), "component version");
    std::cout << "AU version 0x" << std::hex << version << std::dec << '\n';
    for (double rate : {44100., 48000., 96000.})
        for (auto channels : {std::pair<UInt32, UInt32>{1, 1}, {1, 2}, {2, 2}})
        {
            AudioUnit unit = nullptr;
            call(AudioComponentInstanceNew(component, &unit), "instantiate AU");
            auto format = [rate](UInt32 count)
            {
                return AudioStreamBasicDescription{rate,
                                                   kAudioFormatLinearPCM,
                                                   kAudioFormatFlagsNativeFloatPacked |
                                                       kAudioFormatFlagIsNonInterleaved,
                                                   sizeof(float),
                                                   1,
                                                   sizeof(float),
                                                   count,
                                                   32,
                                                   0};
            };
            auto input = format(channels.first), output = format(channels.second);
            call(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &input,
                                      sizeof(input)),
                 "input format");
            call(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0,
                                      &output, sizeof(output)),
                 "output format");
            UInt32 maximum = 1024;
            call(AudioUnitSetProperty(unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global,
                                      0, &maximum, sizeof(maximum)),
                 "maximum slice");
            Source source;
            source.rate = rate;
            AURenderCallbackStruct callback{Source::render, &source};
            call(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0,
                                      &callback, sizeof(callback)),
                 "input callback");
            call(AudioUnitInitialize(unit), "initialize AU");
            struct StereoList
            {
                UInt32 count;
                AudioBuffer buffers[2];
            } list{};
            std::array<std::array<float, 1024>, 2> samples{};
            list.count = channels.second;
            AudioTimeStamp time{};
            time.mFlags = kAudioTimeStampSampleTimeValid;
            auto render = [&](UInt32 frames)
            {
                for (UInt32 c = 0; c < channels.second; ++c)
                    list.buffers[c] = {1, frames * (UInt32)sizeof(float), samples[c].data()};
                AudioUnitRenderActionFlags flags = 0;
                call(AudioUnitRender(unit, &flags, &time, 0, frames,
                                     reinterpret_cast<AudioBufferList *>(&list)),
                     "render AU");
                time.mSampleTime += frames;
                double energy = 0;
                for (UInt32 c = 0; c < channels.second; ++c)
                    for (UInt32 j = 0; j < frames; ++j)
                    {
                        check(std::isfinite(samples[c][j]), "AU output finite");
                        energy += (double)samples[c][j] * samples[c][j];
                    }
                return std::sqrt(energy / (frames * channels.second));
            };
            auto bypass = [&](UInt32 value)
            {
                call(AudioUnitSetProperty(unit, kAudioUnitProperty_BypassEffect, kAudioUnitScope_Global, 0,
                                          &value, sizeof(value)),
                     "set host bypass");
            };
            bypass(1);
            source.impulse = true;
            render(64);
            Float64 latency = 0;
            UInt32 size = sizeof(latency);
            call(AudioUnitGetProperty(unit, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &latency,
                                      &size),
                 "reported latency");
            const int delay = (int)std::lround(latency * rate);
            for (UInt32 c = 0; c < channels.second; ++c)
                for (int j = 0; j < 64; ++j)
                    check(samples[c][j] == (j == delay ? .25f : 0.f), "AU host bypass delayed impulse");
            source.impulse = false;
            const UInt32 sizes[] = {1, 7, 31, 64, 127, 256, 511, 1024};
            for (int block = 0; block < 1200; ++block)
            {
                if (block < 800)
                    bypass((block / 3) % 2);
                else
                    bypass(0);
                if (block % 97 == 0)
                    call(AudioUnitReset(unit, kAudioUnitScope_Global, 0), "host reset");
                source.fault = block == 820;
                const double rms = render(sizes[block % 8]);
                if (block > 1100 && sizes[block % 8] >= 64)
                {
                    check(rms > .0001 && rms < 2, "AU recovers audible output after toggles/transient");
                    for (UInt32 c = 0; c < channels.second; ++c)
                    {
                        double energy = 0;
                        for (UInt32 j = 0; j < sizes[block % 8]; ++j)
                            energy += (double)samples[c][j] * samples[c][j];
                        check(energy / sizes[block % 8] > 1.0e-8, "each AU channel recovers");
                    }
                }
            }
            for (int cycle = 0; cycle < 3; ++cycle)
            {
                call(AudioUnitUninitialize(unit), "deactivate AU");
                call(AudioUnitInitialize(unit), "reactivate AU");
                double sum = 0;
                for (int block = 0; block < 100; ++block)
                    sum += render(64);
                check(sum > .01, "reactivated AU audible");
            }
            call(AudioUnitUninitialize(unit), "uninitialize AU");
            call(AudioComponentInstanceDispose(unit), "dispose AU");
            std::cout << rate << " Hz " << channels.first << " -> " << channels.second
                      << ": repeated bypass/reset, transient, reactivation OK\n";
        }
}
