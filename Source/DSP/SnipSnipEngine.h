#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

#include "LoudnessMeter.h"

namespace snipsnip
{

//==============================================================================
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept { return 20.0f * std::log10 (juce::jmax (g, 1.0e-9f)); }

/** 7th-order Pade approximation of tanh - ~1e-6 accurate over the useful range. */
inline float fastTanh (float x) noexcept
{
    const float x2  = x * x;
    const float num = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float den = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return num / den;
}

//==============================================================================
enum class ClipMode { clip = 0, limit, hybrid };

/** Everything the engine needs for one block. Filled from the APVTS on the audio thread. */
struct Settings
{
    int   mode          = 0;        // ClipMode
    float thresholdDb   = -6.0f;    // -36 .. 0
    float shapePct      = 25.0f;    // 0 = hard, 100 = soft
    float outputDb      = 0.0f;     // -18 .. +18
    float releaseMs     = 120.0f;   // limiter release
    float envelopePct   = 50.0f;    // hybrid transient/sustain split
    float mixPct        = 100.0f;
    float linkPct       = 100.0f;
    int   osIndex       = 2;        // log2 of the oversampling factor, 0..6
    bool  delta         = false;
    bool  safeClip      = true;
    bool  autoGain      = false;
    bool  dcFilter      = true;
    int   ditherBits    = 0;        // 0, 16, 24
};

struct MeterValues
{
    float inPeakDb   = -100.0f;
    float outPeakDb  = -100.0f;
    float truePeakDb = -100.0f;
    float grDb       = 0.0f;
    float dcOffset   = 0.0f;
    float lufsM      = -100.0f;
    float lufsS      = -100.0f;
    float lufsI      = -100.0f;
    float latencyMs  = 0.0f;
    bool  clipping   = false;
    float inRmsDb    = -100.0f;
    float outRmsDb   = -100.0f;
};

//==============================================================================
/** Lock-free scope history. Audio thread writes columns, UI thread reads them. */
class ScopeFeed
{
public:
    static constexpr int kColumns = 1024;

    struct Column
    {
        float inLo = 0.0f, inHi = 0.0f;
        float outLo = 0.0f, outHi = 0.0f;
    };

    void clear() noexcept
    {
        for (auto& c : columns) c = Column {};
        write.store (0, std::memory_order_relaxed);
        filled.store (0, std::memory_order_relaxed);
    }

    void push (const Column& c) noexcept
    {
        const auto w = write.load (std::memory_order_relaxed);
        columns[(size_t) w] = c;
        write.store ((w + 1) % kColumns, std::memory_order_release);

        const auto f = filled.load (std::memory_order_relaxed);
        if (f < kColumns)
            filled.store (f + 1, std::memory_order_relaxed);
    }

    /** Oldest-first snapshot. Returns how many columns were copied. */
    int snapshot (Column* dest, int maxColumns) const noexcept
    {
        const auto w = write.load (std::memory_order_acquire);
        const auto f = juce::jmin (filled.load (std::memory_order_relaxed), maxColumns);
        const int start = (w - f + kColumns) % kColumns;

        for (int i = 0; i < f; ++i)
            dest[i] = columns[(size_t) ((start + i) % kColumns)];

        return f;
    }

