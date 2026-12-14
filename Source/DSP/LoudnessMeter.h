#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

namespace snipsnip
{

/*
    ITU-R BS.1770-4 loudness meter.

    K-weighting = high-shelf (+4 dB @ ~1.7 kHz) followed by a high-pass (~38 Hz).
    Momentary   = 400 ms window, 100 ms hop.
    Short-term  = 3 s window, 100 ms hop.
    Integrated  = gated (-70 LUFS absolute, -10 LU relative) over every 400 ms block.

    All state is written from the audio thread and read from the UI thread. The values
    are plain floats, so a read can occasionally catch a half-updated number; at meter
    refresh rates that is invisible.
*/
class LoudnessMeter
{
public:
    void prepare (double newSampleRate, int numChannels)
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        channels   = juce::jlimit (1, 8, numChannels);

        subBlockLength = juce::jmax (1, (int) std::lround (sampleRate * 0.1));

        const double sr = sampleRate;

        // BS.1770 K-weighting, re-derived for the running sample rate.
        shelf = makeHighShelf (sr, 1681.974450955533, 3.999843853973347, 0.7071752369554196);
        hpf   = makeHighPass  (sr, 38.13547087602444, 0.5003270373238773);

        for (auto& s : shelfState) s = {};
        for (auto& s : hpfState)   s = {};

        reset();
    }

    void reset()
    {
        for (auto& s : shelfState) s = {};
        for (auto& s : hpfState)   s = {};

        accumSq = 0.0;
        accumCount = 0;

        momentaryRing.fill (0.0f);
        momentaryIndex = 0;
        momentaryCount = 0;

        shortRing.fill (0.0f);
        shortIndex = 0;
        shortCount = 0;

        integratedCount = 0;
        integratedDirty = true;
        cachedIntegrated = -100.0f;

        momentaryLufs = -100.0f;
        shortLufs = -100.0f;
    }

    void process (const juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept
    {
        const int ch = juce::jmin (numChannels, channels);
        if (ch <= 0) return;

        for (int i = 0; i < numSamples; ++i)
        {
            double sum = 0.0;

            for (int c = 0; c < ch; ++c)
            {
                const double x = (double) buffer.getReadPointer (c)[i];
                const double s1 = shelf.process (x, shelfState[(size_t) c].data());
                const double y  = hpf.process (s1, hpfState[(size_t) c].data());
                sum += y * y;
            }

            accumSq += sum;

            if (++accumCount >= subBlockLength)
                finishSubBlock();
        }
    }

    /** Call once when the transport stops so that stale blocks do not pollute integrated. */
    void pause() { accumCount = 0; accumSq = 0.0; }

    float getMomentary() const noexcept  { return momentaryLufs; }
    float getShortTerm() const noexcept  { return shortLufs; }

    float getIntegrated() const
    {
        if (! integratedDirty)
            return cachedIntegrated;

        integratedDirty = false;
        cachedIntegrated = computeIntegrated();
        return cachedIntegrated;
    }

private:
    //==========================================================================
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

        double process (double x, double* z) const noexcept
        {
            const double y = b0 * x + z[0];
            z[0] = b1 * x - a1 * y + z[1];
            z[1] = b2 * x - a2 * y;
            return y;
        }
    };

    static Biquad makeHighShelf (double sr, double f0, double gainDb, double q)
    {
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / sr;
        const double cw = std::cos (w0);
        const double sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double sqrtA = std::sqrt (A);

        const double b0 =      A * ((A + 1.0) + (A - 1.0) * cw + 2.0 * sqrtA * alpha);
        const double b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
        const double b2 =      A * ((A + 1.0) + (A - 1.0) * cw - 2.0 * sqrtA * alpha);
        const double a0 =           (A + 1.0) - (A - 1.0) * cw + 2.0 * sqrtA * alpha;
        const double a1 =  2.0 *   ((A - 1.0) - (A + 1.0) * cw);
        const double a2 =           (A + 1.0) - (A - 1.0) * cw - 2.0 * sqrtA * alpha;

        Biquad b;
        b.b0 = b0 / a0; b.b1 = b1 / a0; b.b2 = b2 / a0;
        b.a1 = a1 / a0; b.a2 = a2 / a0;
        return b;
    }

