#include "WavetableBank.h"
#include <cmath>

namespace bass
{
constexpr std::array<int, WavetableBank::numMips> WavetableBank::maxHarmonic;

namespace
{
    inline float gaussf (float h, float c, float w)
    {
        const float d = (h - c) / w;
        return std::exp (-0.5f * d * d);
    }

    // Triangle fold of any real value into [-1, 1].
    inline float trifold (float v)
    {
        float t = std::fmod (v + 1.0f, 4.0f);
        if (t < 0.0f)
            t += 4.0f;
        return 1.0f - std::abs (t - 2.0f);
    }

    // Integer harmonics carrying the GLASS bell ladder.
    constexpr int glassHarm[10] = { 1, 2, 4, 6, 9, 13, 17, 22, 28, 34 };
}

void WavetableBank::buildSpectrum (int family, float x, float* amps) const
{
    const int n = tableSize / 2;   // harmonic slots 0..1023 (0 stays empty)
    for (int h = 0; h < n; ++h)
        amps[h] = 0.0f;

    if (family == 0)
    {
        // GLASS: bell partial ladder on integer harmonics; the spectral
        // centroid sweeps up across frames and adjacent-harmonic partners
        // (h, h+1) fade in with x — the frame-to-frame evolution IS the
        // motion (audible through morph movement).
        for (int k = 0; k < 10; ++k)
        {
            const int h = glassHarm[k];
            const float w = gaussf ((float) k / 9.0f, x, 0.28f);
            const float a = std::pow (1.0f / (1.0f + (float) k), 0.9f) * (0.15f + w);
            amps[h] += a;
            if (h + 1 < n)
                amps[h + 1] += a * 0.55f * x;   // baked pair beating
        }
    }
    else if (family == 1)
    {
        // TALK: two formant peaks sweeping A -> O -> E in harmonic space
        // (harmonic numbers chosen for f0 in the bass register).
        float c1, c2;
        if (x < 0.5f)
        {
            const float u = 2.0f * x;
            c1 = 9.0f + u * (6.0f - 9.0f);
            c2 = 16.0f + u * (11.0f - 16.0f);
        }
        else
        {
            const float u = 2.0f * x - 1.0f;
            c1 = 6.0f;
            c2 = 11.0f + u * (34.0f - 11.0f);
        }
        for (int h = 1; h <= 64; ++h)
            amps[h] = gaussf ((float) h, c1, 2.5f)
                    + 0.7f * gaussf ((float) h, c2, 3.5f)
                    + 0.12f / (float) h;
    }
    else
    {
        // REESE: saw -> square -> comb-notched saw pair (two saws with a
        // sweeping relative offset; the |cos| term is the pair's comb filter).
        if (x < 0.5f)
        {
            const float u = 2.0f * x;
            for (int h = 1; h < n; ++h)
            {
                const float saw = 1.0f / (float) h;
                const float sq = (h & 1) != 0 ? saw : 0.0f;
                amps[h] = (1.0f - u) * saw + u * sq;
            }
        }
        else
        {
            const float u = 2.0f * x - 1.0f;
            const float d = 0.05f + 0.30f * u;
            for (int h = 1; h < n; ++h)
            {
                const float saw = 1.0f / (float) h;
                const float sq = (h & 1) != 0 ? saw : 0.0f;
                const float pair = saw * std::abs (std::cos (3.14159265f * (float) h * d));
                amps[h] = (1.0f - u) * sq + u * pair;
            }
        }
    }
}

void WavetableBank::generateFamily (int family, juce::dsp::FFT& fft,
                                    std::vector<std::complex<float>>& spec,
                                    std::vector<std::complex<float>>& work)
{
    const int n = tableSize;
    std::vector<float> amps ((size_t) n / 2, 0.0f);
    std::vector<std::complex<float>> truncated ((size_t) n);

    for (int f = 0; f < numFrames; ++f)
    {
        const float x = (float) f / (float) (numFrames - 1);

        // ---- full-band source spectrum for this frame -----------------------
        if (family == 3)
        {
            // FOLD: fold a driven sine in the time domain, then take its
            // spectrum so each mip is a true band-limited truncation.
            const float gain = 1.0f + 7.0f * x;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) n;
                work[(size_t) i] = { trifold (gain * std::sin (6.2831853f * t)), 0.0f };
            }
            fft.perform (work.data(), spec.data(), false);
            spec[0] = { 0.0f, 0.0f };            // DC-free frames
            spec[(size_t) n / 2] = { 0.0f, 0.0f };
        }
        else
        {
            buildSpectrum (family, x, amps.data());
            for (auto& c : spec)
                c = { 0.0f, 0.0f };
            for (int h = 1; h < n / 2; ++h)
            {
                // Sine phase for every harmonic: frames stay phase-aligned
                // across the whole bank (amendment 12).
                spec[(size_t) h] = { 0.0f, -0.5f * amps[(size_t) h] };
                spec[(size_t) (n - h)] = { 0.0f, 0.5f * amps[(size_t) h] };
            }
        }

        // ---- per-mip truncation + inverse FFT -------------------------------
        for (int m = 0; m < numMips; ++m)
        {
            const int keep = maxHarmonic[(size_t) m];
            for (auto& c : truncated)
                c = { 0.0f, 0.0f };
            for (int h = 1; h <= keep; ++h)
            {
                truncated[(size_t) h] = spec[(size_t) h];
                truncated[(size_t) (n - h)] = spec[(size_t) (n - h)];
            }
            fft.perform (truncated.data(), work.data(), true);

            float* dst = const_cast<float*> (frame (family, f, m));
            for (int i = 0; i < n; ++i)
                dst[i] = work[(size_t) i].real();
        }

        // ---- ONE gain per frame, applied to all of its mips -----------------
        {
            const float* full = frame (family, f, 0);
            double sum = 0.0;
            for (int i = 0; i < n; ++i)
                sum += (double) full[i] * full[i];
            const float rms = (float) std::sqrt (sum / (double) n);
            const float gain = 0.35f / std::max (rms, 1.0e-6f);
            for (int m = 0; m < numMips; ++m)
            {
                float* dst = const_cast<float*> (frame (family, f, m));
                for (int i = 0; i < n; ++i)
                    dst[i] *= gain;
            }
        }
    }
}

void WavetableBank::prepare()
{
    if (generated)
        return;   // tables are sample-rate independent

    data.assign ((size_t) numFamilies * numFrames * numMips * tableSize, 0.0f);

    juce::dsp::FFT fft (11);
    std::vector<std::complex<float>> spec ((size_t) tableSize), work ((size_t) tableSize);

    for (int fam = 0; fam < numFamilies; ++fam)
        generateFamily (fam, fft, spec, work);

    generated = true;
}

} // namespace bass
