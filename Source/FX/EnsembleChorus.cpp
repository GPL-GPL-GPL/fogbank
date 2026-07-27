#include "EnsembleChorus.h"

namespace fog
{
constexpr float EnsembleChorus::baseDelaysMs[3];

void EnsembleChorus::prepare (double sampleRate, int)
{
    fs = sampleRate;
    uint32_t len = 1;
    while (len < (uint32_t) (0.040 * fs) + 8u)   // 23 ms base + 8 ms depth + headroom
        len <<= 1;
    for (auto& l : line)
        l.assign (len, 0.0f);
    mask = len - 1;
    writeIdx = 0;
    smooth = 1.0f - std::exp (-1.0f / (0.05f * (float) fs));
    reset();
}

void EnsembleChorus::reset()
{
    // Logical invalidation, audio-thread safe: reads older than the reset
    // return silence; no bulk memset.
    valid = 0;
    lfoPhase = 0.0f;
}

void EnsembleChorus::setParams (float rateHz, float depth01, float mix01)
{
    rate = rateHz;
    depthTarget = depth01;
    mixTarget = mix01;
}

void EnsembleChorus::process (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (juce::jmin (1, buffer.getNumChannels() - 1));
    const float phaseInc = rate / (float) fs;

    for (int i = 0; i < n; ++i)
    {
        depthSm += smooth * (depthTarget - depthSm);
        mixSm   += smooth * (mixTarget - mixSm);

        writeIdx = (writeIdx + 1) & mask;
        line[0][writeIdx] = l[i];
        line[1][writeIdx] = r[i];
        if (valid <= mask) ++valid;

        const float depthSamples = depthSm * 0.004f * (float) fs;   // ±4 ms swing
        float wetL = 0.0f, wetR = 0.0f;

        for (int t = 0; t < 3; ++t)
        {
            const float ph = lfoPhase + (float) t / 3.0f;
            const float sL = std::sin (ph * 6.2831853f);
            const float base = baseDelaysMs[t] * 0.001f * (float) fs;

            auto read = [this] (int ch, float delay) {
                if ((float) valid < delay + 2.0f)
                    return 0.0f;             // older than the last logical reset
                const float rp = (float) writeIdx - delay;
                const int i0 = (int) std::floor (rp);
                const float fr = rp - (float) i0;
                const float a = line[ch][(uint32_t) i0 & mask];
                const float b = line[ch][(uint32_t) (i0 + 1) & mask];
                return a + fr * (b - a);
            };

            wetL += read (0, base + sL * depthSamples);
            wetR += read (1, base - sL * depthSamples);   // R inverted for width
        }

        lfoPhase += phaseInc;
        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

        const float tapGain = 0.6f;   // ~-4.5 dB per tap
        l[i] = l[i] * (1.0f - mixSm) + wetL * tapGain * mixSm;
        r[i] = r[i] * (1.0f - mixSm) + wetR * tapGain * mixSm;
    }
}

} // namespace fog
