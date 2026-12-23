#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <vector>

#include "vendor/r8brain/CDSPResampler.h"   // v0.17.10: MIT resampler (see NOTICES.md)
#include "NAM/dsp.h"
#include "NAM/get_dsp.h"

// The NAM core changed its process() signature between releases
// (single pointers -> arrays of channel pointers). These two overloads pick whichever compiles.
namespace tlm_detail
{
    template <class D>
    auto namProcess (D& d, NAM_SAMPLE* in, NAM_SAMPLE* out, int n, int) -> decltype (d.process (in, out, n), void())
    {
        d.process (in, out, n);
    }

    template <class D>
    void namProcess (D& d, NAM_SAMPLE* in, NAM_SAMPLE* out, int n, long)
    {
        NAM_SAMPLE* i[1] { in };
        NAM_SAMPLE* o[1] { out };
        d.process (i, o, n);
    }
}

// Loads .nam models on a background thread and runs them on the audio thread (mono).
class NamEngine : public juce::ChangeBroadcaster
{
public:
    NamEngine() : pool (1) {}

    ~NamEngine() override
    {
        ++generation;
        pool.removeAllJobs (true, 8000);
    }

    void prepare (double sr, int maxBlock)
    {
        sampleRate = sr;
        maxBlockSize = juce::jmax (64, maxBlock);
        inBuf.assign ((size_t) maxBlockSize.load(), (NAM_SAMPLE) 0);
        outBuf.assign ((size_t) maxBlockSize.load(), (NAM_SAMPLE) 0);

        const juce::SpinLock::ScopedLockType sl (lock);
        if (model != nullptr)
        {
            try { model->Reset (effectiveModelRate(), maxBlockSize.load()); }
            catch (...) {}
            setupResamplersLocked();
        }
    }

    bool isLoaded() const noexcept { return loaded.load(); }

    // v0.17.10: model training rate + resampler latency (host samples).
    // 0 when host rate == model rate (bit-identical bypass path).
    double getModelRate() const noexcept { return modelRate.load(); }
    int getLatencySamples() const noexcept { return latencySamples.load(); }
    bool isResampling() const noexcept { return latencySamples.load() > 0; }

