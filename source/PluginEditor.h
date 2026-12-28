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

// v0.17.9 (Sam, corrected): one slim monochrome level indicator
// beside each corner INPUT/OUTPUT knob, like his reference photo:
// two black vertical lines on the light background that fill from
// the bottom with the combined (max-of-channels) level. No L/R
// split and no colours. Instant attack, ~19 dB/s decay and a
// ~0.75 s peak hold (small black tick) at the 24 Hz editor timer.
class LevelIndicator : public juce::Component
{
public:
    // -60 dBFS -> empty, 0 dBFS -> full (linear in dB).
    static float levelToUnit (float db)
    {
        return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    }

    void setLevel (float db)
    {
        const float prevShown = shown, prevPeak = peak;
        shown = ballistics (shown, db, peak, holdTicks);
        if (std::abs (shown - prevShown) > 0.1f
            || std::abs (peak - prevPeak) > 0.1f)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        const float lineW = juce::jmax (1.6f, area.getWidth() * 0.22f);
        const float gap = juce::jmax (1.6f, area.getWidth() * 0.20f);
        const float totalW = lineW * 2.0f + gap;
        const float x0 = area.getCentreX() - totalW * 0.5f;
        const float fillH = area.getHeight() * levelToUnit (shown);

        for (int i = 0; i < 2; ++i)
        {
            const float x = x0 + (float) i * (lineW + gap);
            // faint full-height track, then the solid black fill
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.fillRect (x, area.getY(), lineW, area.getHeight());
            g.setColour (juce::Colours::black);
            g.fillRect (x, area.getBottom() - fillH, lineW, fillH);
        }

        // peak-hold tick across both lines (still monochrome)
        if (peak > -59.0f)
        {
            const float py = area.getBottom()
                           - area.getHeight() * levelToUnit (peak);
            g.setColour (juce::Colours::black);
            g.fillRect (x0, juce::jlimit (area.getY(), area.getBottom() - 1.6f, py),
                        totalW, 1.6f);
        }
    }

private:
    static float ballistics (float shownDb, float db, float& peakDb, int& hold)
    {
        db = juce::jlimit (-60.0f, 6.0f, db);
        if (db >= peakDb) { peakDb = db; hold = 18; }
        else if (hold > 0) --hold;
        else peakDb = juce::jmax (db, peakDb - 0.8f);
        return juce::jmax (db, shownDb - 0.8f);
    }

