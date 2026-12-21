#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <memory>
#include <vector>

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
            try { model->Reset (sr, maxBlockSize.load()); }
            catch (...) {}
        }
    }

    bool isLoaded() const noexcept { return loaded.load(); }

    // Audio thread. Processes `mono` in place. Returns false if no model is available right now.
    bool process (float* mono, int numSamples)
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked() || model == nullptr)
            return false;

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
                        const double modelRate = (double) obj->getProperty ("sample_rate");
                        if (modelRate > 0.0 && std::abs (modelRate - sampleRate.load()) > 1.0)
                            warning = "MODEL " + juce::String (juce::roundToInt (modelRate / 1000.0)) + "k"
                                    + " - SESSION " + juce::String (juce::roundToInt (sampleRate.load() / 1000.0))
                                    + "k (no resampler yet, tone may shift)";
                        juce::ignoreUnused (version);
                    }
                    else
                    {
                        throw std::runtime_error ("not a valid .nam file (no JSON model data found)");
                    }
                }

                fresh = nam::get_dsp (std::filesystem::path (file.getFullPathName().toStdString()));
                if (fresh != nullptr)
                    fresh->Reset (sampleRate.load(), maxBlockSize.load());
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

    void clear()
    {
        ++generation;
        std::unique_ptr<nam::DSP> old;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            old = std::move (model);
        }
        loaded = false;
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

    juce::ThreadPool pool;
};