    // Audio thread. Processes `mono` in place. Returns false if no model is available right now.
    bool process (float* mono, int numSamples)
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked() || model == nullptr)
            return false;

        if (resamplingActive)
            return processResampled (mono, numSamples);

        const int cap = maxBlockSize.load();
        int done = 0;
        while (done < numSamples)
        {
            const int n = juce::jmin (numSamples - done, cap);
            for (int i = 0; i < n; ++i)
                inBuf[(size_t) i] = (NAM_SAMPLE) mono[done + i];

            tlm_detail::namProcess (*model, inBuf.data(), outBuf.data(), n, 0);

            for (int i = 0; i < n; ++i)
            {
                const float v = (float) outBuf[(size_t) i];
                mono[done + i] = std::isfinite (v) ? v : 0.0f;
            }
            done += n;
        }
        return true;
    }

    // Message thread
    void loadAsync (const juce::File& file)
    {
        const int gen = ++generation;
        setInfo ("LOADING " + file.getFileNameWithoutExtension().toUpperCase(), {}, {}, false);
        sendChangeMessage();

        pool.addJob ([this, file, gen]
        {
            std::unique_ptr<nam::DSP> fresh;
            juce::String error;
            juce::String warning;
            double freshModelRate = 48000.0;   // NAM convention when sample_rate absent
            try
            {
                // v0.17: specific, honest error messages. (Sam's original
                // LOAD NAM failure was never diagnosed - these checks name
                // the common causes instead of one generic failure.)
                if (file.hasFileExtension (".namb"))
                    throw std::runtime_error ("this is a .namb binary model - TLM loads .nam JSON models; "
                                              "re-export or download the .nam version");
                if (! file.hasFileExtension (".nam"))
                    throw std::runtime_error ("not a .nam file (expected a NAM model, .nam)");

                // Peek at the JSON header for architecture / version /
                // sample-rate so failures can say what is actually wrong.
                {
                    juce::FileInputStream in (file);
                    if (! in.openedOk())
                        throw std::runtime_error ("could not open the file");
                    const auto head = in.readEntireStreamAsString();
                    auto json = juce::JSON::parse (head);
                    if (auto* obj = json.getDynamicObject())
                    {
                        const auto arch = obj->getProperty ("architecture").toString();
                        const auto version = obj->getProperty ("version").toString();
                        if (arch.isNotEmpty()
                            && arch != "WaveNet" && arch != "LSTM" && arch != "ConvNet" && arch != "Linear")
                            throw std::runtime_error (("unsupported NAM architecture '" + arch
                                                       + "' - this build loads WaveNet / LSTM / ConvNet / Linear").toStdString());
                        const double mr = (double) obj->getProperty ("sample_rate");
                        if (mr > 0.0)
                            freshModelRate = mr;
                        if (std::abs (freshModelRate - sampleRate.load()) > 1.0)
                            warning = "MODEL " + juce::String (juce::roundToInt (freshModelRate / 1000.0)) + "k"
                                    + " - SESSION " + juce::String (juce::roundToInt (sampleRate.load() / 1000.0))
                                    + "k (resampled)";
                        juce::ignoreUnused (version);
                    }
                    else
                    {
                        throw std::runtime_error ("not a valid .nam file (no JSON model data found)");
                    }
                }

                fresh = nam::get_dsp (std::filesystem::path (file.getFullPathName().toStdString()));
                if (fresh != nullptr)
                    fresh->Reset (freshModelRate, maxBlockSize.load());
                else
                    error = "NAM core could not build this model (config may be from a newer NAM version than this build supports)";
            }
            catch (const std::exception& e) { error = e.what(); fresh.reset(); }
            catch (...)                      { error = "unknown error"; fresh.reset(); }

            if (gen != generation.load())
                return;   // superseded by a newer load / clear

            if (fresh != nullptr)
            {
                {
                    const juce::SpinLock::ScopedLockType sl (lock);
                    std::swap (model, fresh);
                    modelRate = freshModelRate;
                    setupResamplersLocked();
                }
                loaded = true;
                setInfo (warning, file.getFileNameWithoutExtension(), file.getFullPathName(), false);
            }
            else
            {
                setInfo ("LOAD FAILED: " + (error.isEmpty() ? juce::String ("not a valid NAM model") : error),
                         {}, {}, true);
            }
            sendChangeMessage();
        });
    }

    // v0.17.5: load a model embedded in the binary (BinaryData) -
    // same background-thread path and error reporting as loadAsync,
    // but the .nam JSON comes from memory instead of a file. The
    // display name is what the UI shows (e.g. "Factory High Gain");
    // modelPath stays empty so no file path is ever persisted for it.
    void loadFromMemoryAsync (const void* data, int sizeBytes, const juce::String& displayName)
    {
        const int gen = ++generation;
        setInfo ("LOADING " + displayName.toUpperCase(), {}, {}, false);
        sendChangeMessage();

        // Copy the bytes: BinaryData outlives us in practice, but the
        // job must never depend on caller lifetime.
        auto bytes = std::make_shared<std::vector<char>> ((size_t) juce::jmax (0, sizeBytes));
        if (data != nullptr && sizeBytes > 0)
            std::memcpy (bytes->data(), data, (size_t) sizeBytes);

        pool.addJob ([this, bytes, displayName, gen]
        {
            std::unique_ptr<nam::DSP> fresh;
            juce::String error;
            juce::String warning;
            double freshModelRate = 48000.0;   // NAM convention when sample_rate absent
            try
            {
                // NOTE: do NOT use nam::get_dsp(nlohmann::json) here.
                // NAM's dsp.h includes "json.hpp", which resolves to
                // RTNeural's bundled nlohmann 3.11 in this TU but to
                // NAMCore's bundled 3.12 in the NAMCoreLib TU, so the
                // json overload's symbol never links (found by the
                // factory-nam harness, 2026-12-22). Peek with JUCE's
                // JSON and load via the filesystem overload instead,
                // exactly like loadAsync.
                const juce::String text (bytes->data(), bytes->size());
                auto json = juce::JSON::parse (text);
                auto* obj = json.getDynamicObject();
                if (obj == nullptr)
                    throw std::runtime_error ("not a valid NAM model (no JSON model data found)");
                const auto arch = obj->getProperty ("architecture").toString();
                if (arch.isNotEmpty()
                    && arch != "WaveNet" && arch != "LSTM" && arch != "ConvNet" && arch != "Linear")
                    throw std::runtime_error (("unsupported NAM architecture '" + arch + "'").toStdString());
                const double mr = (double) obj->getProperty ("sample_rate");
                if (mr > 0.0)
                    freshModelRate = mr;
                if (std::abs (freshModelRate - sampleRate.load()) > 1.0)
                    warning = "MODEL " + juce::String (juce::roundToInt (freshModelRate / 1000.0)) + "k"
                            + " - SESSION " + juce::String (juce::roundToInt (sampleRate.load() / 1000.0))
                            + "k (resampled)";

                auto tmp = juce::File::createTempFile (".nam");
                if (! tmp.replaceWithData (bytes->data(), bytes->size()))
                    throw std::runtime_error ("could not stage the factory model");
                fresh = nam::get_dsp (std::filesystem::path (tmp.getFullPathName().toStdString()));
                tmp.deleteFile();
                if (fresh != nullptr)
                    fresh->Reset (freshModelRate, maxBlockSize.load());
                else
                    error = "NAM core could not build the factory model";
            }
            catch (const std::exception& e) { error = e.what(); fresh.reset(); }
            catch (...)                      { error = "unknown error"; fresh.reset(); }

            if (gen != generation.load())
                return;

            if (fresh != nullptr)
            {
                {
                    const juce::SpinLock::ScopedLockType sl (lock);
                    std::swap (model, fresh);
                    modelRate = freshModelRate;
                    setupResamplersLocked();
                }
                loaded = true;
                setInfo (warning, displayName, {}, false);
            }
            else
            {
                setInfo ("LOAD FAILED: " + (error.isEmpty() ? juce::String ("not a valid NAM model") : error),
                         {}, {}, true);
            }
            sendChangeMessage();
        });
    }

    void clear()
    {
        ++generation;
        std::unique_ptr<nam::DSP> old;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            old = std::move (model);
        }
        loaded = false;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            resamplingActive = false;
            resIn.reset(); resOut.reset();
            latencySamples = 0;
        }
        setInfo ({}, {}, {}, false);
        sendChangeMessage();
    }

    void setMissing (const juce::String& name)
    {
        clear();
        setInfo ("MISSING: " + name.toUpperCase(), {}, {}, true);
        sendChangeMessage();
    }

    juce::String getLoadedPath() const
    {
        const juce::SpinLock::ScopedLockType sl (infoLock);
        return loaded.load() ? modelPath : juce::String();
    }

    juce::String getDisplayText() const
    {
        const juce::SpinLock::ScopedLockType sl (infoLock);
        if (loaded.load() && statusText.isNotEmpty())
            return modelName.toUpperCase() + "  (" + statusText + ")";
        if (statusText.isNotEmpty()) return statusText;
        if (loaded.load())           return modelName.toUpperCase();
        return "BUILT-IN AMP  (NO NAM LOADED)";
    }

