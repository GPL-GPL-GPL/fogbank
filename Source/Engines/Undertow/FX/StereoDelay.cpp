#include "StereoDelay.h"

namespace bass
{
void StereoDelay::prepare (double sampleRate, int)
{
    fs = sampleRate;

    // Longest musical time: 1/4 at the 60 BPM support floor = 1 s; buffer 2 s
    // (pow-2) so the tail bound stays finite and honest (amendment 5/16).
    uint32_t len = 1;
    while (len < (uint32_t) (2.0 * sampleRate) + 8u)
        len <<= 1;
    for (auto& l : line)
        l.assign (len, 0.0f);
    mask = len - 1;
    writeIdx = 0;
    maxDelay = (float) len - 4.0f;

    smooth = 1.0f - std::exp (-1.0f / (0.020f * (float) sampleRate));
    xfadeInc = 1.0f / (0.030f * (float) sampleRate);
    hpCoef = 1.0f - std::exp (-2.0f * 3.14159265f * 250.0f / (float) sampleRate);
    lpCoef = 1.0f - std::exp (-2.0f * 3.14159265f * 6000.0f / (float) sampleRate);

    delayCur = delayOld = delayTarget = juce::jlimit (1.0f, maxDelay, 0.5f * (float) sampleRate);
    reset();
}

void StereoDelay::reset() noexcept
{
    // Logical invalidation: reads older than this instant return silence.
    valid = 0;
    hpLp[0] = hpLp[1] = lpState[0] = lpState[1] = 0.0f;
    xfade = 1.0f;
    delayCur = delayOld = delayTarget;
}

void StereoDelay::setParams (float delaySamples, float feedbackGain, float mix01)
{
    delayTarget = juce::jlimit (1.0f, maxDelay, delaySamples);
    fbGain = juce::jlimit (0.0f, 0.9f, feedbackGain);   // exact loop gain bound
    mixTarget = juce::jlimit (0.0f, 1.0f, mix01);
}

float StereoDelay::readLine (int ch, float delay) const noexcept
{
    if ((float) valid < delay + 2.0f)
        return 0.0f;                       // older than the last logical reset
    const float rp = (float) writeIdx - delay;
    const int i0 = (int) std::floor (rp);
    const float fr = rp - (float) i0;
    const float a = line[ch][(uint32_t) i0 & mask];
    const float b = line[ch][(uint32_t) (i0 + 1) & mask];
    return a + fr * (b - a);
}

void StereoDelay::process (juce::AudioBuffer<float>& buffer, int numSamples)
{
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (juce::jmin (1, buffer.getNumChannels() - 1));

    // Retune via dual-read-head crossfade; only start a new fade once the
    // previous one has finished (tempo wobble then coalesces into few fades).
    if (xfade >= 1.0f && std::abs (delayTarget - delayCur) > 0.5f)
    {
        delayOld = delayCur;
        delayCur = delayTarget;
        xfade = 0.0f;
    }

    for (int i = 0; i < numSamples; ++i)
    {
        mixSm += smooth * (mixTarget - mixSm);
        if (xfade < 1.0f)
            xfade = juce::jmin (1.0f, xfade + xfadeInc);

        writeIdx = (writeIdx + 1) & mask;
        if (valid <= mask)
            ++valid;

        float tapL = readLine (0, delayCur);
        float tapR = readLine (1, delayCur);
        if (xfade < 1.0f)
        {
            const float oldL = readLine (0, delayOld);
            const float oldR = readLine (1, delayOld);
            tapL = oldL + xfade * (tapL - oldL);
            tapR = oldR + xfade * (tapR - oldR);
        }

        // Feedback band-limit: one-pole HP 250 Hz then one-pole LP 6 kHz.
        auto fbFilter = [this] (int ch, float x) noexcept
        {
            hpLp[ch] += hpCoef * (x - hpLp[ch]);
            const float hp = x - hpLp[ch];
            lpState[ch] += lpCoef * (hp - lpState[ch]);
            return lpState[ch];
        };

        const float inMono = 0.5f * (l[i] + r[i]);
        line[0][writeIdx] = inMono + fbGain * fbFilter (0, tapR);   // R -> L
        line[1][writeIdx] = fbGain * fbFilter (1, tapL);            // L -> R

        l[i] = l[i] * (1.0f - mixSm) + tapL * mixSm;
        r[i] = r[i] * (1.0f - mixSm) + tapR * mixSm;
    }
}

} // namespace bass
