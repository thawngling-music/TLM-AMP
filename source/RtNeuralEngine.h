#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <cmath>
#include <fstream>
#include <memory>
#include <vector>

#include <RTNeural/RTNeural.h>

// v0.16: RTNeural capture engine (RTNeural is BSD-3-Clause - see
// github.com/jatinchowdhury18/RTNeural). Loads RTNeural-format JSON
// models: GuitarML LSTM captures, AIDA-X models (.aidax is the same
// JSON with extra metadata keys, which the parser ignores) and
// PedalNetRT WaveNet exports. Unlike NAM snapshots, these models can
// be CONDITIONED: when a model's input size is greater than 1, the
// extra inputs are parameters, and TLM feeds the amp GAIN knob
// (0..1) into them, so one model behaves across its whole gain
// range like the real device. Models are usually trained at 48 kHz;
// like NAM there is no sample-rate conversion yet, so 48 kHz
// sessions give the truest sound.
//
// Mirrors NamEngine's structure: background-thread loading with a
// generation counter, SpinLock model swap, full (untruncated) error
// text, mono in-place processing on the audio thread.
class RtNeuralEngine : public juce::ChangeBroadcaster
{
public:
    RtNeuralEngine() : pool (1) {}

    ~RtNeuralEngine() override
    {
        ++generation;
        pool.removeAllJobs (true, 8000);
    }

    void prepare (double, int)
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (model != nullptr)
        {
            try { model->reset(); }
            catch (...) {}
        }
    }

    bool isLoaded() const noexcept { return loaded.load(); }

    // > 1 when the loaded model takes parameter inputs (conditioned).
    int getInputSize() const noexcept { return inputSize.load(); }
    bool isConditioned() const noexcept { return inputSize.load() > 1; }

    // Audio thread. Processes `mono` in place; param01 (the GAIN
    // knob, 0..1) feeds every parameter input of a conditioned model.
    // Returns false if no model is available right now.
    bool process (float* mono, int numSamples, float param01)
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked() || model == nullptr)
            return false;

        const int inSize = juce::jmax (1, inputSize.load());
        inBuf.assign ((size_t) inSize, 0.0f);
        for (int k = 1; k < inSize; ++k)
            inBuf[(size_t) k] = param01;

        for (int i = 0; i < numSamples; ++i)
        {
            inBuf[0] = mono[i];
            float v = 0.0f;
            try { v = model->forward (inBuf.data()); }
            catch (...) { v = 0.0f; }
            mono[i] = std::isfinite (v) ? v : 0.0f;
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
            std::unique_ptr<RTNeural::Model<float>> fresh;
            juce::String error;
            int freshInputSize = 0;
            try
            {
                std::ifstream stream (file.getFullPathName().toStdString(), std::ifstream::binary);
                if (! stream.good())
                    throw std::runtime_error ("could not open the file");

                fresh = RTNeural::json_parser::parseJson<float> (stream, true);
                // RTNeural inserts a null layer for an unknown activation
                // name; reject such models instead of crashing on process.
                if (fresh != nullptr)
                    for (auto* layer : fresh->layers)
                        if (layer == nullptr)
                        {
                            error = "unsupported layer/activation in model file";
                            fresh.reset();
                            break;
                        }
                if (fresh != nullptr && ! fresh->layers.empty())
                    freshInputSize = fresh->layers[0]->in_size;
                if (fresh == nullptr || freshInputSize < 1)
                {
                    error = "not a valid RTNeural model (no layers found)";
                    fresh.reset();
                }
                else
                {
                    fresh->reset();
                }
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
                inputSize = freshInputSize;
                loaded = true;
                setInfo ({}, file.getFileNameWithoutExtension(), file.getFullPathName(), false);
            }
            else
            {
                setInfo ("LOAD FAILED: " + (error.isEmpty() ? juce::String ("not a valid RTNeural model") : error),
                         {}, {}, true);
            }
            sendChangeMessage();
        });
    }

    void clear()
    {
        ++generation;
        std::unique_ptr<RTNeural::Model<float>> old;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            old = std::move (model);
        }
        loaded = false;
        inputSize = 0;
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
        if (loaded.load())
            return (isConditioned() ? "RTN+GAIN: " : "RTN: ") + modelName.toUpperCase();
        return "NO RTN MODEL";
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
    std::unique_ptr<RTNeural::Model<float>> model;
    std::atomic<bool> loaded { false };
    std::atomic<int> inputSize { 0 };
    std::atomic<int> generation { 0 };
    std::vector<float> inBuf;

    juce::String statusText, modelName, modelPath;
    bool lastFailed = false;

    juce::ThreadPool pool;
};