private:
    void setInfo (const juce::String& status, const juce::String& name, const juce::String& path, bool failed)
    {
        const juce::SpinLock::ScopedLockType sl (infoLock);
        statusText = status;
        modelName = name;
        modelPath = path;
        lastFailed = failed;
    }

    mutable juce::SpinLock lock, infoLock;
    std::unique_ptr<nam::DSP> model;
    std::atomic<bool> loaded { false };
    std::atomic<int> generation { 0 };
    std::atomic<double> sampleRate { 48000.0 };
    std::atomic<int> maxBlockSize { 512 };
    std::vector<NAM_SAMPLE> inBuf, outBuf;

    juce::String statusText, modelName, modelPath;
    bool lastFailed = false;

    // --- v0.17.10 resampling (host <-> model rate) -------------------
    // Equal rates: resamplingActive stays false and process() runs the
    // exact pre-v0.17.10 path (bit-identical). Otherwise r8brain
    // (linear phase, 8% transition, 100 dB attenuation - ~9 ms
    // measured; steeper settings measured 76 ms, unplayable) wraps the model with
    // FIFOs on both sides; output is pulled sample-exact per block,
    // zero-padded while the filters prime.
    double effectiveModelRate() const
    {
        const double mr = modelRate.load();
        return mr > 0.0 ? mr : 48000.0;
    }
    // Caller holds `lock` (or is the load thread before publication).
    void setupResamplersLocked()
    {
        const double host = sampleRate.load();
        const double mr = effectiveModelRate();
        modelFifo.clear(); outFifo.clear();
        modelFifoHead = outFifoHead = 0;
        if (model == nullptr || std::abs (host - mr) <= 1.0)
        {
            resamplingActive = false;
            resIn.reset(); resOut.reset();
            latencySamples = 0;
            return;
        }
        constexpr int chunk = 1024;
        // 8% transition band / 100 dB: ~9 ms total latency (measured).
        // Steeper settings (2%/145 dB) measured 76 ms - unplayable;
        // 100 dB stopband is far below guitar-amp noise floors.
        resIn  = std::make_unique<r8b::CDSPResampler> (host, mr, chunk, 8.0, 100.0);
        resOut = std::make_unique<r8b::CDSPResampler> (mr, host, chunk, 8.0, 100.0);
        resamplingActive = true;
        // Effective latency = priming: input samples needed before
        // the first output sample exists, both directions (host rate).
        latencySamples = (int) std::ceil (resIn->getInLenBeforeOutPos (0)
                                          + resOut->getInLenBeforeOutPos (0) * host / mr);
    }
    bool processResampled (float* mono, int numSamples)
    {
        constexpr int chunk = 1024;
        // host -> model rate
        int done = 0;
        while (done < numSamples)
        {
            const int n = juce::jmin (chunk, numSamples - done);
            inD.resize ((size_t) n);
            for (int i = 0; i < n; ++i) inD[(size_t) i] = (double) mono[done + i];
            double* op = nullptr;
            const int produced = resIn->process (inD.data(), n, op);
            for (int i = 0; i < produced; ++i)
                modelFifo.push_back ((float) op[i]);
            done += n;
        }
        // model -> host rate, in bounded chunks
        while ((int) modelFifo.size() - modelFifoHead >= 1)   // process all: no extra FIFO delay beyond filter latency
        {
            // Never exceed the model's Reset() max block size.
            const int n = juce::jmin (juce::jmin (chunk, maxBlockSize.load()),
                                      (int) modelFifo.size() - modelFifoHead);
            inBuf.assign ((size_t) n, (NAM_SAMPLE) 0);
            outBuf.assign ((size_t) n, (NAM_SAMPLE) 0);
            for (int i = 0; i < n; ++i)
                inBuf[(size_t) i] = (NAM_SAMPLE) modelFifo[(size_t) (modelFifoHead + i)];
            modelFifoHead += n;
            tlm_detail::namProcess (*model, inBuf.data(), outBuf.data(), n, 0);
            inD.resize ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                const double v = (double) outBuf[(size_t) i];
                inD[(size_t) i] = std::isfinite (v) ? v : 0.0;
            }
            double* op = nullptr;
            const int produced = resOut->process (inD.data(), n, op);
            for (int i = 0; i < produced; ++i)
                outFifo.push_back ((float) op[i]);
        }
        // pull exactly numSamples (zeros while priming = the latency)
        const int avail = (int) outFifo.size() - outFifoHead;
        const int take = juce::jmin (avail, numSamples);
        for (int i = 0; i < take; ++i)
        {
            const float v = outFifo[(size_t) (outFifoHead + i)];
            mono[i] = std::isfinite (v) ? v : 0.0f;
        }
        for (int i = take; i < numSamples; ++i)
            mono[i] = 0.0f;
        outFifoHead += take;
        // compact FIFOs occasionally (bounded, audio-thread safe sizes)
        if (modelFifoHead > 8192)
        {
            modelFifo.erase (modelFifo.begin(), modelFifo.begin() + modelFifoHead);
            modelFifoHead = 0;
        }
        if (outFifoHead > 8192)
        {
            outFifo.erase (outFifo.begin(), outFifo.begin() + outFifoHead);
            outFifoHead = 0;
        }
        return true;
    }

    std::atomic<double> modelRate { 48000.0 };
    std::atomic<int> latencySamples { 0 };
    bool resamplingActive = false;   // guarded by `lock`
    std::unique_ptr<r8b::CDSPResampler> resIn, resOut;
    std::vector<double> inD;
    std::vector<float> modelFifo, outFifo;
    int modelFifoHead = 0, outFifoHead = 0;

    juce::ThreadPool pool;
};