    float shown = -60.0f, peak = -60.0f;
    int holdTicks = 0;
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
        // v0.17.19: solid warm dark panel so cream text stays readable
        // on the Cream Warm background (was translucent black on blue).
        g.setColour (juce::Colour (0xff2e2620).withAlpha (0.94f));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (juce::Colour (0xffa07832).withAlpha (0.55f));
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
        g.setFont (TLMLookAndFeel::makeFont (8.5f, true));   // v0.17.5: EQ bottom/grid text smaller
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

// v0.17.5: INPUT CALIBRATION wizard (Sam-approved design,
// calib-preview/preview-calib-b3.png) - a frosted-glass card over
// the AMP view: semi-transparent cream tint (~40%) so the amp shows
// through, gold border, brown headings, small WHITE text with a
// subtle shadow, green peak readout, gold DONE button. NOTE: no
// real backdrop blur - JUCE has no cheap live blur of what's behind
// a component (it would mean snapshotting + blurring the editor
// every timer tick), so this is tint + sheen only; the amp stays
// visible through it exactly as approved.
// The editor feeds it live level / peak / countdown at timer rate;
// DONE/CANCEL are reported through the callbacks.
class CalibrationWizard : public juce::Component
{
public:
    CalibrationWizard()
    {
        cancelButton.setButtonText ("CANCEL");
        doneButton.setButtonText ("DONE");
        cancelButton.getProperties().set ("flatBar", 1);   // dark pill
        // DONE keeps the LookAndFeel's gold gradient (approved design)
        addAndMakeVisible (cancelButton);
        addAndMakeVisible (doneButton);
        cancelButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        cancelButton.setColour (juce::TextButton::textColourOnId,  juce::Colours::white);
        doneButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff43301d));
        doneButton.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xff43301d));
        cancelButton.onClick = [this] { if (onCancel) onCancel(); };
        doneButton.onClick   = [this] { if (onDone)   onDone(); };
        setInterceptsMouseClicks (true, true);   // modal-feeling: eats clicks to the amp
    }

    std::function<void()> onCancel, onDone;

    // levelDb = live input level, peakDb = loudest so far (both
    // after the current trim), trimDb = trim DONE would apply,
    // secondsLeft/progress01 = listening countdown.
    void setState (float levelDbIn, float peakDbIn, float trimDbIn,
                   int secondsLeftIn, float progress01In)
    {
        levelDb = levelDbIn; peakDb = peakDbIn; trimDb = trimDbIn;
        secondsLeft = secondsLeftIn; progress01 = progress01In;
        repaint();
    }

    void resized() override
    {
        const float s = (float) getWidth() / 680.0f;   // design-space scale
        auto sc = [s] (juce::Rectangle<int> r)
        {
            return juce::Rectangle<int> (juce::roundToInt (r.getX() * s),
                                         juce::roundToInt (r.getY() * s),
                                         juce::roundToInt (r.getWidth() * s),
                                         juce::roundToInt (r.getHeight() * s));
        };
        cancelButton.setBounds (sc ({ 168, 396, 160, 46 }));
        doneButton.setBounds   (sc ({ 352, 396, 160, 46 }));
    }

    void paint (juce::Graphics& g) override
    {
        using C = juce::Colour;
        const float s = (float) getWidth() / 680.0f;
        const auto card = getLocalBounds().toFloat().reduced (2.0f * s);
        const float rad = 22.0f * s;

        // frosted glass: ~40% cream tint, amp shows through
        juce::DropShadow (C (0x66000000), juce::roundToInt (18.0f * s), { 0, juce::roundToInt (8.0f * s) })
            .drawForRectangle (g, card.toNearestInt());
        g.setGradientFill (juce::ColourGradient (C (0x73f7ead0), card.getCentreX(), card.getY(),   // ~45% cream
                                                 C (0x59e8d5ae), card.getCentreX(), card.getBottom(), false)); // ~35%
        g.fillRoundedRectangle (card, rad);
        {   // glass sheen, top-left
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (card, rad);
            g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (C (0x30ffffff), card.getX(), card.getY(),
                                                     C (0x00ffffff), card.getCentreX(), card.getCentreY(), false));
            g.fillRect (card);
        }
        g.setColour (C (0xffc8a050));                       // gold border
        g.drawRoundedRectangle (card.reduced (1.0f * s), rad, 2.2f * s);
        g.setColour (C (0xfff3e3bc).withAlpha (0.65f));     // inner hairline
        g.drawRoundedRectangle (card.reduced (7.0f * s), rad - 6.0f * s, 1.1f * s);

        const auto brown = C (0xff4a3220);
        auto text = [&g, s] (const juce::String& t, float y, float h, float fontSize,
                             bool bold, C col, float kerning = 0.0f, bool shadow = true)
        {
            const auto r = juce::Rectangle<float> (30.0f * s, y * s, 620.0f * s, h * s);
            g.setFont (TLMLookAndFeel::makeFont (fontSize * s, bold, kerning));
            if (shadow)
            {
                g.setColour (C (0xff2b1c08).withAlpha (0.45f));
                g.drawText (t, r.translated (1.2f * s, 1.4f * s), juce::Justification::centred, false);
            }
            g.setColour (col);
            g.drawText (t, r, juce::Justification::centred, false);
        };

        text ("INPUT CALIBRATION", 30, 34, 27.0f, true, brown, 0.10f);
        text ("Step 1 of 1  -  takes a few seconds", 70, 20, 13.5f, false, C (0xffffffff));
        text ("Strum your guitar hard", 104, 38, 30.0f, true, brown);
        text ("Play your loudest chords, like on stage.", 146, 20, 14.5f, false, C (0xffffffff));

        // ---- live meter: -40..0 dB segments, TARGET -12..-6 outlined
        const auto meter = juce::Rectangle<float> (88.0f * s, 208.0f * s, 504.0f * s, 34.0f * s);
        auto xForDb = [meter] (float db)
        {
            return meter.getX() + meter.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 40.0f) / 40.0f);
        };
        {   // TARGET caption centred over its zone (-12..-6 dB)
            const auto r = juce::Rectangle<float> (xForDb (-9.0f) - 50.0f * s, 186.0f * s, 100.0f * s, 16.0f * s);
            g.setFont (TLMLookAndFeel::makeFont (11.0f * s, true, 0.18f));
            g.setColour (C (0xff2b1c08).withAlpha (0.45f));
            g.drawText ("TARGET", r.translated (1.0f * s, 1.2f * s), juce::Justification::centred, false);
            g.setColour (C (0xffffffff));
            g.drawText ("TARGET", r, juce::Justification::centred, false);
        }
        g.setColour (C (0xff1c1a17).withAlpha (0.92f));
        g.fillRoundedRectangle (meter.expanded (5.0f * s, 5.0f * s), 8.0f * s);
        constexpr int segs = 40;
        const float gap = 2.0f * s;
        const float segW = (meter.getWidth() - gap * (float) (segs - 1)) / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const float segDb = -40.0f + (float) i;   // segment i covers segDb..segDb+1
            const auto seg = juce::Rectangle<float> (meter.getX() + (float) i * (segW + gap),
                                                     meter.getY(), segW, meter.getHeight());
            const auto on = segDb >= -3.0f  ? C (0xffff4030)
                          : segDb >= -6.0f  ? C (0xffffb02e)
                                            : C (0xff35d653);
            const bool lit = levelDb > segDb;
            const bool peakSeg = peakDb > segDb && peakDb <= segDb + 1.0f;
            g.setColour (lit ? on : peakSeg ? on.withAlpha (0.9f) : on.withAlpha (0.16f));
            g.fillRoundedRectangle (seg, 1.5f * s);
        }
        // target zone outline + marker
        const auto zone = juce::Rectangle<float> (xForDb (-12.0f), meter.getY() - 3.0f * s,
                                                  xForDb (-6.0f) - xForDb (-12.0f), meter.getHeight() + 6.0f * s);
        g.setColour (C (0xff9fe8b0));
        g.drawRoundedRectangle (zone, 4.0f * s, 2.2f * s);
        juce::Path tri;
        const float tx = xForDb (-9.0f);
        tri.addTriangle (tx - 6.0f * s, meter.getBottom() + 12.0f * s,
                         tx + 6.0f * s, meter.getBottom() + 12.0f * s,
                         tx, meter.getBottom() + 4.0f * s);
        g.setColour (C (0xffd9a441));
        g.fillPath (tri);

        // dB scale under the meter (white, shadowed)
        g.setFont (TLMLookAndFeel::makeFont (11.5f * s, true));
        for (int dbI : { -40, -30, -20, -12, -6, 0 })
        {
            const float db = (float) dbI;
            const juce::String t = dbI == 0 ? "0dB" : juce::String (dbI);
            const auto r = juce::Rectangle<float> (xForDb (db) - 24.0f * s, meter.getBottom() + 16.0f * s,
                                                   48.0f * s, 16.0f * s);
            g.setColour (C (0xff2b1c08).withAlpha (0.45f));
            g.drawText (t, r.translated (1.0f * s, 1.2f * s), juce::Justification::centred, false);
            g.setColour (C (0xffffffff));
            g.drawText (t, r, juce::Justification::centred, false);
        }

        // peak readout: green in the target zone
        const bool havePeak = peakDb > -39.0f;
        const bool inZone = peakDb >= -12.0f && peakDb <= -6.0f;
        juce::String peakText;
        C peakCol = C (0xff2e8b3a);
        if (! havePeak)
        {
            peakText = "Waiting for your guitar...";
            peakCol = C (0xffffffff);
        }
        else if (inZone)
            peakText = "Peak so far  " + juce::String (peakDb, 1) + " dB  -  in the target zone";
        else if (peakDb < -12.0f)
        {
            peakText = "Peak so far  " + juce::String (peakDb, 1) + " dB  -  strum harder";
            peakCol = C (0xffffffff);
        }
        else
        {
            peakText = "Peak so far  " + juce::String (peakDb, 1) + " dB  -  a bit hot, that's OK";
            peakCol = C (0xffb85c14);
        }
        text (peakText, 282, 22, 15.5f, true, peakCol);
        if (havePeak)
            text ("Trim will be " + juce::String (trimDb >= 0.0f ? "+" : "") + juce::String (trimDb, 1)
                      + " dB  (target peak -9 dB)",
                  306, 18, 12.0f, false, C (0xffffffff));

        // progress bar + countdown
        const auto bar = juce::Rectangle<float> (120.0f * s, 332.0f * s, 440.0f * s, 14.0f * s);
        g.setColour (C (0xffffffff).withAlpha (0.45f));
        g.fillRoundedRectangle (bar, 7.0f * s);
        g.setColour (C (0xffd9a441));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, progress01)),
                                7.0f * s);
        text (secondsLeft > 0 ? "Listening...  " + juce::String (secondsLeft)
                              : "Tap DONE to apply, or keep strumming",
              352, 20, 13.0f, false, C (0xffffffff));

    }

