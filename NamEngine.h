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
            try
            {
                fresh = nam::get_dsp (std::filesystem::path (file.getFullPathName().toStdString()));
                if (fresh != nullptr)
                    fresh->Reset (sampleRate.load(), maxBlockSize.load());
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
                setInfo ({}, file.getFileNameWithoutExtension(), file.getFullPathName(), false);
            }
            else
            {
                setInfo ("LOAD FAILED: " + (error.isEmpty() ? juce::String ("not a valid NAM model") : error.substring (0, 40)),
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
