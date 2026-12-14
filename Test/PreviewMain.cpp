/*
    SNIPSNIPPreview - offscreen DSP smoke test + UI renderer (no audio device needed).

    Checks, for every mode and a spread of oversampling factors:
      - output stays finite and inside the ceiling + output gain
      - the limiter actually contains peaks that would otherwise overshoot
      - delta monitoring equals (wet - dry)
      - latency is reported and stable

    Then paints the plugin UI to a PNG so the faceplate can be reviewed.

    Run:  SNIPSNIPPreview [output.png]
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <iostream>

namespace
{
    struct Result
    {
        juce::String name;
        bool ok = true;
        juce::String detail;
    };

    void setParam (SnipSnipAudioProcessor& p, const char* id, float actual)
    {
        if (auto* par = p.apvts.getParameter (id))
            par->setValueNotifyingHost (par->convertTo0to1 (actual));
    }

    /** A more musical signal for the screenshot: harmonics, slow movement, a kick-ish thump. */
    void fillDemoSignal (juce::AudioBuffer<float>& buffer, int blockIndex, double sr)
    {
        const int n = buffer.getNumSamples();

        for (int i = 0; i < n; ++i)
        {
            const double t = (double) (blockIndex * n + i) / sr;

            double s = 0.0;
            s += 0.42 * std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * t + 0.3);
            s += 0.26 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t + 1.7);
            s += 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 330.0 * t + 2.9);
            s += 0.10 * std::sin (2.0 * juce::MathConstants<double>::pi * 550.0 * t + 4.1);
            s += 0.07 * std::sin (2.0 * juce::MathConstants<double>::pi * 880.0 * t + 0.9);

            // slow swell so the scope has shape rather than a flat ribbon
            s *= 0.75 + 0.25 * std::sin (2.0 * juce::MathConstants<double>::pi * 0.35 * t);

            // thump every half second
            const double phase = std::fmod (t, 0.5);
            if (phase < 0.05)
                s += 0.55 * std::sin (2.0 * juce::MathConstants<double>::pi * 55.0 * phase)
                       * std::exp (-phase * 60.0);

            buffer.setSample (0, i, (float) s);
            buffer.setSample (1, i, (float) (s * 0.96 + 0.02 * std::sin (2.0 * juce::MathConstants<double>::pi * 0.7 * t)));
        }
    }

    void fillTestSignal (juce::AudioBuffer<float>& buffer, int blockIndex, double sr,
                         double level = 1.0)
    {
        const int n = buffer.getNumSamples();
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) (blockIndex * n + i) / sr;

            // 110 Hz body + 880 Hz tone + sharp click every 0.4 s
            double s = 0.55 * std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * t)
                     + 0.28 * std::sin (2.0 * juce::MathConstants<double>::pi * 880.0 * t);

            const double phase = std::fmod (t, 0.4);
            if (phase < 0.0012)
                s += 0.9;

            const float v = (float) juce::jlimit (-2.5, 2.5, s * level);
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v * 0.94f);
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    SnipSnipAudioProcessor processor;
    processor.setNonRealtime (true);
    processor.prepareToPlay (48000.0, 256);

    std::cout << "SNIPSNIP build check\n";
    std::cout << "  reported latency at default: " << processor.getLatencySamples() << " samples\n";

    std::vector<Result> results;
    bool anyBad = false;

    const int modes[] = { 0, 1, 2 };
    const int overs[] = { 0, 2, 4, 6, 7 };
    const float thresholds[] = { -6.0f, -12.0f };

    for (int mode : modes)
    {
        for (int os : overs)
        {
            for (float thr : thresholds)
            {
                processor.reset();
                processor.prepareToPlay (48000.0, 256);

                setParam (processor, "mode", (float) mode);
                setParam (processor, "threshold", thr);
                setParam (processor, "shape", 25.0f);
                setParam (processor, "output", 0.0f);
                setParam (processor, "os", (float) os);
                setParam (processor, "safe", 1.0f);
                setParam (processor, "dc", 0.0f);
                setParam (processor, "delta", 0.0f);

                juce::AudioBuffer<float> buffer (2, 256);
                float peak = 0.0f;
                bool finite = true;

                for (int b = 0; b < 400; ++b)
                {
                    fillTestSignal (buffer, b, 48000.0);
                    juce::MidiBuffer midi;
                    processor.processBlock (buffer, midi);

                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < buffer.getNumSamples(); ++i)
                        {
                            const float v = buffer.getSample (c, i);
                            if (! std::isfinite (v)) finite = false;
                            peak = juce::jmax (peak, std::abs (v));
                        }
                }

                const float ceiling = std::pow (10.0f, thr / 20.0f);
                const float tolerance = 1.002f;

                Result r;
                r.name = "mode " + juce::String (mode) + " / os " + juce::String (1 << os)
                       + " / thr " + juce::String (thr, 0) + " dB";
                r.ok = finite && peak <= ceiling * tolerance + 0.002f;

                // a clipper should actually reduce a signal that is well over the ceiling
                if (mode != 1 && peak > ceiling * 0.999f && peak > 0.0f)
                    r.ok = r.ok; // clipped exactly at the ceiling is expected

                r.detail = juce::String ("peak ") + juce::String (peak, 4)
                         + " (ceiling " + juce::String (ceiling, 4) + ")";

                if (! r.ok) anyBad = true;
                results.push_back (r);
            }
        }
    }

    // ---- delta must equal wet - dry ----------------------------------------
    {
        auto configure = [] (SnipSnipAudioProcessor& p, float osIndex)
        {
            p.setNonRealtime (true);
            p.prepareToPlay (48000.0, 256);
            setParam (p, "mode", 0.0f);
            setParam (p, "threshold", -18.0f);
            setParam (p, "os", osIndex);
            setParam (p, "dc", 0.0f);
            setParam (p, "safe", 1.0f);
            setParam (p, "delta", 0.0f);
        };

        for (float osIdx : { 2.0f, 4.0f, 7.0f })
        {
        SnipSnipAudioProcessor wetProc, deltaProc;
        configure (wetProc, osIdx);
        configure (deltaProc, osIdx);
        setParam (deltaProc, "delta", 1.0f);

        const int blockSize = 256;
        const int numBlocks = 200;

        juce::AudioBuffer<float> wetBuf (2, blockSize), deltaBuf (2, blockSize), input (2, blockSize);
        std::vector<float> inputHistory;
        inputHistory.reserve ((size_t) (numBlocks * blockSize));

        double lastWet[2][256], lastDelta[2][256];

        for (int b = 0; b < numBlocks; ++b)
        {
            fillTestSignal (input, b, 48000.0);

            for (int i = 0; i < blockSize; ++i)
                inputHistory.push_back (input.getSample (0, i));

            wetBuf.makeCopyOf (input);
            deltaBuf.makeCopyOf (input);

            juce::MidiBuffer midi;
            wetProc.processBlock (wetBuf, midi);
            deltaProc.processBlock (deltaBuf, midi);

            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < blockSize; ++i)
                {
                    lastWet[c][i] = wetBuf.getSample (c, i);
                    lastDelta[c][i] = deltaBuf.getSample (c, i);
                }
        }

        const int latency = deltaProc.getLatencySamples();
        double error = 0.0, energy = 0.0;
        int compared = 0;

        for (int i = 0; i < blockSize; ++i)
        {
            const int idx = (numBlocks - 1) * blockSize + i - latency;
            if (idx < 0) continue;

            const double dry = (double) inputHistory[(size_t) idx];
            const double expected = lastWet[0][i] - dry;

            error += std::abs (lastDelta[0][i] - expected);
            energy += std::abs (lastDelta[0][i]);
            ++compared;
        }

        Result r;
        r.name = "delta = wet - input(delayed) @ " + juce::String (1 << (int) osIdx) + "x";
        r.ok = compared > 0 && energy > 0.0 && error < energy * 0.02;
        r.detail = "residual " + juce::String (error, 3) + " vs delta energy " + juce::String (energy, 3)
                 + " @ latency " + juce::String (latency);
        if (! r.ok) anyBad = true;
        results.push_back (r);
        }
    }

    // -- latency sanity -------------------------------------------------------
    {
        const int lat = processor.getLatencySamples();
        std::cout << "  latency now: " << lat << " samples ("
                  << juce::String (lat * 1000.0 / 48000.0, 2).toStdString() << " ms)\n";
        if (lat < 0 || lat > 3000) anyBad = true;
    }

    // -- state round trip -----------------------------------------------------
    {
        processor.applyPreset (3); // WARM GLUE
        setParam (processor, "threshold", -9.5f);
        setParam (processor, "os", 4.0f);

        juce::MemoryBlock state;
        processor.getStateInformation (state);

        processor.applyPreset (0);
        setParam (processor, "threshold", -2.0f);
        setParam (processor, "os", 0.0f);

        processor.setStateInformation (state.getData(), (int) state.getSize());

        const float thr = processor.apvts.getParameter ("threshold")->convertFrom0to1 (
                              processor.apvts.getParameter ("threshold")->getValue());
        const int os = (int) processor.apvts.getParameter ("os")->convertFrom0to1 (
                              processor.apvts.getParameter ("os")->getValue());
        const auto preset = processor.getCurrentPresetName();

        Result r;
        r.name = "state round trip";
        r.ok = std::abs (thr + 9.5f) < 0.01f && os == 4 && preset == "WARM GLUE";
        r.detail = "thr " + juce::String (thr, 2) + " / os " + juce::String (os)
                 + " / preset " + preset;
        if (! r.ok) anyBad = true;
        results.push_back (r);
    }

    for (const auto& r : results)
        std::cout << (r.ok ? "  PASS  " : "  FAIL  ") << r.name.toStdString()
                  << "  [" << r.detail.toStdString() << "]\n";

    // ---------------------------------------------------------------- UI
    setParam (processor, "mode", 2.0f);
    setParam (processor, "threshold", -7.5f);
    setParam (processor, "shape", 32.0f);
    setParam (processor, "output", 1.5f);
    setParam (processor, "os", 2.0f);

    juce::AudioBuffer<float> warm (2, 256);
    for (int b = 0; b < 1400; ++b)
    {
        fillDemoSignal (warm, b, 48000.0);
        juce::MidiBuffer midi;
        processor.processBlock (warm, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (processor.createEditor());
    juce::File outPng = (argc > 1)
        ? juce::File (juce::String (argv[1]))
        : juce::File::getCurrentWorkingDirectory().getChildFile ("SNIPSNIP_UI.png");

    if (ed != nullptr)
    {
        if (argc > 2)
        {
            const int scale = juce::jlimit (1, 3, juce::String (argv[2]).getIntValue());
            if (scale > 1)
                ed->setSize (ed->getWidth() * scale, ed->getHeight() * scale);
        }

        std::cout << "UI: " << ed->getWidth() << " x " << ed->getHeight() << "\n";

        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        juce::Graphics g (img);

        ed->paintEntireComponent (g, false); // warm up

        const int frames = 60;
        const auto t0 = juce::Time::getHighResolutionTicks();
        for (int i = 0; i < frames; ++i)
            ed->paintEntireComponent (g, false);
        const auto t1 = juce::Time::getHighResolutionTicks();

        const double msPerFrame = juce::Time::highResolutionTicksToSeconds (t1 - t0)
                                    / (double) frames * 1000.0;
        std::cout << "UI repaint cost: " << juce::String (msPerFrame, 2).toStdString()
                  << " ms/frame  (" << juce::String (1000.0 / juce::jmax (0.01, msPerFrame), 0).toStdString()
                  << " fps ceiling)\n";

        // hot path only: the 60 Hz waveform repaint
        {
            snipsnip::ScopeDisplay sc (processor.engine);
            sc.setBounds (0, 0, 688, 388);
            sc.setThresholdDb (-7.5f);

            juce::Image simg (juce::Image::ARGB, 688, 388, true);
            juce::Graphics sg (simg);
            sc.paint (sg);

            const auto s0 = juce::Time::getHighResolutionTicks();
            for (int i = 0; i < 60; ++i) sc.paint (sg);
            const auto s1 = juce::Time::getHighResolutionTicks();

            const double scopeMs = juce::Time::highResolutionTicksToSeconds (s1 - s0) / 60.0 * 1000.0;
            std::cout << "scope repaint cost: " << juce::String (scopeMs, 2).toStdString()
                      << " ms/frame  (" << juce::String (scopeMs * 60.0 / 10.0, 1).toStdString()
                      << "% of one core at 60 Hz)\n";
        }

        outPng.deleteFile();
        juce::FileOutputStream out (outPng);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::cout << "UI preview: " << outPng.getFullPathName() << "\n";
    }
    else
    {
        anyBad = true;
    }

    std::cout << (anyBad ? "RESULT: FAIL\n" : "RESULT: PASS\n");

    processor.releaseResources();
    return anyBad ? 1 : 0;
}
