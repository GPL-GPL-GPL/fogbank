#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <array>

namespace bass
{
// Procedural wavetable set: 4 families x 64 frames x 10 mips x 2048 samples
// (~21 MB), generated once in prepare() with a single juce::dsp::FFT (order
// 11). Families:
//   GLASS - phase-coherent integer-harmonic bell spectra whose evolution
//           across frames is the motion (design amendment 13),
//   TALK  - two sweeping formant peaks (A -> O -> E),
//   REESE - saw -> square -> phase-offset saw pair (comb-notched),
//   FOLD  - time-domain folded sine, spectrum-truncated per mip.
// Every frame is DC-free, phase-aligned (zero/sine phases), and carries ONE
// gain applied consistently across all of its mips (no per-mip RMS pumping,
// amendment 12). Mip m truncates harmonics to maxHarmonic[m]; playback keeps
// the top partial inside a half-band guard via mipPosForInc().
class WavetableBank
{
public:
    static constexpr int numFamilies = 4;
    static constexpr int numFrames = 64;
    static constexpr int numMips = 10;
    static constexpr int tableSize = 2048;
    static constexpr int tableMask = tableSize - 1;

    // Highest kept harmonic per mip.
    static constexpr std::array<int, numMips> maxHarmonic {
        1023, 511, 255, 127, 63, 31, 15, 7, 3, 1 };

    // Sample-rate independent; generates only on the first call.
    void prepare();

    const float* frame (int family, int frameIdx, int mip) const noexcept
    {
        return data.data() + (((size_t) family * numFrames + (size_t) frameIdx)
                              * numMips + (size_t) mip) * tableSize;
    }

    // Continuous mip position for a phase increment (cycles/sample). Chosen so
    // the LOWER mip of the crossfade pair keeps its top partial below 0.45
    // cycles/sample across the whole [m, m+1) interval (guard band overlap).
    static float mipPosForInc (float inc) noexcept
    {
        constexpr float k = 1023.0f / 0.225f;
        const float x = inc * k;
        if (x <= 1.0f)
            return 0.0f;
        const float m = std::log2 (x);
        return m > 9.0f ? 9.0f : m;
    }

    // Absolute per-mip ceiling (guard-banded): above this the caller mutes.
    static float maxSafeInc (int mip) noexcept
    {
        return 0.45f / (float) maxHarmonic[(size_t) mip];
    }

    bool isReady() const noexcept { return generated; }

private:
    void generateFamily (int family, juce::dsp::FFT& fft,
                         std::vector<std::complex<float>>& spec,
                         std::vector<std::complex<float>>& work);

    // Fills spec[1..1023] with harmonic amplitudes (sine phase applied later).
    void buildSpectrum (int family, float x, float* amps) const;

    std::vector<float> data;
    bool generated = false;
};

} // namespace bass