    static Biquad makeHighPass (double sr, double f0, double q)
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / sr;
        const double cw = std::cos (w0);
        const double sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha;

        Biquad b;
        b.b0 =  (1.0 + cw) * 0.5 / a0;
        b.b1 = -(1.0 + cw)       / a0;
        b.b2 =  (1.0 + cw) * 0.5 / a0;
        b.a1 = -2.0 * cw         / a0;
        b.a2 =  (1.0 - alpha)    / a0;
        return b;
    }

    static float energyToLufs (double energy) noexcept
    {
        if (energy <= 1.0e-12) return -100.0f;
        return (float) (-0.691 + 10.0 * std::log10 (energy));
    }

    void finishSubBlock() noexcept
    {
        const double energy = accumSq / (double) juce::jmax (1, accumCount);
        accumSq = 0.0;
        accumCount = 0;

        // momentary: 4 sub-blocks = 400 ms
        momentaryRing[(size_t) momentaryIndex] = (float) energy;
        momentaryIndex = (momentaryIndex + 1) % (int) momentaryRing.size();
        momentaryCount = juce::jmin (momentaryCount + 1, (int) momentaryRing.size());

        if (momentaryCount == (int) momentaryRing.size())
        {
            double sum = 0.0;
            for (auto v : momentaryRing) sum += (double) v;
            momentaryLufs = energyToLufs (sum / (double) momentaryRing.size());
        }

        // short-term: 30 sub-blocks = 3 s
        shortRing[(size_t) shortIndex] = (float) energy;
        shortIndex = (shortIndex + 1) % (int) shortRing.size();
        shortCount = juce::jmin (shortCount + 1, (int) shortRing.size());

        if (shortCount == (int) shortRing.size())
        {
            double sum = 0.0;
            for (auto v : shortRing) sum += (double) v;
            shortLufs = energyToLufs (sum / (double) shortRing.size());
        }

        // integrated: every completed 400 ms window (100 ms hop)
        if (momentaryCount == (int) momentaryRing.size() && integratedCount < maxIntegratedBlocks)
        {
            double sum = 0.0;
            for (auto v : momentaryRing) sum += (double) v;

            // Fixed-size store: the UI thread reads this list while the audio thread
            // appends, so it must never reallocate.
            integratedBlocks[(size_t) integratedCount] = (float) (sum / (double) momentaryRing.size());
            ++integratedCount;
            integratedDirty = true;
        }
    }

    float computeIntegrated() const
    {
        const int total = juce::jlimit (0, maxIntegratedBlocks, integratedCount);
        if (total == 0) return -100.0f;

        // Absolute gate at -70 LUFS
        const double absGate = std::pow (10.0, (-70.0 + 0.691) / 10.0);

        double sum = 0.0;
        int n = 0;
        for (int i = 0; i < total; ++i)
        {
            const double z = (double) integratedBlocks[(size_t) i];
            if (z > absGate) { sum += z; ++n; }
        }

        if (n == 0) return -100.0f;

        const double relativeGate = (sum / (double) n) * std::pow (10.0, -10.0 / 10.0);

        double sumGated = 0.0;
        int nGated = 0;
        for (int i = 0; i < total; ++i)
        {
            const double z = (double) integratedBlocks[(size_t) i];
            if (z > absGate && z > relativeGate) { sumGated += z; ++nGated; }
        }

        if (nGated == 0) return -100.0f;

        return energyToLufs (sumGated / (double) nGated);
    }

    static constexpr int maxIntegratedBlocks = 24000; // 40 minutes at 100 ms hop

    double sampleRate = 48000.0;
    int channels = 2;
    int subBlockLength = 4800;

    Biquad shelf, hpf;
    std::array<std::array<double, 2>, 8> shelfState {};
    std::array<std::array<double, 2>, 8> hpfState {};

    double accumSq = 0.0;
    int accumCount = 0;

    std::array<float, 4>  momentaryRing {};
    std::array<float, 30> shortRing {};
    int momentaryIndex = 0, momentaryCount = 0;
    int shortIndex = 0, shortCount = 0;

    std::array<float, maxIntegratedBlocks> integratedBlocks {};
    int integratedCount = 0;
    mutable bool integratedDirty = true;
    mutable float cachedIntegrated = -100.0f;

    float momentaryLufs = -100.0f;
    float shortLufs = -100.0f;
};

} // namespace snipsnip