private:
    juce::TextButton cancelButton, doneButton;
    float levelDb = -60.0f, peakDb = -60.0f, trimDb = 0.0f, progress01 = 0.0f;
    int secondsLeft = 10;
};


// v0.17.13 (Sam): preset dropdown opens DOWNWARD inside the plugin
// window. JUCE's default ComboBox popup uses
// withItemThatMustBeVisible(selectedId), which aligns the selected
// item over the box - with a mid-list preset selected the menu grew
// upward off the top of the window (Sam's photo). This override drops
// that, prefers downwards, and parents the menu to the editor so it
// is clipped/scrolled inside the window instead of the screen.
class PresetComboBox : public juce::ComboBox
{
public:
    void showPopup() override
    {
        auto menu = *getRootMenu();
        const int selectedId = getSelectedId();
        for (juce::PopupMenu::MenuItemIterator iterator (menu, true); iterator.next();)
        {
            auto& item = iterator.getItem();
            if (item.itemID != 0)
                item.isTicked = (item.itemID == selectedId);
        }

        auto& lf = getLookAndFeel();
        menu.setLookAndFeel (&lf);
        menu.showMenuAsync (juce::PopupMenu::Options()
                                .withTargetComponent (this)
                                .withParentComponent (getParentComponent())
                                .withPreferredPopupDirection (juce::PopupMenu::Options::PopupDirection::downwards)
                                .withMinimumWidth (getWidth())
                                .withMaximumNumColumns (1)
                                .withStandardItemHeight (juce::jmax (24, getHeight())),
                            [safe = juce::Component::SafePointer<PresetComboBox> (this)] (int result)
                            {
                                if (safe == nullptr)
                                    return;
                                safe->hidePopup();   // Escape / outside click: result 0, selection unchanged
                                if (result != 0)
                                    safe->setSelectedId (result);
                            });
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
    PresetComboBox presetBox;   // v0.17.13: downward-inside-window popup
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

    // v0.17.15 (Sam): corner INPUT / OUTPUT are the plugin's own
    // trims (plugin_input / plugin_output dB), separate from the
    // amp head's INPUT LVL / OUTPUT. Visible in every view.
    juce::Slider cornerInputKnob, cornerOutputKnob;
    std::unique_ptr<SliderAttachment> cornerInputAtt, cornerOutputAtt;
    juce::Label cornerInputLabel, cornerOutputLabel;
    juce::Label cornerInputValue, cornerOutputValue;   // v0.17.9 dB readouts under corner knobs
    void refreshCornerReadouts();

    // tuner (v0.17.9 Variant C card + Live bottom-bar indicator)
    TunerDisplay tunerDisplay;
    LiveTunerIndicator liveIndicator;
    void refreshTunerState();   // capture/mute/indicator from card+live+speaker
    PitchDetector pitchDetector;
    std::vector<float> tunerSamples;
    float smoothedNote = 0.0f;
    bool haveNote = false;
    int silentFrames = 0, tickCount = 0;

    // pedals: drive, compressor, chorus, delay, reverb (v0.17.1 - the
    // gate lives on the AMP view, doubler/env/octaver in the FXS view)
    std::vector<std::unique_ptr<PedalComponent>> pedals;
    std::vector<std::unique_ptr<PedalComponent>> fxsPedals;   // v0.17.10: ten units, two rows of five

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
    // v0.17.6: cabinet-size pills (1x12 / 2x12 / 4x12) on the cab's
    // bottom rail, same flat-bar family as the head pills.
    std::array<juce::TextButton, 3> cabSizeButtons;
    juce::ComboBox cabIrBox;   // v0.17.6 factory cab IR selector (opt-in)
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cabIrAtt;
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
    LevelIndicator inIndicator, outIndicator;   // v0.17.9 beside corner INPUT/OUTPUT knobs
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
    juce::Slider tubeKnob, warmthKnob, sagKnob;   // v0.17.10 SAG joins AMP POLISH
    std::unique_ptr<SliderAttachment> tubeAtt, warmthAtt, sagAtt;
    juce::Label tubeLabel, warmthLabel, sagLabel;
    juce::TextButton diRecordButton { "RECORD DI" };
    juce::TextButton loudMatchButton { "LOUD MATCH" };   // v0.17.10 preset loudness match
    std::unique_ptr<ButtonAttachment> loudMatchAtt;

    // v0.17.5 INPUT CALIBRATION: SETTINGS entry (in the AMP POLISH
    // panel) + wizard overlay on the AMP view. Processor API is
    // assumed (parallel DSP work) - see PluginEditor.cpp.
    juce::Label calibTitleLabel, calibTrimLabel;
    juce::TextButton calibButton { "CALIBRATE" }, calibResetButton { "RESET" };
    juce::TextButton factoryGainButton { "FACTORY HI-GAIN" };
    CalibrationWizard calibWizard;
    bool calibActive = false;
    float calibPeakDb = -60.0f;
    juce::int64 calibStartMs = 0;
    void openCalibration();
    void closeCalibration (bool apply);
    void refreshCalibReadout();

    // MIDI Learn: right-click any knob
    void mouseDown (const juce::MouseEvent& e) override;
    void registerKnob (juce::Slider& s, const char* paramId);

    // v0.17 Q tuner (cycfi Q BACF); recreated when the sample rate changes
    std::unique_ptr<cycfi::q::pitch_detector> qDetector;
    double qSampleRate = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessorEditor)
};