    int getFilled() const noexcept { return filled.load (std::memory_order_relaxed); }
    int getWritePosition() const noexcept { return write.load (std::memory_order_relaxed); }

private:
    std::array<Column, kColumns> columns {};
    std::atomic<int> write { 0 };
    std::atomic<int> filled { 0 };
};

//==============================================================================
/** One or two chained JUCE oversamplers, so 32x and 64x are available without
    leaning on the framework's 16x limit. */
class MultiOversampler
{
public:
    void prepare (int numChannels, int log2Factor, int maxBlockSize)
    {
        f1 = juce::jlimit (0, 4, log2Factor);
        f2 = juce::jlimit (0, 4, log2Factor - f1);

        stage1 = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numChannels, (size_t) f1,
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        stage1->initProcessing ((size_t) juce::jmax (1, maxBlockSize));

        if (f2 > 0)
        {
            stage2 = std::make_unique<juce::dsp::Oversampling<float>> (
                (size_t) numChannels, (size_t) f2,
                juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
            stage2->initProcessing ((size_t) juce::jmax (1, maxBlockSize << f1));
        }
        else
        {
            stage2.reset();
        }
    }

    void reset()
    {
        if (stage1 != nullptr) stage1->reset();
        if (stage2 != nullptr) stage2->reset();
    }

    double getLatencyInSamples() const
    {
        if (stage1 == nullptr) return 0.0;
        double l = (double) stage1->getLatencyInSamples();
        if (stage2 != nullptr)
            l += (double) stage2->getLatencyInSamples() / (double) (1 << f1);
        return l;
    }

    juce::dsp::AudioBlock<float> processSamplesUp (const juce::dsp::AudioBlock<const float>& in)
    {
        up1 = stage1->processSamplesUp (in);
        if (stage2 != nullptr)
            return stage2->processSamplesUp (up1);
        return up1;
    }

    void processSamplesDown (juce::dsp::AudioBlock<float>& out)
    {
        if (stage2 != nullptr)
            stage2->processSamplesDown (up1);
        stage1->processSamplesDown (out);
    }

private:
    std::unique_ptr<juce::dsp::Oversampling<float>> stage1, stage2;
    juce::dsp::AudioBlock<float> up1;
    int f1 = 0, f2 = 0;
};

//==============================================================================
/**
    SNIPSNIP engine.

    Clip   - threshold/shape clipper, the classic "push the converter" sound.
    Limit  - lookahead brickwall limiter at the threshold.
    Hybrid - transients are clipped, sustain is left for the limiter, split by a
             fast/slow envelope pair (the ENVELOPE control).

    Clipping and limiting both run inside the oversampled domain, and the reported
    latency is exact, so the dry path stays sample-aligned for mix and delta.
*/
class Engine
{
public:
    static constexpr int kMaxChannels = 8;
    static constexpr int kNumOsSteps  = 8;   // 1x .. 128x
    static constexpr double kLookaheadMs = 2.0;
    static constexpr double kGuardLookaheadMs = 1.5;
    static constexpr double kSafeClipMarginDb = 0.05;

    //==========================================================================
    void prepare (double newSampleRate, int maxBlockSize, int numChannels)
    {
        sampleRate = newSampleRate;
        maxBlock   = juce::jmax (1, maxBlockSize);
        channels   = juce::jlimit (1, kMaxChannels, numChannels);

        for (int step = 0; step < kNumOsSteps; ++step)
            oversamplers[(size_t) step] = std::make_unique<MultiOversampler>();

        for (int step = 1; step < kNumOsSteps; ++step)
            oversamplers[(size_t) step]->prepare (channels, step, maxBlock);

        dryRingSize = juce::jmax (16, maxBlock + 4096);
        for (auto& ring : dryRing)
            ring.assign ((size_t) dryRingSize, 0.0f);

        dryScratch.setSize (channels, maxBlock, false, false, true);

        dcState.fill (0.0f);
        hybridState.fill ({});

        thrSm = dbToGain (-6.0f);
        kneeSm = 0.25f;
        ceilSm = thrSm;
        outGainSm = 1.0f;
        autoGainSmDb = 0.0f;
        inRmsSm = outRmsSm = 0.0f;
        primePending = true;

        lastOsIndex = -1;
        reset();
        updateLatency (2);
    }

    void reset()
    {
        for (auto& os : oversamplers)
            if (os != nullptr) os->reset();

        for (auto& ring : dryRing)
            std::fill (ring.begin(), ring.end(), 0.0f);

        dryWrite = 0;
        dcState.fill (0.0f);
        hybridState.fill ({});

        limiter.reset();
        guard.reset();
        dryScratch.clear();
        loudness.reset();
        scope.clear();
        primePending = true;

        inPeakDb = outPeakDb = truePeakDb = -100.0f;
        grDb = 0.0f;
        inRmsDb = outRmsDb = -100.0f;
        clipHappened = false;
        dcOffsetState = 0.0f;
        resetScopeAccum();
        scopeCounter = 0;
        osPeak = preOsPeak = postOsPeak = 0.0f;
    }

