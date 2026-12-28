#include <CoreFoundation/CoreFoundation.h>
#include <iostream>
#include <juce_audio_utils/juce_audio_utils.h>
int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2)
        return 2;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, argv[1]);
    if (types.isEmpty())
    {
        std::cerr << "No VST3 found\n";
        return 1;
    }
    juce::String error;
    auto instance = format.createInstanceFromDescription(*types[0], 48000, 256, error);
    if (!instance)
    {
        std::cerr << error << "\n";
        return 1;
    }
    instance->setPlayConfigDetails(2, 2, 48000, 256);
    int harmonicParameters = 0;
    for (auto *parameter : instance->getParameters())
        if (parameter->getName(128).endsWith(" Harmonics") && parameter->isAutomatable())
            ++harmonicParameters;
    if (harmonicParameters != 48)
    {
        std::cerr << "VST3 character parameter exposure mismatch\n";
        return 1;
    }
    juce::AudioProcessorParameter *eqMid = nullptr, *gatePick = nullptr;
    int attackCurves = 0;
    juce::AudioProcessorParameter *detection = nullptr, *pick = nullptr;
    juce::AudioProcessorParameter *plusMode = nullptr, *plusPitch = nullptr;
    juce::AudioProcessorParameter *decay = nullptr, *verbType = nullptr, *legacyAlgorithm = nullptr;
    for (auto *parameter : instance->getParameters())
    {
        if (parameter->getName(128).endsWith(" Attack curve"))
            ++attackCurves;
        if (parameter->getName(128) == "S8 Reverb Decay / nominal RT60")
            decay = parameter;
        if (parameter->getName(128) == "S1 Gate Pick sensitivity") gatePick = parameter;
        if (parameter->getName(128) == "S9 EQ Mid") eqMid = parameter;
        if (parameter->getName(128) == "S2 Compressor Detection") detection = parameter;
        if (parameter->getName(128) == "S2 Compressor Pick preserve") pick = parameter;
        if (parameter->getName(128) == "S9 Reverb+ Effect") plusMode = parameter;
        if (parameter->getName(128) == "S9 Reverb+ Pitch 1") plusPitch = parameter;
        if (parameter->getName(128) == "S8 Reverb Type") verbType = parameter;
        if (parameter->getName(128) == "S8 Reverb Algorithm") legacyAlgorithm = parameter;
    }
    if (!gatePick || !gatePick->isAutomatable() || !eqMid || !eqMid->isAutomatable() || !detection || !pick || !pick->isAutomatable() || detection->getNumSteps()!=2 ||
        !plusMode || !plusPitch || !plusMode->isAutomatable() || plusMode->getNumSteps() != 3 ||
        attackCurves != 32 || !decay || !verbType || !legacyAlgorithm || !verbType->isAutomatable() ||
        legacyAlgorithm->getNumSteps() != 3 || verbType->getNumSteps() != 7)
    {
        std::cerr << "VST3 v5/v17/v18/v19/v20/v21 parameter exposure mismatch\n";
        return 1;
    }
    int speakers = 0, micTypes = 0;
    juce::AudioProcessorParameter *micDistance = nullptr;
    for (auto *parameter : instance->getParameters())
    {
        const auto label = parameter->getName(128);
        if (label.endsWith("Cabinet Speakers") && parameter->isAutomatable())
            ++speakers;
        if (label.endsWith(" / Microphone type") && parameter->isAutomatable())
            ++micTypes;
        if (label == "S5 Cabinet Mic B / Distance")
            micDistance = parameter;
    }
    if (speakers != 16 || micTypes != 32 || !micDistance)
    {
        std::cerr << "VST3 v6 cabinet parameter exposure mismatch\n";
        return 1;
    }
    int azimuths = 0, targets = 0;
    juce::AudioProcessorParameter *azimuth = nullptr, *target = nullptr;
    for (auto *parameter : instance->getParameters())
    {
        const auto label = parameter->getName(128);
        if (label.endsWith(" / Cone azimuth") && parameter->isAutomatable())
            ++azimuths;
        if (label.endsWith(" / Target speaker") && parameter->isAutomatable())
            ++targets;
        if (label == "S5 Cabinet Mic B / Cone azimuth")
            azimuth = parameter;
        if (label == "S5 Cabinet Mic B / Target speaker")
            target = parameter;
    }
    if (azimuths != 32 || targets != 32 || !azimuth || !target)
    {
        std::cerr << "VST3 v7 geometry parameter exposure mismatch\n";
        return 1;
    }
    int responses = 0, proximities = 0, colours = 0;
    juce::AudioProcessorParameter *response = nullptr, *proximity = nullptr, *colour = nullptr;
    for (auto *parameter : instance->getParameters())
    {
        const auto label = parameter->getName(128);
        if (!parameter->isAutomatable())
            continue;
        if (label.endsWith("Cabinet Mic response"))
            ++responses;
        if (label.endsWith(" / Proximity amount"))
            ++proximities;
        if (label.endsWith(" / Off-axis colour"))
            ++colours;
        if (label == "S5 Cabinet Mic response")
            response = parameter;
        if (label == "S5 Cabinet Mic A / Proximity amount")
            proximity = parameter;
        if (label == "S5 Cabinet Mic B / Off-axis colour")
            colour = parameter;
    }
    if (responses != 16 || proximities != 32 || colours != 32 || !response || !proximity || !colour ||
        response->getValue() != 1.f)
    {
        std::cerr << "VST3 v8 microphone parameter exposure/default mismatch\n";
        return 1;
    }
    juce::AudioProcessorParameter *ampGain = nullptr, *ampProfile = nullptr, *coneLoss = nullptr, *coneRoll = nullptr;
    juce::AudioProcessorParameter *mainTriplet = nullptr, *limit = nullptr;
    juce::AudioProcessorParameter *modulationMode = nullptr, *combDelay = nullptr;
    std::array<juce::AudioProcessorParameter *, 4> tapDivision{};
    juce::AudioProcessorParameter *delayDry = nullptr, *delayWet = nullptr, *linkedLevel = nullptr;
    juce::AudioProcessorParameter *firstSaturation = nullptr, *wowDepth = nullptr, *flutterRate = nullptr;
    juce::AudioProcessorParameter *pedalDrive = nullptr, *pedalProfile = nullptr;
    for (auto *parameter : instance->getParameters())
    {
        const auto name = parameter->getName(128);
        if (name == "S6 Phase Shifter Effect") modulationMode = parameter;
        if (name == "S6 Phase Shifter Comb delay") combDelay = parameter;
        if (name == "S4 Amp FX Amp Gain") ampGain = parameter;
        if (name == "S4 Amp FX Amp Gain profile") ampProfile = parameter;
        if (name == "S5 Cabinet Cone edge treble loss") coneLoss = parameter;
        if (name == "S5 Cabinet Cone edge roll-off") coneRoll = parameter;
        if (name == "S7 Delay Triplet division") mainTriplet = parameter;
        if (name == "S7 Delay Feedback limit") limit = parameter;
        for (int tap = 0; tap < 4; ++tap)
            if (name == "S7 Delay Tap " + juce::String(tap + 1) + " division")
                tapDivision[tap] = parameter;
        if (name == "S7 Delay Linked level") linkedLevel = parameter;
        if (name == "S7 Delay Dry") delayDry = parameter;
        if (name == "S7 Mix") delayWet = parameter;
        if (name == "S7 Delay First echo saturation") firstSaturation = parameter;
        if (name == "S7 Delay Wow depth") wowDepth = parameter;
        if (name == "S7 Delay Flutter rate") flutterRate = parameter;
        if (name == "S3 Drive Pedal Drive")
            pedalDrive = parameter;
        if (name == "S3 Drive Pedal Drive profile")
            pedalProfile = parameter;
    }
    for (auto *p : {ampGain, ampProfile, coneLoss, coneRoll, firstSaturation, wowDepth, flutterRate, delayDry, delayWet, linkedLevel, mainTriplet, limit})
        if (!p || !p->isAutomatable())
        {
            std::cerr << "Missing amp/cabinet automation parameter\n";
            return 1;
        }
    for (auto *p : tapDivision)
        if (!p || !p->isAutomatable() || p->getValue() != 0)
            return 1;
    if (!modulationMode || !combDelay || !modulationMode->isAutomatable() || !combDelay->isAutomatable() ||
        modulationMode->getValue() != 0 || modulationMode->getNumSteps() != 3)
        return 1;
    if (!pedalDrive || !pedalProfile || !pedalDrive->isAutomatable() || !pedalProfile->isAutomatable())
    {
        std::cerr << "Missing pedal drive automation parameters\n";
        return 1;
    }
    juce::AudioProcessorParameter *preampColour = nullptr, *preampHeadroom = nullptr;
    int preampParameters = 0;
    for (auto *parameter : instance->getParameters())
    {
        const auto label = parameter->getName(128);
        if (label.contains(" Mic Preamp ") && label.endsWith(" Harmonics") && parameter->isAutomatable())
            ++preampParameters;
        if (label == "S9 Mic Preamp Harmonics")
            preampColour = parameter;
        if (label == "S9 Mic Preamp Clipping headroom")
            preampHeadroom = parameter;
    }
    if (preampParameters != 16 || !preampColour || !preampHeadroom || preampColour->getValue() != 0.f)
    {
        std::cerr << "VST3 v9 preamp exposure/default mismatch\n";
        return 1;
    }
    instance->prepareToPlay(48000, 256);
    juce::AudioBuffer<float> b(2, 256);
    juce::MidiBuffer midi;
    double total = 0;
    for (int block = 0; block < 200; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 256; ++j)
                b.setSample(c, j, .1f * std::sin((block * 256 + j) * .057));
        instance->processBlock(b, midi);
        for (int j = 0; j < 256; ++j)
        {
            if (!std::isfinite(b.getSample(0, j)))
                return 1;
            total += std::abs(b.getSample(0, j));
        }
    }
    for (int block = 0; block < 600; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 256; ++j)
                b.setSample(c, j, .1f * std::sin((block * 256 + j) * .057));
        if (block == 300)
            b.setSample(0, 7, std::numeric_limits<float>::max());
        if (block < 250 && block % 7 < 3)
            instance->processBlockBypassed(b, midi);
        else
            instance->processBlock(b, midi);
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 256; ++j)
                if (!std::isfinite(b.getSample(c, j)))
                    return 1;
        if (block > 550 && b.getRMSLevel(0, 0, 256) < .0001f)
        {
            std::cerr << "VST3 host bypass/transient failed to recover\n";
            return 1;
        }
    }
    std::cout << "VST3 host bypass/transient recovery OK\n";
    auto *quality = [&]() -> juce::AudioProcessorParameter *
    {
        for (auto *parameter : instance->getParameters())
            if (parameter->getName(64) == "Oversampling")
                return parameter;
        return nullptr;
    }();
    if (!quality || quality->isAutomatable() || instance->getLatencySamples() != 8)
    {
        std::cerr << "VST3 default quality/latency mismatch\n";
        return 1;
    }
    quality->setValueNotifyingHost(1.f);
    for (int block = 0; block < 40; ++block)
    {
        b.clear();
        instance->processBlock(b, midi);
    }
    for (int n = 0; n < 10 && instance->getLatencySamples() != 12; ++n)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .1, false);
    if (instance->getLatencySamples() != 12)
    {
        std::cerr << "VST3 quality change did not report new latency\n";
        return 1;
    }
    juce::MemoryBlock state;
    detection->setValueNotifyingHost(1);
    pick->setValueNotifyingHost(.7f);
    eqMid->setValueNotifyingHost(.625f);
    gatePick->setValueNotifyingHost(.72f);
    plusMode->setValueNotifyingHost(.5f);
    plusPitch->setValueNotifyingHost(1);
    verbType->setValueNotifyingHost(1);
    modulationMode->setValueNotifyingHost(1);
    combDelay->setValueNotifyingHost(.6f);
    delayDry->setValueNotifyingHost(.8f);
    delayWet->setValueNotifyingHost(.4f);
    linkedLevel->setValueNotifyingHost(.65f);
    mainTriplet->setValueNotifyingHost(.75f);
    limit->setValueNotifyingHost(.7f);
    for (int tap = 0; tap < 4; ++tap)
        tapDivision[tap]->setValueNotifyingHost((7.f + tap) / 10.f);
    firstSaturation->setValueNotifyingHost(.45f);
    wowDepth->setValueNotifyingHost(.3f);
    flutterRate->setValueNotifyingHost(.6f);
    ampGain->setValueNotifyingHost(.8f);
    ampProfile->setValueNotifyingHost(1.f);
    coneLoss->setValueNotifyingHost(.75f);
    coneRoll->setValueNotifyingHost(.25f);
    pedalProfile->setValueNotifyingHost(1.f);
    pedalDrive->setValueNotifyingHost(.8f);
    preampColour->setValueNotifyingHost(.3f);
    preampHeadroom->setValueNotifyingHost(.7f);
    response->setValueNotifyingHost(0.f);
    proximity->setValueNotifyingHost(.8f);
    colour->setValueNotifyingHost(.2f);
    azimuth->setValueNotifyingHost(.65f);
    target->setValueNotifyingHost(1.f);
    micDistance->setValueNotifyingHost(.75f);
    decay->setValueNotifyingHost(.7f);
    instance->getStateInformation(state);
    detection->setValueNotifyingHost(0);
    pick->setValueNotifyingHost(0);
    eqMid->setValueNotifyingHost(.5f);
    gatePick->setValueNotifyingHost(0);
    plusMode->setValueNotifyingHost(0);
    plusPitch->setValueNotifyingHost(0);
    verbType->setValueNotifyingHost(0);
    modulationMode->setValueNotifyingHost(0);
    combDelay->setValueNotifyingHost(0);
    for (auto *p : tapDivision) p->setValueNotifyingHost(0);
    for (auto *p : {ampGain, ampProfile, coneLoss, coneRoll, firstSaturation, wowDepth, flutterRate, delayDry, delayWet, linkedLevel, mainTriplet, limit})
        p->setValueNotifyingHost(0);
    pedalProfile->setValueNotifyingHost(0);
    pedalDrive->setValueNotifyingHost(.5f);
    preampColour->setValueNotifyingHost(.8f);
    preampHeadroom->setValueNotifyingHost(.2f);
    response->setValueNotifyingHost(1.f);
    proximity->setValueNotifyingHost(.4f);
    colour->setValueNotifyingHost(.7f);
    azimuth->setValueNotifyingHost(.2f);
    target->setValueNotifyingHost(0.f);
    micDistance->setValueNotifyingHost(.2f);
    decay->setValueNotifyingHost(.2f);
    instance->setStateInformation(state.getData(), (int)state.getSize());
    if (std::abs(gatePick->getValue()-.72f)>.0001f || std::abs(eqMid->getValue()-.625f)>.0001f || detection->getValue()!=1.f || std::abs(pick->getValue()-.7f)>.0001f ||
        plusMode->getValue() != .5f || plusPitch->getValue() != 1.f ||
        verbType->getValue() != 1.f || modulationMode->getValue() != 1.f || std::abs(combDelay->getValue() - .6f) > .0001f)
    {
        std::cerr << "VST3 modulation mode or comb delay restore mismatch\n";
        return 1;
    }
    for (int tap = 0; tap < 4; ++tap)
        if (std::abs(tapDivision[tap]->getValue() - (7.f + tap) / 10.f) > .0001f)
            return 1;
    if (std::abs(limit->getValue() - .7f) > .0001f || std::abs(mainTriplet->getValue() - .75f) > .0001f ||
        std::abs(linkedLevel->getValue() - .65f) > .0001f || std::abs(delayDry->getValue() - .8f) > .0001f || std::abs(delayWet->getValue() - .4f) > .0001f ||
        std::abs(firstSaturation->getValue() - .45f) > .0001f ||
        std::abs(wowDepth->getValue() - .3f) > .0001f || std::abs(flutterRate->getValue() - .6f) > .0001f ||
        std::abs(ampGain->getValue() - .8f) > .0001f || ampProfile->getValue() != 1.f ||
        std::abs(coneLoss->getValue() - .75f) > .0001f || std::abs(coneRoll->getValue() - .25f) > .0001f ||
        pedalProfile->getValue() != 1.f || std::abs(pedalDrive->getValue() - .8f) > .0001f ||
        std::abs(preampColour->getValue() - .3f) > .0001f ||
        std::abs(preampHeadroom->getValue() - .7f) > .0001f || response->getValue() != 0.f ||
        std::abs(proximity->getValue() - .8f) > .0001f || std::abs(colour->getValue() - .2f) > .0001f ||
        std::abs(azimuth->getValue() - .65f) > .0001f || target->getValue() != 1.f ||
        std::abs(decay->getValue() - .7f) > .0001f || std::abs(micDistance->getValue() - .75f) > .0001f)
    {
        std::cerr << "VST3 v5–v15 state restore mismatch\n";
        return 1;
    }
    instance->releaseResources();
    if (total <= 0 || state.isEmpty())
        return 1;
    for (auto channels : {std::pair<int, int>{1, 1}, {1, 2}, {2, 2}})
    {
        auto layout = instance->getBusesLayout();
        layout.inputBuses.getReference(0) =
            channels.first == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        layout.outputBuses.getReference(0) =
            channels.second == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        if (!instance->setBusesLayout(layout))
        {
            std::cerr << "VST3 channel layout rejected\n";
            return 1;
        }
        instance->prepareToPlay(48000, 127);
        juce::AudioBuffer<float> buffer(channels.second, 127);
        buffer.clear();
        buffer.setSample(0, 0, .1f);
        instance->processBlock(buffer, midi);
        if (!std::isfinite(buffer.getMagnitude(0, 127)))
            return 1;
        instance->releaseResources();
    }
    std::cout << "VST3 load, render, v5–v21 state/parameters, mono/stereo layouts, quality and "
                 "8-to-12 sample "
                 "latency update OK: "
              << instance->getName() << "\n";
    return 0;
}
