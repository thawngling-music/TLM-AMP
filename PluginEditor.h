#pragma once
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "PitchDetector.h"
#include "TLMLookAndFeel.h"
#include "TLMWidgets.h"
#include "AmpBackdrop.h"
#include "TunerDisplay.h"
#include <q/pitch/pitch_detector.hpp>   // cycfi Q (MIT) - v0.17 tuner

// v0.16.2: the BRIGHT toggle on the head's silver strip - a small chrome
// slide toggle (up = on), drawn like the strip hardware in Sam's
// approved preview. Bound to the "bright" parameter by the editor.
class BrightSwitch : public juce::Button
{
public:
    BrightSwitch() : juce::Button ("bright") { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float w = 15.0f, h = 27.0f;

        // chrome slot
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d8dc), c.x - w * 0.5f, c.y,
                                                 juce::Colour (0xff8e8e96), c.x + w * 0.5f, c.y, false));
        g.fillRoundedRectangle (c.x - w * 0.5f, c.y - h * 0.5f, w, h, w * 0.5f);
        g.setColour (juce::Colour (0xff3c3c42));
        g.drawRoundedRectangle (c.x - w * 0.5f, c.y - h * 0.5f, w, h, w * 0.5f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (c.x - w * 0.28f, c.y - h * 0.36f, w * 0.56f, h * 0.72f, w * 0.28f);

        // nub: up while on, down while off
        const float ny = getToggleState() ? c.y - h * 0.21f : c.y + h * 0.21f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffcfcfc), c.x - 4.0f, ny - 4.0f,
                                                 juce::Colour (0xff9a9aa2), c.x + 4.0f, ny + 5.0f, true));
        g.fillEllipse (c.x - 4.6f, ny - 4.6f, 9.2f, 9.2f);
        g.setColour (juce::Colour (0xff2b2b30));
        g.drawEllipse (c.x - 4.6f, ny - 4.6f, 9.2f, 9.2f, 0.8f);
        if (over)
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.fillRoundedRectangle (c.x - w * 0.5f, c.y - h * 0.5f, w, h, w * 0.5f);
        }
    }
};

// v0.17: IN/OUT level meters for the top bar. v0.17.4 (Sam: the
// meters looked dark/empty): segmented bars, bright green -> amber
// -> red, peak-hold segment, labels BESIDE the bars (the old paint
// drew an 8px dark label over the whole 64x17px bar, on a muted
// green fill over a 45%-black track - at the 50% window size that
// read as an empty dark slot even while playing; nothing was
// covering the component). Ballistics: instant attack, ~19 dB/s
// decay, peak hold ~0.75 s - setLevels is called at the editor's
// 24 Hz timer rate.
class LevelMeters : public juce::Component
{
public:
    static constexpr int numSegments = 12;
    // Segment i lights when the level passes -48 + i*4 dB, so the
    // top (red) segment means hotter than -4 dBFS, amber starts
    // above -12 dB, and a -18 dB guitar peak lights 8 of 12.
    static int segmentsLit (float db)
    {
        int n = 0;
        for (int i = 0; i < numSegments; ++i)
            if (db > -48.0f + (float) i * 4.0f)
                ++n;
        return n;
    }
    static float fracForDb (float db)
    {
        return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
    }