    //==========================================================================
    void process (juce::AudioBuffer<float>& buffer, int numChannels, const Settings& s)
    {
        const int n  = buffer.getNumSamples();
        const int ch = juce::jmin (numChannels, channels);

        if (n <= 0 || ch <= 0 || n > maxBlock)
            return;

        const int osIndex  = juce::jlimit (0, kNumOsSteps - 1, s.osIndex);
        const bool useOs   = osIndex > 0 && ch == channels;

        if (useOs && osIndex != lastOsIndex)
        {
            lastOsIndex = osIndex;
            updateLatency (osIndex);
        }
        else if (! useOs && lastOsIndex != 0)
        {
            lastOsIndex = 0;
            updateLatency (0);
        }

        preOsPeak = postOsPeak = osPeak = 0.0f;
        clipHappened = false;

        if (primePending)
        {
            const float thrT = juce::jlimit (1.0e-4f, 1.0f, dbToGain (s.thresholdDb));
            thrSm  = thrT;
            kneeSm = juce::jmap (juce::jlimit (0.0f, 100.0f, s.shapePct), 0.0f, 100.0f, 0.012f, 1.0f);
            ceilSm = thrT * (s.safeClip ? dbToGain ((float) -kSafeClipMarginDb) : 1.0f);
            outGainSm = dbToGain (s.outputDb);
            autoGainSmDb = 0.0f;
            inRmsSm = outRmsSm = 0.0f;
            primePending = false;
        }

        const int dryDelay = latencySamples;

        // -- input metering -------------------------------------------------------
        float inBlockPeak = 0.0f;
        double inSq = 0.0;
        for (int c = 0; c < ch; ++c)
        {
            const auto* p = buffer.getReadPointer (c);
            for (int i = 0; i < n; ++i)
            {
                const float v = p[i];
                inBlockPeak = juce::jmax (inBlockPeak, std::abs (v));
                inSq += (double) v * (double) v;
            }
        }

        // -- DC blocker -----------------------------------------------------------
        if (s.dcFilter)
        {
            const float r = 1.0f - (float) (juce::MathConstants<double>::twoPi * 5.0 / sampleRate);
            for (int c = 0; c < ch; ++c)
            {
                auto* p = buffer.getWritePointer (c);
                float z = dcState[(size_t) c];
                float prevIn = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float x = p[i];
                    const float y = x - prevIn + r * z;
                    prevIn = x;
                    z = y;
                    p[i] = y;
                }
                dcState[(size_t) c] = (std::abs (z) < 1.0e-15f) ? 0.0f : z;
            }
        }

        // -- dry history ----------------------------------------------------------
        const int rs = dryRingSize;
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < ch; ++c)
                dryRing[(size_t) c][(size_t) dryWrite] = buffer.getReadPointer (c)[i];

            int readPos = dryWrite - dryDelay;
            while (readPos < 0) readPos += rs;

            for (int c = 0; c < ch; ++c)
                dryScratch.getWritePointer (c)[i] = dryRing[(size_t) c][(size_t) readPos];

            dryWrite = (dryWrite + 1) % rs;
        }

        // -- oversampled processing ----------------------------------------------
        if (useOs)
        {
            auto* os = oversamplers[(size_t) osIndex].get();
            const float osFactor = (float) (1 << osIndex);

            const float* inPtrs[kMaxChannels];
            for (int c = 0; c < ch; ++c) inPtrs[c] = buffer.getReadPointer (c);

            juce::dsp::AudioBlock<const float> inBlock (inPtrs, (size_t) ch, (size_t) n);
            auto osBlock = os->processSamplesUp (inBlock);

            processOversampled (osBlock, s, (double) osFactor);

            float* outPtrs[kMaxChannels];
            for (int c = 0; c < ch; ++c) outPtrs[c] = buffer.getWritePointer (c);

            juce::dsp::AudioBlock<float> outBlock (outPtrs, (size_t) ch, (size_t) n);
            os->processSamplesDown (outBlock);
        }
        else
        {
            float* ptrs[kMaxChannels];
            for (int c = 0; c < ch; ++c) ptrs[c] = buffer.getWritePointer (c);
            juce::dsp::AudioBlock<float> block (ptrs, (size_t) ch, (size_t) n);
            processOversampled (block, s, 1.0);
        }

