#include "FXChain.h"

namespace fog
{
void FXChain::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    oversampler.initProcessing ((size_t) maxBlockSize);
    chorus.prepare (sampleRate, maxBlockSize);
    reverb.setSampleRate (sampleRate);
    smooth = 1.0f - std::exp (-1.0f / (0.02f * (float) sampleRate));
    dcR = 1.0f - 2.0f * 3.14159265f * 5.0f / (float) sampleRate;
    reset();
}

void FXChain::reset()
{
    oversampler.reset();
    chorus.reset();
    reverb.reset();
    dcState[0][0] = dcState[0][1] = dcState[1][0] = dcState[1][1] = 0.0f;
}

void FXChain::setParams (const ParamSnapshot& p)
{
    driveLin = juce::Decibels::decibelsToGain (p.driveDb);
    makeup   = juce::Decibels::decibelsToGain (-0.5f * p.driveDb);
    chorus.setParams (p.choRateHz, p.choDepth, p.choMix);
    widthTarget = p.width;
    gainTarget = juce::Decibels::decibelsToGain (p.outGainDb);

    // juce::Reverb internally scales dryLevel by 2 and wetLevel by 3 — divide
    // those out so revMix behaves as a true linear mix at unity gain.
    juce::Reverb::Parameters rp;
    rp.roomSize = p.revSize;
    rp.damping = p.revDamp;
    rp.wetLevel = p.revMix / 3.0f;
    rp.dryLevel = (1.0f - 0.6f * p.revMix) / 2.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
}

void FXChain::process (juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0)
        return;

    // --- saturation, 2x oversampled ----------------------------------------
    // The oversampler always runs so latency stays constant regardless of the
    // drive setting; only the nonlinearity is conditional.
    {
        juce::dsp::AudioBlock<float> block (buffer);
        auto up = oversampler.processSamplesUp (block);
        if (driveLin > 1.001f)
            for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
            {
                auto* d = up.getChannelPointer (ch);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = std::tanh (driveLin * d[i]) * makeup;
            }
        oversampler.processSamplesDown (block);
    }

    // --- ensemble chorus ----------------------------------------------------
    chorus.process (buffer);

    // --- width (mid/side) ---------------------------------------------------
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (juce::jmin (1, buffer.getNumChannels() - 1));
    for (int i = 0; i < numSamples; ++i)
    {
        widthSm += smooth * (widthTarget - widthSm);
        const float mid  = 0.5f * (l[i] + r[i]);
        const float side = 0.5f * (l[i] - r[i]) * widthSm;
        l[i] = mid + side;
        r[i] = mid - side;
    }

    // --- reverb -------------------------------------------------------------
    if (buffer.getNumChannels() >= 2)
        reverb.processStereo (l, r, numSamples);
    else
        reverb.processMono (l, numSamples);

    // --- master gain -> DC blocker -> soft limiter (+6 dBFS true ceiling) --
    for (int i = 0; i < numSamples; ++i)
    {
        gainSm += smooth * (gainTarget - gainSm);
        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = ch == 0 ? l : r;
            const float y = d[i] * gainSm;

            const float x1 = dcState[ch][0], y1 = dcState[ch][1];
            const float blocked = y - x1 + dcR * y1;
            dcState[ch][0] = y;
            dcState[ch][1] = blocked;

            // Last element in the chain: nothing after this can exceed 2.0.
            d[i] = 2.0f * std::tanh (0.5f * blocked);
        }
    }
}

} // namespace fog