    void setLevels (float inDb, float outDb)
    {
        const float prevIn = in, prevOut = out, prevPeakIn = peakIn, prevPeakOut = peakOut;
        in  = ballistics (in,  inDb,  peakIn,  peakHoldIn);
        out = ballistics (out, outDb, peakOut, peakHoldOut);
        if (std::abs (in - prevIn) > 0.1f || std::abs (out - prevOut) > 0.1f
            || std::abs (peakIn - prevPeakIn) > 0.1f || std::abs (peakOut - prevPeakOut) > 0.1f)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        auto drawBar = [&g] (juce::Rectangle<float> r, float db, float peakDb, const char* label)
        {
            // label in its own slot left of the segments, never over them
            auto labelArea = r.removeFromLeft (24.0f);
            g.setColour (juce::Colour (0xff43301d));
            g.setFont (TLMLookAndFeel::makeFont (9.5f, true, 0.08f));
            g.drawText (label, labelArea.toNearestInt(), juce::Justification::centredRight, false);
            r.removeFromLeft (4.0f);

            // dark housing so lit segments pop on the pale room
            g.setColour (juce::Colour (0xff1c1a17));
            g.fillRoundedRectangle (r.expanded (2.0f, 1.5f), 3.0f);

            const int lit = segmentsLit (db);
            const int peakSeg = segmentsLit (peakDb) - 1;
            const float gap = 1.5f;
            const float segW = (r.getWidth() - gap * (float) (numSegments - 1)) / (float) numSegments;
            for (int i = 0; i < numSegments; ++i)
            {
                const auto seg = juce::Rectangle<float> (r.getX() + (float) i * (segW + gap),
                                                         r.getY(), segW, r.getHeight());
                const auto on = i >= 11 ? juce::Colour (0xffff4030)      // red: hotter than -4 dB
                              : i >= 9  ? juce::Colour (0xffffb02e)      // amber: -12..-4 dB
                                        : juce::Colour (0xff35d653);     // bright green
                if (i < lit)
                    g.setColour (on);
                else if (i == peakSeg)
                    g.setColour (on.withAlpha (0.85f));   // peak-hold tick
                else
                    g.setColour (on.withAlpha (0.16f));   // unlit segment, still readable
                g.fillRoundedRectangle (seg, 1.5f);
            }
        };
        drawBar (area.removeFromTop (area.getHeight() * 0.5f).reduced (1.0f, 2.5f), in, peakIn, "IN");
        drawBar (area.reduced (1.0f, 2.5f), out, peakOut, "OUT");
    }

private:
    static float ballistics (float shown, float db, float& peak, int& holdTicks)
    {
        db = juce::jlimit (-60.0f, 6.0f, db);
        if (db >= peak) { peak = db; holdTicks = 18; }          // ~0.75 s at 24 Hz
        else if (holdTicks > 0) --holdTicks;
        else peak = juce::jmax (db, peak - 0.8f);
        return juce::jmax (db, shown - 0.8f);                   // fast attack, smooth fall
    }

    float in = -60.0f, out = -60.0f;
    float peakIn = -60.0f, peakOut = -60.0f;
    int peakHoldIn = 0, peakHoldOut = 0;
};

// v0.17: translucent panel behind the SETTINGS side sections.
class SettingsPanel : public juce::Component
{
public:
    explicit SettingsPanel (juce::String titleIn) : title (std::move (titleIn))
    {
        setInterceptsMouseClicks (false, false);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (b, 12.0f, 1.0f);
        g.setColour (juce::Colour (0xffd9bc7c));
        g.setFont (TLMLookAndFeel::makeFont (13.0f, true, 0.14f));
        g.drawText (title, getLocalBounds().removeFromTop (34), juce::Justification::centred, false);
    }

private:
    juce::String title;
};

// v0.17.2: the parametric EQ display - spectrum analyser behind the
// response curve, 8 draggable band nodes (drag = freq/gain, wheel = Q,
// double-click = band on/off). Own rendering in the TLM cream/gold
// language. Reads parameters from the APVTS; writes them with gestures.
class EqDisplay : public juce::Component
{
public:
    explicit EqDisplay (TLMAmpAudioProcessor& p) : proc (p) {}

    std::function<void (int)> onBandSelected;
    std::function<void()> onParamsChanged;
    bool analyserPost = true;
    int selected = 2;

    static juce::Colour bandColour (int i)
    {
        static const juce::uint32 cols[8] = { 0xffd97b5a, 0xffd9a441, 0xffa8b45a, 0xff5aa27a,
                                              0xff4e9aa8, 0xff5a7ad9, 0xff8a5ad9, 0xffd95a8a };
        return juce::Colour (cols[i & 7]);
    }

