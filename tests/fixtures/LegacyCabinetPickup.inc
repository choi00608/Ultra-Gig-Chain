// Frozen 0.7.1 implementation for legacy output regression; not used by the plug-in.
namespace ugc
{
void LegacyCabinetPickup::prepare(double sampleRate)
{
    sr = sampleRate;
    history.setSize(2, (int)std::ceil(sr * .006) + 8);
    history.clear();
    reset();
}
void LegacyCabinetPickup::reset()
{
    write = valid = 0;
    speakerBody.reset();
    speakerNotch.reset();
    for (auto &mic : micFilters)
        for (auto &filter : mic)
            filter.reset();
}
void LegacyCabinetPickup::process(juce::AudioBuffer<float> &buffer, const float *p)
{
    using namespace cabinet;
    const bool pair = p[speakers] > .5f, pickup = p[micEnabled] > .5f;
    if (!pair && !pickup)
        return; // Preserve the legacy one-speaker path exactly, with no pickup work.
    // Array voicing is intentionally gain compensated, rather than doubling the source level.
    speakerBody.set(1, 180, .707, pair ? 1.8 : 0, sr);
    speakerNotch.set(0, 1900, .8, pair ? -1.5 : 0, sr);
    const int count = pickup ? 1 + (int)p[micCount] : 0;
    std::array<float, 2> delays{}, levels{}, balances{};
    for (int m = 0; m < count; ++m)
    {
        const auto *v = p + micBase + m * micStride;
        const int model = std::clamp((int)v[type], 0, 3);
        const float presence[] = {4, 2, -2, 1.5f}, frequency[] = {4800, 2800, 3500, 6500};
        const float cutoff[] = {12500, 11000, 8000, 18000}, proximity[] = {4, 5, 6, 2};
        const float offAxis = v[angle] / 90, edge = v[position], cm = v[distance];
        auto &f = micFilters[m];
        f[0].set(0, frequency[model], .8, presence[model], sr);
        f[1].set(1, 180, .707, proximity[model] / (1 + cm / 12), sr);
        f[2].set(2, 2600, .707, -8 * offAxis - 5 * edge, sr);
        f[3].set(4, cutoff[model] / (1 + .7f * offAxis + .35f * edge + cm * .001f), .707, 0, sr);
        delays[m] = (float)(cm * .01 * sr / 343.0);
        // Gentle distance attenuation keeps distant pickup usable; level remains independently editable.
        levels[m] = juce::Decibels::decibelsToGain(v[level] - 10 * std::log10(1 + cm / 20)) / count *
                    (v[polarity] > .5f ? -1 : 1);
        balances[m] = v[pan];
    }
    for (int j = 0; j < buffer.getNumSamples(); ++j)
    {
        float source[2];
        for (int c = 0; c < 2; ++c)
        {
            source[c] = speakerNotch.tick(speakerBody.tick(buffer.getSample(c, j), c), c);
            history.setSample(c, write, source[c]);
        }
        valid = std::min(valid + 1, history.getNumSamples());
        for (int c = 0; c < 2; ++c)
        {
            float mixed = 0;
            for (int m = 0; m < count; ++m)
            {
                const int whole = (int)delays[m];
                const float fraction = delays[m] - whole;
                int a = write - whole;
                if (a < 0)
                    a += history.getNumSamples();
                const int b = a == 0 ? history.getNumSamples() - 1 : a - 1;
                float x = (whole < valid ? history.getSample(c, a) * (1 - fraction) : 0) +
                          (whole + 1 < valid ? history.getSample(c, b) * fraction : 0);
                for (auto &filter : micFilters[m])
                    x = filter.tick(x, c);
                const float balance =
                    c == 0 ? std::min(1.f, 1 - balances[m]) : std::min(1.f, 1 + balances[m]);
                mixed += x * levels[m] * balance;
            }
            buffer.setSample(c, j, pickup ? mixed : source[c]);
        }
        if (++write == history.getNumSamples())
            write = 0;
    }
}
} // namespace ugc