        // -- true-peak guard ------------------------------------------------------
        // The polyphase down-sampler rings slightly after hard clipping, so a short
        // base-rate lookahead stage keeps the ceiling honest against the DAW output.
        {
            const float ceil = juce::jmin (1.0f, ceilSm);
            const float rel  = 1.0f - std::exp (-1.0f / (float) juce::jmax (1.0, sampleRate * (double) s.releaseMs * 0.001));

            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < ch; ++c)
                    guard.push (c, buffer.getReadPointer (c)[i]);

                guard.updateGain (ceil, rel);

                const float g = guard.getGain();
                for (int c = 0; c < ch; ++c)
                    buffer.getWritePointer (c)[i] = guard.read (c) * g;
            }

            guard.endBlock();
        }

        // -- wet RMS for auto gain ------------------------------------------------
        double wetSq = 0.0;
        for (int c = 0; c < ch; ++c)
        {
            const auto* p = buffer.getReadPointer (c);
            for (int i = 0; i < n; ++i) wetSq += (double) p[i] * (double) p[i];
        }

        const double totalSamples = (double) juce::jmax (1, n * ch);
        const float inBlockRms  = std::sqrt ((float) (inSq / totalSamples));
        const float wetBlockRms = std::sqrt ((float) (wetSq / totalSamples));

        const float blockCoef = 1.0f - std::exp (-(float) n / (float) (sampleRate * 0.35));
        const float trackCoef = (s.autoGain && ! s.delta) ? blockCoef : blockCoef * 0.25f;

        inRmsSm  += (inBlockRms  - inRmsSm)  * trackCoef;
        outRmsSm += (wetBlockRms - outRmsSm) * trackCoef;

        const float autoTargetDb = (s.autoGain && ! s.delta)
            ? juce::jlimit (-18.0f, 18.0f, gainToDb (inRmsSm) - gainToDb (outRmsSm))
            : 0.0f;

        autoGainSmDb += (autoTargetDb - autoGainSmDb)
                        * (1.0f - std::exp (-(float) n / (float) (sampleRate * 0.15)));

        // -- mix / delta / gain / dither -----------------------------------------
        const float mix = juce::jlimit (0.0f, 1.0f, s.mixPct * 0.01f);
        outGainSm += (dbToGain (s.outputDb) - outGainSm)
                     * (1.0f - std::exp (-(float) n / (float) (sampleRate * 0.02)));

        const float master = outGainSm * dbToGain (autoGainSmDb);
        const float ditherScale = s.ditherBits == 16 ? (1.0f / 32768.0f)
                                : s.ditherBits == 24 ? (1.0f / 8388608.0f)
                                : 0.0f;

        double dcSum = 0.0;
        double outSq = 0.0;
        float  outBlockPeak = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < ch; ++c)
            {
                const float wet = buffer.getReadPointer (c)[i];
                const float dry = dryScratch.getReadPointer (c)[i];

                float v = s.delta ? (wet - dry)
                                  : (dry + (wet - dry) * mix);

                v *= master;

                if (ditherScale > 0.0f)
                    v += (nextRandom() - nextRandom()) * ditherScale;

                if (! std::isfinite (v)) v = 0.0f;

                v = juce::jlimit (-1.0f, 1.0f, v);
                buffer.getWritePointer (c)[i] = v;

                outSq += (double) v * (double) v;
                dcSum += (double) v;
                outBlockPeak = juce::jmax (outBlockPeak, std::abs (v));
            }
        }

        feedScope (buffer, dryScratch, ch, n);

        // -- meters ---------------------------------------------------------------
        const float outRms = std::sqrt ((float) (outSq / totalSamples));

        inPeakDb   = juce::jmax (inPeakDb  - 0.75f, gainToDb (inBlockPeak));
        outPeakDb  = juce::jmax (outPeakDb - 0.75f, gainToDb (outBlockPeak));
        truePeakDb = gainToDb (osPeak) + gainToDb (master);
        grDb = (preOsPeak > 0.0f && postOsPeak > 0.0f)
                 ? juce::jmax (0.0f, gainToDb (preOsPeak / postOsPeak))
                 : 0.0f;

        dcOffset = (float) (dcSum / totalSamples);
        inRmsDb  = gainToDb (inBlockRms);
        outRmsDb = gainToDb (outRms);

        clipping.store (clipHappened || limiter.getLastReductionDb() > 0.05f,
                        std::memory_order_relaxed);

        loudness.process (buffer, ch, n);
    }

    //==========================================================================
    const MeterValues& getMeters() const noexcept
    {
        auto& m = metersCache;
        m.inPeakDb   = inPeakDb;
        m.outPeakDb  = outPeakDb;
        m.truePeakDb = truePeakDb;
        m.grDb       = grDb;
        m.dcOffset   = dcOffset;
        m.lufsM      = loudness.getMomentary();
        m.lufsS      = loudness.getShortTerm();
        m.lufsI      = loudness.getIntegrated();
        m.latencyMs  = (float) (latencySamples * 1000.0 / juce::jmax (1.0, sampleRate));
        m.clipping   = clipping.load (std::memory_order_relaxed);
        m.inRmsDb    = inRmsDb;
        m.outRmsDb   = outRmsDb;
        return m;
    }

    ScopeFeed& getScope() noexcept { return scope; }
    LoudnessMeter& getLoudness() noexcept { return loudness; }
    double getLatencySamples() const noexcept { return (double) latencySamples; }
    double getSampleRate() const noexcept { return sampleRate; }

    void resetIntegratedLoudness() { loudness.reset(); }