    tlmeq::BandParams band (int i) const
    {
        auto& apvts = proc.apvts;
        auto get = [&apvts, i] (const char* s)
        {
            return apvts.getRawParameterValue (TLMParams::eq2Id (i, s))->load();
        };
        static constexpr int slopes[4] = { 6, 12, 24, 48 };
        tlmeq::BandParams bp;
        bp.enabled        = get ("on") > 0.5f;
        bp.shape          = juce::jlimit (0, 6, (int) get ("shape"));
        bp.freq           = get ("freq");
        bp.gainDb         = get ("gain");
        bp.q              = get ("q");
        bp.slopeDbOct     = slopes[juce::jlimit (0, 3, (int) get ("slope"))];
        bp.dynThresholdDb = get ("dyn_thr");
        bp.dynRangeDb     = get ("dyn_range");
        bp.chanMode       = juce::jlimit (0, 4, (int) get ("mode"));
        return bp;
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff232328), 0.0f, bounds.getY(),
                                                 juce::Colour (0xff101013), 0.0f, bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, 12.0f);
        g.setColour (juce::Colour (0xffd9bc7c).withAlpha (0.55f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

        const auto plot = plotArea();
        // grid: dB lines every 6 dB, freq lines per decade marker
        g.setFont (TLMLookAndFeel::makeFont (9.5f, true));
        for (int db = -18; db <= 18; db += 6)
        {
            const float y = gainToY ((float) db);
            g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.30f : 0.10f));
            g.fillRect (plot.getX(), y, plot.getWidth(), 1.0f);
            g.setColour (juce::Colour (0xfff5eeda).withAlpha (0.55f));
            g.drawText ((db > 0 ? "+" : "") + juce::String (db),
                        juce::Rectangle<int> ((int) bounds.getX() + 4, (int) y - 7, 30, 14),
                        juce::Justification::centredLeft, false);
        }
        static const struct { float hz; const char* t; } marks[] = {
            { 20, "20" }, { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" },
            { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" }, { 20000, "20k" } };
        for (auto m : marks)
        {
            const float x = freqToX (m.hz);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (x, plot.getY(), 1.0f, plot.getHeight());
            g.setColour (juce::Colour (0xfff5eeda).withAlpha (0.55f));
            g.drawText (m.t, juce::Rectangle<int> ((int) x - 20, (int) plot.getBottom() + 3, 40, 14),
                        juce::Justification::centred, false);
        }

        // spectrum analyser silhouette (gold, translucent)
        {
            constexpr int nPts = 220;
            float spec[nPts];
            if (proc.getEqAnalyser (analyserPost).getSpectrumDb (spec, nPts, -90.0f))
            {
                juce::Path sp;
                for (int i = 0; i < nPts; ++i)
                {
                    const float x = plot.getX() + plot.getWidth() * (float) i / (float) (nPts - 1);
                    const float frac = juce::jlimit (0.0f, 1.0f, (spec[i] + 90.0f) / 80.0f);
                    const float y = plot.getBottom() - frac * plot.getHeight();
                    if (i == 0) sp.startNewSubPath (x, plot.getBottom());
                    sp.lineTo (x, y);
                }
                sp.lineTo (plot.getRight(), plot.getBottom());
                sp.closeSubPath();
                g.setColour (juce::Colour (0xffd9a441).withAlpha (0.28f));
                g.fillPath (sp);
                g.setColour (juce::Colour (0xffd9a441).withAlpha (0.55f));
                g.strokePath (sp, juce::PathStrokeType (1.2f));
            }
        }

        // response curve (static + output gain; dynamic shown on nodes)
        const double sr = proc.getCurrentSampleRate();
        const float outDb = proc.apvts.getRawParameterValue (TLMParams::eq2Out)->load();
        const bool eqOn = proc.apvts.getRawParameterValue (TLMParams::eq2On)->load() > 0.5f;
        juce::Path curve;
        constexpr int nPts = 220;
        for (int i = 0; i < nPts; ++i)
        {
            const float hz = 20.0f * std::pow (1000.0f, (float) i / (float) (nPts - 1));
            float db = outDb;
            for (int b = 0; b < 8; ++b)
                db += tlmeq::DynamicEq::bandResponseDb (band (b), hz, sr);
            const float x = freqToX (hz);
            const float y = gainToY (juce::jlimit (-21.0f, 21.0f, db));
            if (i == 0) curve.startNewSubPath (x, y);
            else        curve.lineTo (x, y);
        }
        g.setColour (juce::Colour (0xfff5eeda).withAlpha (eqOn ? 0.95f : 0.35f));
        g.strokePath (curve, juce::PathStrokeType (2.4f));

        // nodes
        for (int b = 0; b < 8; ++b)
        {
            const auto bp = band (b);
            const auto c = nodePos (bp);
            const float r = (b == selected) ? 15.0f : 11.0f;
            const auto col = bandColour (b);
            if (bp.dynRangeDb != 0.0f && bp.enabled)
            {
                // dynamic gain indicator: small bar above/below the node
                const float dyn = proc.getEqBandDynGainDb (b);
                const float h = juce::jlimit (-18.0f, 18.0f, dyn) * 1.6f;
                g.setColour (col.withAlpha (0.85f));
                g.fillRect (c.x - 2.0f, h > 0 ? c.y - r - h : c.y + r, 4.0f, std::abs (h));
            }
            g.setColour (bp.enabled ? col : col.withAlpha (0.30f));
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
            g.setColour (b == selected ? juce::Colours::white : juce::Colours::black.withAlpha (0.55f));
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, b == selected ? 2.2f : 1.2f);
            g.setColour (juce::Colours::black.withAlpha (bp.enabled ? 0.85f : 0.4f));
            g.setFont (TLMLookAndFeel::makeFont (r * 1.05f, true));
            g.drawText (juce::String (b + 1),
                        juce::Rectangle<int> ((int) (c.x - r), (int) (c.y - r), (int) (r * 2), (int) (r * 2)),
                        juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        int best = -1;
        float bestDist = 30.0f;
        for (int b = 0; b < 8; ++b)
        {
            const float d = nodePos (band (b)).getDistanceFrom (e.position);
            if (d < bestDist) { bestDist = d; best = b; }
        }
        if (best >= 0)
        {
            selected = best;
            dragBand = best;
            if (onBandSelected) onBandSelected (best);
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragBand < 0)
            return;
        const auto bp = band (dragBand);
        setParam (dragBand, "freq", juce::jlimit (10.0f, 30000.0f, xToFreq (e.position.x)));
        if (bp.shape == tlmeq::Bell || bp.shape == tlmeq::LowShelf || bp.shape == tlmeq::HighShelf)
            setParam (dragBand, "gain", juce::jlimit (-18.0f, 18.0f, yToGain (e.position.y)));
        if (onParamsChanged) onParamsChanged();
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { dragBand = -1; }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        for (int b = 0; b < 8; ++b)
            if (nodePos (band (b)).getDistanceFrom (e.position) < 26.0f)
            {
                setParam (b, "on", band (b).enabled ? 0.0f : 1.0f);
                selected = b;
                if (onBandSelected) onBandSelected (b);
                if (onParamsChanged) onParamsChanged();
                repaint();
                return;
            }
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        int target = selected;
        for (int b = 0; b < 8; ++b)
            if (nodePos (band (b)).getDistanceFrom (e.position) < 30.0f)
                target = b;
        const float q = band (target).q * std::pow (1.18f, wheel.deltaY * 4.0f);
        setParam (target, "q", juce::jlimit (0.1f, 10.0f, q));
        if (onParamsChanged) onParamsChanged();
        repaint();
    }

private:
    TLMAmpAudioProcessor& proc;
    int dragBand = -1;

    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().reduced (38.0f, 16.0f).withTrimmedBottom (18.0f);
    }
    float freqToX (float hz) const
    {
        const auto p = plotArea();
        return p.getX() + p.getWidth() * std::log10 (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / 3.0f;
    }
    float xToFreq (float x) const
    {
        const auto p = plotArea();
        return 20.0f * std::pow (10.0f, 3.0f * (x - p.getX()) / p.getWidth());
    }
    float gainToY (float db) const
    {
        const auto p = plotArea();
        return p.getCentreY() - db / 18.0f * (p.getHeight() * 0.5f);
    }
    float yToGain (float y) const
    {
        const auto p = plotArea();
        return (p.getCentreY() - y) / (p.getHeight() * 0.5f) * 18.0f;
    }
    juce::Point<float> nodePos (const tlmeq::BandParams& bp) const
    {
        const bool gainShape = bp.shape == tlmeq::Bell || bp.shape == tlmeq::LowShelf
                            || bp.shape == tlmeq::HighShelf;
        return { freqToX (bp.freq), gainToY (gainShape ? bp.gainDb : 0.0f) };
    }
    void setParam (int b, const char* suffix, float plainValue)
    {
        if (auto* prm = proc.apvts.getParameter (TLMParams::eq2Id (b, suffix)))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
            prm->endChangeGesture();
        }
    }
};

class TLMAmpAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   public juce::FileDragAndDropTarget,
                                   public PedalDragHandler,
                                   private juce::ChangeListener,
                                   private juce::Timer,
                                   private juce::ListBoxModel
{
public:
    explicit TLMAmpAudioProcessorEditor (TLMAmpAudioProcessor&);
    ~TLMAmpAudioProcessorEditor() override;

    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    // PedalDragHandler (v0.8 drag-to-rearrange; visual order only)
    void pedalDragStarted (PedalComponent& pedal) override;
    void pedalDragEnded   (PedalComponent& pedal) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void setupAmpKnob (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att);
    void applyAmpHead (int voice);
    void selectHead (int index);
    void updateTuner();

    // presets
    void refreshPresetList();
    void syncPresetSelection();
    void stepPreset (int direction);
    void saveCurrent();
    void saveAs();
    void commitSaveAs (const juce::String& name);
    void deleteCurrent();

    // NAM
    void chooseNam();
    void updateNamDisplay();

    // Cab IR
    void chooseIr();
    void updateIrDisplay();

    TLMAmpAudioProcessor& processor;
    TLMLookAndFeel laf;
    AmpLayout layout;

    AmpBackdrop backdrop;

    // amp head
    juce::Slider inputKnob, gainKnob, bassKnob, midKnob, trebleKnob, presenceKnob, outputKnob, voiceKnob;
    std::unique_ptr<SliderAttachment> inputAtt, gainAtt, bassAtt, midAtt, trebleAtt, presenceAtt, outputAtt, voiceAtt;
    juce::Label ampNameLabel;
    PowerSwitch powerSwitch;
    std::unique_ptr<ButtonAttachment> powerAtt;
    JewelLamp lamp;
    BrightSwitch brightSwitch;   // v0.16.2: bright toggle on the strip (left of the knobs)
    std::unique_ptr<ButtonAttachment> brightAtt;
    int shownVoice = -1;

    // amp-head chooser strip (independent of presets) - 3 heads since v0.6
    std::array<juce::TextButton, TLMParams::numAmpModels> headButtons;
    juce::TextButton lockButton { "LOCK HEAD" };

    // top bar: presets, NAM, tuner, stereo/mono
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, saveAsButton { "SAVE AS" }, deleteButton { "DELETE" };
    juce::ComboBox presetBox;
    juce::Array<PresetManager::Entry> entries;

    // v0.17.3 (Sam): no status text after LOAD NAM / LOAD IR any
    // more (clutter). The buttons themselves show the state - gold
    // rim + gold text when a model/IR is loaded, plain when built-in,
    // red text after a failed load - and the loaded name/status is
    // on the button tooltip (tooltipWindow below). Load errors also
    // pop a dialog (see updateNamDisplay/updateIrDisplay), since the
    // old labels were the only place they were shown.
    juce::TextButton namLoadButton { "LOAD NAM" }, namClearButton { "X" };
    std::unique_ptr<juce::FileChooser> namChooser;
    juce::String lastNamErrorShown;   // dedupes the error dialog
    juce::String lastNamDisplayText;  // change guard (timer polls IR)

    juce::TextButton irLoadButton { "LOAD IR" }, irClearButton { "X" };
    std::unique_ptr<juce::FileChooser> irChooser;
    juce::String lastIrErrorShown;
    juce::String lastIrDisplayText;

    juce::TooltipWindow tooltipWindow { this, 600 };

    juce::TextButton tunerButton { "TUNER" }, modeButton { "STEREO" };
    std::unique_ptr<ButtonAttachment> modeAtt;

    // v0.17.3 (Sam): small INPUT / OUTPUT level knobs at the extreme
    // top-left / top-right corners of the window, visible in every
    // view. Duplicate controls bound to the SAME parameters as the
    // amp head's INPUT LVL / OUTPUT knobs - no new parameters, no
    // audio change; turning either knob moves both.
    juce::Slider cornerInputKnob, cornerOutputKnob;
    std::unique_ptr<SliderAttachment> cornerInputAtt, cornerOutputAtt;
    juce::Label cornerInputLabel, cornerOutputLabel;

    // tuner
    TunerDisplay tunerDisplay;
    PitchDetector pitchDetector;
    std::vector<float> tunerSamples;
    float smoothedNote = 0.0f;
    bool haveNote = false;
    int silentFrames = 0, tickCount = 0;

    // pedals: drive, compressor, chorus, delay, reverb (v0.17.1 - the
    // gate lives on the AMP view, doubler/env/octaver in the FXS view)
    std::vector<std::unique_ptr<PedalComponent>> pedals;
    std::vector<std::unique_ptr<PedalComponent>> fxsPedals;   // env, octaver, doubler, tremolo, spring (v0.17.3)

    // v0.17.3 simple gate (Sam): a GATE on/off pill + small threshold
    // knob + dB readout in the BOTTOM BAR, left of TUNER/SETTINGS, same
    // row and height as those pills, visible in every view. Release/
    // depth parameters remain in state for compatibility, not shown.
    juce::Slider gateThreshKnob;
    std::unique_ptr<SliderAttachment> gateThreshAtt;
    juce::TextButton gateOnButton { "GATE" };
    std::unique_ptr<ButtonAttachment> gateOnAtt;
    juce::Label gateValueLabel;
    void refreshGateReadout();

    // v0.8: on-screen pedal order (pedalOrder[slot] = pedal index). Visual only;
    // mirrored to/from the processor's "pedalOrder" state property.
    std::array<int, 5> pedalOrder { 0, 1, 2, 3, 4 };
    int draggedPedal = -1;   // index into pedals while a drag is in flight
    void layoutPedals();

    // Views (editor-only state, NOT processor parameters). v0.13 view
    // order follows the signal chain (Sam): PEDALS | AMP | CAB | EQ,
    // switched by the pills centred under the title; SETTINGS is switched
    // by the small button in the bottom bar (all views).
    enum class View { amp, pedals, settings, eq, cab, fxs };
    View view = View::amp;
    View lastMainView = View::amp;   // v0.10: SETTINGS toggles back to this view

    // v0.10: the window is resizable (fixed 1280:880 aspect). All child
    // bounds are computed in the 1280x880 design space and passed through
    // sc(); the backdrop paints in design space under the same scale.
    float uiScale = 1.0f;
    juce::Rectangle<int> sc (juce::Rectangle<int> r) const;
    juce::TextButton ampViewButton { "AMP" }, pedalsViewButton { "PEDALS" }, eqViewButton { "EQ" }, cabViewButton { "CAB" }, fxsViewButton { "FXS" };
    juce::TextButton settingsButton;
    void applyView();

    // EQ view (v0.13): two switchable hardware-style units. The unit
    // switch is editor-only; each unit's knobs bind its own parameters.
    int eqUnit = 0;   // 0 = parametric, 1 = Pultec
    juce::TextButton paraUnitButton { "PARAMETRIC" }, pultUnitButton { "PROGRAM" };
    juce::TextButton paraOnButton { "ON" }, pultOnButton { "ON" };
    std::unique_ptr<ButtonAttachment> paraOnAtt, pultOnAtt;
    void setupUnitKnob (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att);

    // Parametric unit v2 (v0.17.2): analyser display with draggable
    // nodes + selected-band panel (shape/mode/slope selectors, Q and
    // dynamic threshold/range knobs, band on/off, output gain,
    // analyser pre/post). Attachments rebind to the selected band.
    EqDisplay eqDisplay { processor };
    juce::ComboBox eqShapeBox, eqModeBox, eqSlopeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
        eqShapeAtt, eqModeAtt, eqSlopeAtt;
    juce::Slider eqQKnob, eqDynThrKnob, eqDynRangeKnob, eqOutKnob;
    std::unique_ptr<SliderAttachment> eqQAtt, eqDynThrAtt, eqDynRangeAtt, eqOutAtt;
    juce::TextButton eqBandOnButton { "BAND ON" };
    std::unique_ptr<ButtonAttachment> eqBandOnAtt;
    juce::TextButton eqAnalyserButton { "POST" };
    juce::Label eqBandReadout, eqQLabel, eqDynThrLabel, eqDynRangeLabel, eqOutLabel;
    void selectEqBand (int band);
    void refreshEqReadout();
    void layoutAmpControls();   // v0.14: amp knobs/power/lamp on the head in AMP view, and small on the stacked head in CAB view

    // Pultec unit: BOOST / ATTEN / BOOST / ATTEN knobs + BANDWIDTH, and
    // three stepped selectors (combo boxes on the choice parameters).
    juce::Slider pultLowBoost, pultLowAtten, pultHighBoost, pultBandwidth, pultHighAtten;
    std::unique_ptr<SliderAttachment> pultLowBoostAtt, pultLowAttenAtt, pultHighBoostAtt, pultBandwidthAtt, pultHighAttenAtt;
    juce::ComboBox pultLowFreqBox, pultHighFreqBox, pultAttenSelBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pultLowFreqAtt, pultHighFreqAtt, pultAttenSelAtt;

    // CAB view (v0.13): two mic columns - type selector + POSITION /
    // DISTANCE / LEVEL knobs each - plus the ROOM SEND knob.
    juce::ComboBox micATypeBox, micBTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> micATypeAtt, micBTypeAtt;
    juce::Slider micAPos, micADist, micALevel, micBPos, micBDist, micBLevel, roomSendKnob;
    std::unique_ptr<SliderAttachment> micAPosAtt, micADistAtt, micALevelAtt, micBPosAtt, micBDistAtt, micBLevelAtt, roomSendAtt;

    // v0.11 SETTINGS view: Audio/MIDI device settings. In the standalone
    // app the button opens JUCE's device dialog; inside a DAW the host owns
    // those settings, so the button stays hidden and the note explains.
    juce::TextButton audioSettingsButton { "AUDIO / MIDI SETTINGS" };
    juce::Label audioSettingsNote;

    // v0.17.3 (Sam): WINDOW SIZE selector in SETTINGS - segmented
    // 30% / 50% / 70% / 100% of the 1280x880 design size (default
    // 70% since v0.17.4). The choice lives on the processor and in the plugin
    // state; see TLMAmpAudioProcessor::windowScales.
    juce::Label sizeLabel;
    std::array<juce::TextButton, 4> sizeButtons;
    void refreshSizeButtons();

    // --- v0.17 additions ---------------------------------------------------
    LevelMeters meters;
    juce::TextButton abButtonA { "A" }, abButtonB { "B" };
    std::vector<float> abSlot[2];
    int abActive = 0;
    void switchAb (int slot);
    void captureAb (int slot);
    void applyAb (int slot);

    juce::TextButton browseButton { "BROWSE" };
    // Preset browser overlay (search + tags + favourites)
    SettingsPanel browserPanel { "PRESETS" };
    juce::TextEditor browserSearch;
    juce::ListBox browserList;
    std::array<juce::TextButton, 7> browserTagButtons;
    juce::TextButton browserFavButton { "FAVOURITE" }, browserLoadButton { "LOAD" },
                     browserCloseButton { "CLOSE" };
    juce::String browserTag = "All";
    juce::Array<PresetManager::Entry> browserEntries;
    void refreshBrowser();
    void openBrowser (bool open);
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    // SETTINGS side panels: capture models (left), amp FX + DI (right)
    SettingsPanel rtnPanel { "CAPTURE MODELS" };
    SettingsPanel fxPanel { "AMP POLISH" };   // v0.17.3: tube/warmth + DI (tremolo/spring moved to FXS)
    juce::TextButton rtnLoadButton[2] { juce::TextButton ("LOAD A"), juce::TextButton ("LOAD B") };
    juce::TextButton rtnClearButton[2] { juce::TextButton ("X"), juce::TextButton ("X") };
    juce::Label rtnLabel[2], rtnBlendLabel, fxNoteLabel, diLabel;
    juce::Slider rtnBlendKnob;
    std::unique_ptr<SliderAttachment> rtnBlendAtt;
    std::unique_ptr<juce::FileChooser> rtnChooser;
    void chooseRtn (int slot);
    void updateRtnDisplay();

    // v0.17.3: tremolo/spring controls live in the FXS view now (Sam);
    // only tube/warmth stay in SETTINGS.
    juce::Slider tubeKnob, warmthKnob;
    std::unique_ptr<SliderAttachment> tubeAtt, warmthAtt;
    juce::Label tubeLabel, warmthLabel;
    juce::TextButton diRecordButton { "RECORD DI" };

    // MIDI Learn: right-click any knob
    void mouseDown (const juce::MouseEvent& e) override;
    void registerKnob (juce::Slider& s, const char* paramId);

    // v0.17 Q tuner (cycfi Q BACF); recreated when the sample rate changes
    std::unique_ptr<cycfi::q::pitch_detector> qDetector;
    double qSampleRate = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessorEditor)
};