private:
    //==========================================================================
    struct HybridChannel { float fast = 0.0f, slow = 0.0f; };

    struct LimiterChannel
    {
        std::vector<float> delay;
        std::vector<float> mags;
        std::vector<long long> index;
        int dqHead = 0, dqCount = 0, dqCap = 1;
        long long pos = 0;
        int delayWrite = 0;
    };

    class Limiter
    {
    public:
        void prepare (double osSampleRate, int numChans, double lookaheadMs)
        {
            lookahead = juce::jmax (1, (int) std::lround (lookaheadMs * osSampleRate / 1000.0));
            cap = lookahead + 2;

            states.assign ((size_t) juce::jmax (1, numChans), LimiterChannel {});

            for (auto& s : states)
            {
                s.delay.assign ((size_t) lookahead, 0.0f);
                s.mags.assign ((size_t) lookahead, 0.0f);
                s.index.assign ((size_t) cap, 0);
                s.dqCap = cap;
                s.dqHead = s.dqCount = 0;
                s.pos = 0;
                s.delayWrite = 0;
            }

            reset();
        }

        void reset()
        {
            for (auto& s : states)
            {
                std::fill (s.delay.begin(), s.delay.end(), 0.0f);
                std::fill (s.mags.begin(), s.mags.end(), 0.0f);
                std::fill (s.index.begin(), s.index.end(), 0);
                s.dqHead = s.dqCount = 0;
                s.pos = 0;
                s.delayWrite = 0;
            }
            gain = minGain = 1.0f;
            lastReductionDb = 0.0f;
        }

        void push (int c, float x)
        {
            auto& s = states[(size_t) c];
            const float v = std::abs (x);
            const long long p = s.pos;

            while (s.dqCount > 0)
            {
                const int back = (s.dqHead + s.dqCount - 1) % cap;
                const long long idx = s.index[(size_t) back];
                if (s.mags[(size_t) (idx % lookahead)] <= v) --s.dqCount;
                else break;
            }

            s.index[(size_t) ((s.dqHead + s.dqCount) % cap)] = p;
            ++s.dqCount;
            s.mags[(size_t) (p % lookahead)] = v;

            const long long oldest = p - lookahead + 1;
            while (s.dqCount > 0 && s.index[(size_t) s.dqHead] < oldest)
            {
                s.dqHead = (s.dqHead + 1) % cap;
                --s.dqCount;
            }

            ++s.pos;
            s.delay[(size_t) s.delayWrite] = x;
        }

        void updateGain (float ceiling, float releaseCoef)
        {
            float mag = 0.0f;
            for (size_t c = 0; c < states.size(); ++c)
                mag = juce::jmax (mag, windowMax ((int) c));

            const float target = juce::jmin (1.0f, ceiling / juce::jmax (1.0e-9f, mag));

            if (target < gain) gain = target;
            else               gain += (target - gain) * releaseCoef;

            gain = juce::jlimit (0.0f, 1.0f, gain);
            minGain = juce::jmin (minGain, gain);
        }

        float read (int c)
        {
            auto& s = states[(size_t) c];
            const float v = s.delay[(size_t) s.delayWrite];
            s.delayWrite = (s.delayWrite + 1) % lookahead;
            return v;
        }

        void endBlock()
        {
            lastReductionDb = gainToDb (1.0f / juce::jmax (1.0e-6f, minGain));
            minGain = 1.0f;
        }

        float getLastReductionDb() const noexcept { return lastReductionDb; }
        float getGain() const noexcept { return gain; }

    private:
        float windowMax (int c) const
        {
            const auto& s = states[(size_t) c];
            if (s.dqCount <= 0) return 0.0f;
            return s.mags[(size_t) (s.index[(size_t) s.dqHead] % lookahead)];
        }

        std::vector<LimiterChannel> states;
        int lookahead = 64, cap = 66;
        float gain = 1.0f, minGain = 1.0f, lastReductionDb = 0.0f;
    };

    //==========================================================================
    void updateLatency (int osIndex)
    {
        const int osFactor = 1 << osIndex;
        const double osLat = (osIndex == 0 || oversamplers[(size_t) osIndex] == nullptr)
                               ? 0.0 : oversamplers[(size_t) osIndex]->getLatencyInSamples();
        const int look = (int) std::lround (kLookaheadMs * sampleRate / 1000.0);
        const int guardLook = (int) std::lround (kGuardLookaheadMs * sampleRate / 1000.0);

        latencySamples = (int) std::lround (osLat) + look + guardLook;

        limiter.prepare (sampleRate * (double) osFactor, channels, kLookaheadMs);
        limiter.reset();

        guard.prepare (sampleRate, channels, kGuardLookaheadMs);
        guard.reset();
    }

    //==========================================================================
    void processOversampled (juce::dsp::AudioBlock<float>& block, const Settings& s, double osFactor)
    {
        const int n  = (int) block.getNumSamples();
        const int ch = (int) block.getNumChannels();

        if (n <= 0 || ch <= 0) return;

        const double osRate = sampleRate * osFactor;

        float* p[kMaxChannels];
        for (int c = 0; c < ch; ++c)
            p[c] = block.getChannelPointer ((size_t) c);

        const float thrTarget  = juce::jlimit (1.0e-4f, 1.0f, dbToGain (s.thresholdDb));
        const float kneeTarget = juce::jmap (juce::jlimit (0.0f, 100.0f, s.shapePct), 0.0f, 100.0f, 0.012f, 1.0f);
        const float ceilTarget = thrTarget * (s.safeClip ? dbToGain ((float) -kSafeClipMarginDb) : 1.0f);

        const float smoothCoef = 1.0f - std::exp (-1.0f / (float) juce::jmax (1.0, osRate * 0.012));
        const ClipMode mode = (ClipMode) juce::jlimit (0, 2, s.mode);

        const float releaseCoef = 1.0f - std::exp (-1.0f / (float) juce::jmax (1.0, osRate * (double) s.releaseMs * 0.001));
        const float envMs = juce::jmap (juce::jlimit (0.0f, 100.0f, s.envelopePct), 0.0f, 100.0f, 25.0f, 650.0f);
        const float slowAtkCoef = 1.0f - std::exp (-1.0f / (float) juce::jmax (1.0, osRate * 0.015));
        const float slowRelCoef = 1.0f - std::exp (-1.0f / (float) juce::jmax (1.0, osRate * (double) envMs * 0.001));
        const float fastRelCoef = 1.0f - std::exp (-1.0f / (float) juce::jmax (1.0, osRate * 0.0015));

        const float link = juce::jlimit (0.0f, 1.0f, s.linkPct * 0.01f);

        float blockPeak = 0.0f;
        float blockPrePeak = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            thrSm  += (thrTarget  - thrSm)  * smoothCoef;
            kneeSm += (kneeTarget - kneeSm) * smoothCoef;
            ceilSm += (ceilTarget - ceilSm) * smoothCoef;

            const float thr   = thrSm;
            const float knee  = kneeSm;
            const float lin   = thr * (1.0f - knee);
            const float denom = juce::jmax (1.0e-9f, thr * knee);
            const float ceil  = juce::jmin (1.0f, ceilSm);

            if (mode == ClipMode::hybrid)
            {
                // Phase 1: transient / sustain weight per channel.
                for (int c = 0; c < ch; ++c)
                {
                    const float a = std::abs (p[c][i]);
                    auto& env = hybridState[(size_t) c];

                    env.fast = a > env.fast ? a : env.fast + (a - env.fast) * fastRelCoef;
                    env.slow = a > env.slow ? env.slow + (a - env.slow) * slowAtkCoef
                                            : env.slow + (a - env.slow) * slowRelCoef;

                    const float transient = (env.fast - env.slow) / juce::jmax (env.fast, 1.0e-6f);
                    hybridWeight[(size_t) c] = juce::jlimit (0.0f, 1.0f, transient * 2.0f);
                }

                if (ch > 1 && link > 0.0f)
                {
                    float wMax = 0.0f;
                    for (int c = 0; c < ch; ++c) wMax = juce::jmax (wMax, hybridWeight[(size_t) c]);
                    for (int c = 0; c < ch; ++c)
                        hybridWeight[(size_t) c] = link * wMax + (1.0f - link) * hybridWeight[(size_t) c];
                }

                // Phase 2: blend the clipped transient with the untouched sustain.
                for (int c = 0; c < ch; ++c)
                {
                    const float x = p[c][i];
                    const float a = std::abs (x);
                    const float w = hybridWeight[(size_t) c];
                    blockPrePeak = juce::jmax (blockPrePeak, a);

                    const float clipped = shapeSample (x, a, thr, lin, denom, knee);
                    p[c][i] = clipped * w + x * (1.0f - w);
                }
            }
            else
            {
                for (int c = 0; c < ch; ++c)
                {
                    const float x = p[c][i];
                    const float a = std::abs (x);
                    blockPrePeak = juce::jmax (blockPrePeak, a);
                    p[c][i] = (mode == ClipMode::clip) ? shapeSample (x, a, thr, lin, denom, knee) : x;
                }
            }

            // ---- lookahead limiter
            for (int c = 0; c < ch; ++c)
                limiter.push (c, p[c][i]);

            limiter.updateGain (ceil, releaseCoef);

            const float g = limiter.getGain();
            for (int c = 0; c < ch; ++c)
            {
                const float y = limiter.read (c) * g;
                p[c][i] = y;
                blockPeak = juce::jmax (blockPeak, std::abs (y));
            }
        }

        preOsPeak  = juce::jmax (preOsPeak, blockPrePeak);
        postOsPeak = juce::jmax (postOsPeak, blockPeak);
        osPeak     = juce::jmax (osPeak, blockPeak);

        if (blockPrePeak > juce::jmin (1.0f, ceilSm) * 1.0001f)
            clipHappened = true;

        limiter.endBlock();
    }

    static float shapeSample (float x, float a, float thr, float lin,
                              float denom, float knee) noexcept
    {
        if (a <= lin) return x;

        const float t = (a - lin) / denom;
        const float shaped = thr * ((1.0f - knee) + knee * fastTanh (t));
        return x < 0.0f ? -shaped : shaped;
    }

    //==========================================================================
    void feedScope (const juce::AudioBuffer<float>& out, const juce::AudioBuffer<float>& dry,
                    int ch, int n) noexcept
    {
        const int samplesPerColumn = juce::jmax (1, (int) std::lround (sampleRate / 150.0));

        for (int i = 0; i < n; ++i)
        {
            float in = 0.0f, outv = 0.0f;
            for (int c = 0; c < ch; ++c)
            {
                in   += dry.getReadPointer (c)[i];
                outv += out.getReadPointer (c)[i];
            }
            in   /= (float) ch;
            outv /= (float) ch;

            scopeAccumMinIn  = juce::jmin (scopeAccumMinIn,  in);
            scopeAccumMaxIn  = juce::jmax (scopeAccumMaxIn,  in);
            scopeAccumMinOut = juce::jmin (scopeAccumMinOut, outv);
            scopeAccumMaxOut = juce::jmax (scopeAccumMaxOut, outv);

            if (++scopeCounter >= samplesPerColumn)
            {
                ScopeFeed::Column col;
                col.inLo   = scopeAccumMinIn;
                col.inHi   = scopeAccumMaxIn;
                col.outLo  = scopeAccumMinOut;
                col.outHi  = scopeAccumMaxOut;
                scope.push (col);

                resetScopeAccum();
                scopeCounter = 0;
            }
        }
    }

    void resetScopeAccum() noexcept
    {
        scopeAccumMinIn = scopeAccumMinOut = 1.0f;
        scopeAccumMaxIn = scopeAccumMaxOut = -1.0f;
    }

    float nextRandom() noexcept
    {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return (float) (int32_t) rngState * (0.5f / 2147483648.0f);
    }

    //==========================================================================
    double sampleRate = 48000.0;
    int maxBlock = 512;
    int channels = 2;
    int latencySamples = 0;
    int lastOsIndex = -1;

    std::array<std::unique_ptr<MultiOversampler>, kNumOsSteps> oversamplers;
    std::array<std::vector<float>, kMaxChannels> dryRing;
    int dryRingSize = 4096;
    int dryWrite = 0;

    juce::AudioBuffer<float> dryScratch;
    std::array<float, kMaxChannels> dcState {};
    std::array<HybridChannel, kMaxChannels> hybridState {};
    std::array<float, kMaxChannels> hybridWeight {};

    Limiter limiter;
    Limiter guard;
    LoudnessMeter loudness;
    ScopeFeed scope;

    float thrSm = 0.5f, kneeSm = 0.25f, ceilSm = 0.5f, outGainSm = 1.0f, autoGainSmDb = 0.0f;
    float inRmsSm = 0.0f, outRmsSm = 0.0f;

    float inPeakDb = -100.0f, outPeakDb = -100.0f, truePeakDb = -100.0f, grDb = 0.0f;
    float dcOffset = 0.0f, inRmsDb = -100.0f, outRmsDb = -100.0f, dcOffsetState = 0.0f;
    float osPeak = 0.0f, preOsPeak = 0.0f, postOsPeak = 0.0f;
    std::atomic<bool> clipping { false };
    bool clipHappened = false;
    bool primePending = true;

    float scopeAccumMinIn = 1.0f, scopeAccumMaxIn = -1.0f;
    float scopeAccumMinOut = 1.0f, scopeAccumMaxOut = -1.0f;
    int scopeCounter = 0;

    uint32_t rngState = 0x9E3779B9u;
    mutable MeterValues metersCache;
};

} // namespace snipsnip
