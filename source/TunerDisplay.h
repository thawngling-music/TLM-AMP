#pragma once
#include "TLMLookAndFeel.h"
#include <functional>

// v0.17.13 (Sam): smaller plain tuner card - dark card, grey border,
// white/light-grey text only (no coloured text), -50/+50 scale,
// plain arrows, cents (or Hz) top-centre, a FIXED outer ring at the
// centre with only the inner ball moving left/right by cents
// (bright white within +-5c), big note with neighbours, Cents|Hz toggle,
// Live Tuner toggle, speaker toggle (sound on/off while tuning, beside
// the X like Sam's reference) and the 440.0 reference (432-445).
// Detection stays cycfi Q BACF in the editor; this is display + controls.
class TunerDisplay : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onClose;
    std::function<void(bool)> onLiveChanged;
    std::function<void(bool)> onSpeakerChanged;
    std::function<void(float)> onRefChanged;
    std::function<void(bool)> onShowHzChanged;

    TunerDisplay()
    {
        auto styleBtn = [this] (juce::TextButton& b)
        {
            // v0.17.13 (Sam): plain simple buttons, no gold/orange.
            b.getProperties().set ("plainButton", 1);   // TLMLookAndFeel grey pill
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff26262b));
            b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4a4a52));
            b.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffd8d8dc));
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
            addAndMakeVisible (b);
        };
        closeButton.setButtonText (juce::String::charToString ((juce::juce_wchar) 0x2715));
        styleBtn (closeButton);
        closeButton.onClick = [this] { if (onClose) onClose(); };

        centsButton.setButtonText ("Cents");
        hzButton.setButtonText ("Hz");
        centsButton.setClickingTogglesState (true);
        hzButton.setClickingTogglesState (true);
        styleBtn (centsButton);
        styleBtn (hzButton);
        centsButton.onClick = [this] { setShowHz (false, true); };
        hzButton.onClick    = [this] { setShowHz (true, true); };

        liveButton.setButtonText ("Live Tuner");
        liveButton.setClickingTogglesState (true);
        styleBtn (liveButton);
        liveButton.onClick = [this]
        {
            live = liveButton.getToggleState();
            if (onLiveChanged) onLiveChanged (live);
            repaint();
        };

        speakerButton.setTooltip ("Sound on/off while tuning");
        addAndMakeVisible (speakerButton);
        speakerButton.onClick = [this]
        {
            speaker = ! speaker;
            speakerButton.setOn (speaker);
            if (onSpeakerChanged) onSpeakerChanged (speaker);
        };

        refDown.setButtonText ("-");
        refUp.setButtonText ("+");
        styleBtn (refDown);
        styleBtn (refUp);
        refDown.onClick = [this] { setRef (refA - 1.0f, true); };
        refUp.onClick   = [this] { setRef (refA + 1.0f, true); };

        setShowHz (false, false);
        startTimerHz (30);
    }

    float getRef() const { return refA; }
    bool isLive() const { return live; }
    bool isSpeaker() const { return speaker; }
    bool isShowHz() const { return showHz; }

    void setLive (bool on)
    {
        live = on;
        liveButton.setToggleState (on, juce::dontSendNotification);
        repaint();
    }
    void setSpeaker (bool on)
    {
        speaker = on;
        speakerButton.setOn (on);
    }
    void setRef (float r, bool notify = false)
    {
        refA = juce::jlimit (432.0f, 445.0f, r);
        if (notify && onRefChanged) onRefChanged (refA);
        repaint();
    }
    void setShowHz (bool h, bool notify)
    {
        showHz = h;
        centsButton.setToggleState (! h, juce::dontSendNotification);
        hzButton.setToggleState (h, juce::dontSendNotification);
        if (notify && onShowHzChanged) onShowHzChanged (h);
        repaint();
    }

    void setReading (bool isValid, int noteNumber, float centsOff, float frequency)
    {
        valid = isValid;
        if (isValid)
        {
            note = noteNumber;
            targetCents = juce::jlimit (-50.0f, 50.0f, centsOff);
            freq = frequency;
            if (! haveDisplay) { displayCents = targetCents; haveDisplay = true; }
        }
        else
            haveDisplay = false;
        repaint();
    }

    // Pure mapping helpers (harness-tested): cents -> 0..1 across the line,
    // and the in-tune colour choice.
    static float centsToUnit (float cents)
    {
        return 0.5f + juce::jlimit (-50.0f, 50.0f, cents) / 100.0f;
    }
    // v0.17.13 (Sam): plain greyscale only - in tune is brightest
    // white, far is mid grey. Readable without colour.
    static juce::Colour centsColour (float cents)
    {
        const float a = std::abs (cents);
        if (a <= 5.0f)  return juce::Colours::white;        // in tune: bright
        if (a <= 15.0f) return juce::Colour (0xffc8c8ce);   // close: light grey
        return juce::Colour (0xff8a8a92);                   // far: mid grey
    }
    // Ball position mapping: honest linear cents, clamped, with a
    // small centre dead zone so the ball rests still when in tune.
    static float ballUnit (float cents)
    {
        const float c = juce::jlimit (-50.0f, 50.0f, cents);
        return std::abs (c) <= 2.0f ? 0.0f : c / 50.0f;   // -1..+1
    }
    static juce::String noteName (int midiNote)
    {
        static const char* names[12] = { "C", "C#/Db", "D", "D#/Eb", "E", "F",
                                         "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
        return names[((midiNote % 12) + 12) % 12];
    }

    void resized() override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const int bh = juce::jmax (22, (int) (h * 0.075f));
        closeButton.setBounds ((int) (w - h * 0.11f), (int) (h * 0.035f), (int) (h * 0.075f), bh);
        speakerButton.setBounds ((int) (w - h * 0.20f), (int) (h * 0.03f), (int) (h * 0.085f), bh);
        const int by = (int) (h * 0.875f);
        // v0.17.13: wider plain buttons so labels stay readable on
        // the smaller card (and at 70% window size).
        centsButton.setBounds ((int) (w * 0.04f), by, (int) (w * 0.11f), bh);
        hzButton.setBounds ((int) (w * 0.155f), by, (int) (w * 0.07f), bh);
        liveButton.setBounds ((int) (w * 0.40f), by, (int) (w * 0.20f), bh);
        refDown.setBounds ((int) (w * 0.775f), by, (int) (w * 0.045f), bh);
        refUp.setBounds ((int) (w * 0.93f), by, (int) (w * 0.045f), bh);
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const auto b = getLocalBounds().toFloat();
        // v0.17.13 (Sam): plain white / light grey text only.
        const auto textCol = juce::Colour (0xfff2f2f2);
        const auto dimText = juce::Colour (0xffbdbdc2);

        // shadow + dark card + plain grey border
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (5.0f, 6.0f), h * 0.045f);
        g.setColour (juce::Colour (0xff26262b));
        g.fillRoundedRectangle (b, h * 0.045f);
        g.setColour (juce::Colour (0xff6a6a72));
        g.drawRoundedRectangle (b.reduced (1.0f), h * 0.045f, 1.2f);

        g.setColour (textCol);
        g.setFont (TLMLookAndFeel::makeFont (h * 0.082f, true));
        g.drawText ("Tuner", juce::Rectangle<float> (w * 0.04f, h * 0.03f, w * 0.3f, h * 0.1f),
                    juce::Justification::centredLeft, false);

        // scale labels + arrows + readout
        const float scaleY = h * 0.27f;
        g.setFont (TLMLookAndFeel::makeFont (h * 0.058f, true));
        g.setColour (dimText);
        g.drawText ("-50", juce::Rectangle<float> (w * 0.04f, scaleY - h * 0.045f, w * 0.09f, h * 0.09f),
                    juce::Justification::centredLeft, false);
        g.drawText ("+50", juce::Rectangle<float> (w * 0.87f, scaleY - h * 0.045f, w * 0.09f, h * 0.09f),
                    juce::Justification::centredRight, false);

        const bool inTune = valid && std::abs (targetCents) <= 5.0f;
        const bool flat = valid && targetCents < -5.0f;
        const bool sharp = valid && targetCents > 5.0f;
        g.setFont (TLMLookAndFeel::makeFont (h * 0.075f, true));
        g.setColour ((flat || inTune) ? textCol : dimText.withAlpha (0.35f));
        g.drawText (">", juce::Rectangle<float> (w * 0.24f, scaleY - h * 0.05f, w * 0.06f, h * 0.1f),
                    juce::Justification::centred, false);
        g.setColour ((sharp || inTune) ? textCol : dimText.withAlpha (0.35f));
        g.drawText ("<", juce::Rectangle<float> (w * 0.70f, scaleY - h * 0.05f, w * 0.06f, h * 0.1f),
                    juce::Justification::centred, false);

        g.setColour (valid ? textCol : dimText.withAlpha (0.6f));
        g.setFont (TLMLookAndFeel::makeFont (h * 0.062f, true));
        const auto readout = ! valid ? juce::String ("--")
            : showHz ? juce::String (freq, 1) + " Hz"
                     : (targetCents >= 0.0f ? "+" : "") + juce::String (targetCents, 1);
        g.drawText (readout, juce::Rectangle<float> (w * 0.38f, scaleY - h * 0.045f, w * 0.24f, h * 0.09f),
                    juce::Justification::centred, false);

        // v0.17.13 (Sam): the outer ring stays FIXED at the centre;
        // only the inner ball moves left/right with the cents.
        const float lineY = h * 0.50f;
        const float lineL = w * 0.07f, lineR = w * 0.93f;
        g.setColour (textCol.withAlpha (0.7f));
        g.fillRect (lineL, lineY - 1.0f, lineR - lineL, 2.0f);

        const float ringCx = w * 0.5f;
        const float ringR = h * 0.155f;
        const float ballR = h * 0.048f;
        // mask the line inside the ring, then draw the fixed ring
        g.setColour (juce::Colour (0xff26262b));
        g.fillEllipse (ringCx - ringR, lineY - ringR, ringR * 2.0f, ringR * 2.0f);
        g.setColour (inTune ? juce::Colours::white : dimText);
        g.drawEllipse (ringCx - ringR, lineY - ringR, ringR * 2.0f, ringR * 2.0f,
                       inTune ? 3.0f : 2.0f);
        // small centre tick at the top of the ring
        g.fillRect (ringCx - 1.0f, lineY - ringR - h * 0.028f, 2.0f, h * 0.028f);

        // inner ball: honest linear cents mapping, clamped inside the
        // ring, small centre dead zone (ballUnit), rests centred and
        // hollow when there is no signal.
        const float travel = ringR - ballR - 3.0f;
        const float ballCx = ringCx + (valid ? ballUnit (displayCents) * travel : 0.0f);
        if (valid)
        {
            g.setColour (centsColour (displayCents));
            g.fillEllipse (ballCx - ballR, lineY - ballR, ballR * 2.0f, ballR * 2.0f);
        }
        else
        {
            g.setColour (dimText.withAlpha (0.55f));
            g.drawEllipse (ballCx - ballR, lineY - ballR, ballR * 2.0f, ballR * 2.0f, 1.6f);
        }

        // big note + neighbours
        const float noteY = h * 0.68f;
        g.setColour (valid ? juce::Colours::white : dimText.withAlpha (0.6f));
        g.setFont (TLMLookAndFeel::makeFont (h * 0.16f, true));
        g.drawText (valid ? noteName (note) : juce::String ("--"),
                    juce::Rectangle<float> (w * 0.34f, noteY, w * 0.32f, h * 0.18f),
                    juce::Justification::centred, false);
        g.setColour (dimText);
        g.setFont (TLMLookAndFeel::makeFont (h * 0.07f, true));
        g.drawText (valid ? noteName (note - 1) : juce::String(),
                    juce::Rectangle<float> (w * 0.04f, noteY + h * 0.045f, w * 0.24f, h * 0.1f),
                    juce::Justification::centredLeft, false);
        g.drawText (valid ? noteName (note + 1) : juce::String(),
                    juce::Rectangle<float> (w * 0.72f, noteY + h * 0.045f, w * 0.24f, h * 0.1f),
                    juce::Justification::centredRight, false);

        // reference pitch readout (between - / +)
        g.setColour (juce::Colour (0xff1c1c20));
        g.fillRoundedRectangle (juce::Rectangle<float> (w * 0.825f, h * 0.875f, w * 0.10f,
                                                        juce::jmax (22.0f, h * 0.075f)), 6.0f);
        g.setColour (textCol);
        g.setFont (TLMLookAndFeel::makeFont (h * 0.055f, true));
        g.drawText (juce::String (refA, 1),
                    juce::Rectangle<float> (w * 0.825f, h * 0.875f, w * 0.10f, juce::jmax (22.0f, h * 0.075f)),
                    juce::Justification::centred, false);

        if (! speaker && ! live)
        {
            g.setColour (dimText.withAlpha (0.85f));
            g.setFont (TLMLookAndFeel::makeFont (h * 0.042f, true));
            g.drawText ("OUTPUT MUTED", juce::Rectangle<float> (w * 0.04f, h * 0.135f, w * 0.3f, h * 0.05f),
                        juce::Justification::centredLeft, false);
        }
    }

private:
    // Speaker icon toggle (Sam: beside the X, like his reference photo).
    struct SpeakerButton : public juce::Button
    {
        SpeakerButton() : juce::Button ("speaker") {}
        void setOn (bool on) { isOn = on; repaint(); }
        void paintButton (juce::Graphics& g, bool highlighted, bool) override
        {
            const auto b = getLocalBounds().toFloat();
            const auto col = isOn ? juce::Colour (0xfff2f2f2)
                                  : juce::Colour (0xff8a8a92);
            if (highlighted)
            {
                g.setColour (juce::Colours::white.withAlpha (0.08f));
                g.fillRoundedRectangle (b, 6.0f);
            }
            const float cx = b.getCentreX() - b.getWidth() * 0.08f;
            const float cy = b.getCentreY();
            const float s = juce::jmin (b.getWidth(), b.getHeight());
            juce::Path sp;
            sp.startNewSubPath (cx - s * 0.32f, cy - s * 0.13f);
            sp.lineTo (cx - s * 0.12f, cy - s * 0.13f);
            sp.lineTo (cx + s * 0.14f, cy - s * 0.34f);
            sp.lineTo (cx + s * 0.14f, cy + s * 0.34f);
            sp.lineTo (cx - s * 0.12f, cy + s * 0.13f);
            sp.lineTo (cx - s * 0.32f, cy + s * 0.13f);
            sp.closeSubPath();
            g.setColour (col);
            g.fillPath (sp);
            if (isOn)
            {
                for (float rr : { 0.30f, 0.46f })
                {
                    juce::Path arc;
                    arc.addArc (cx + s * 0.10f, cy - s * rr, s * rr * 1.1f, s * rr * 2.0f,
                                -0.9f, 0.9f, true);
                    g.strokePath (arc, juce::PathStrokeType (2.2f));
                }
            }
            else
            {
                g.setColour (juce::Colour (0xffbdbdc2));
                g.drawLine (cx + s * 0.22f, cy - s * 0.26f, cx + s * 0.46f, cy + s * 0.26f, 2.4f);
                g.drawLine (cx + s * 0.46f, cy - s * 0.26f, cx + s * 0.22f, cy + s * 0.26f, 2.4f);
            }
        }
        bool isOn = false;
    };

    void timerCallback() override
    {
        // ballistic smoothing toward the target reading
        if (valid && haveDisplay && std::abs (displayCents - targetCents) > 0.05f)
        {
            displayCents += 0.35f * (targetCents - displayCents);
            repaint();
        }
    }

    bool valid = false, haveDisplay = false;
    bool live = false, speaker = false, showHz = false;
    int note = 69;
    float targetCents = 0.0f, displayCents = 0.0f, freq = 0.0f, refA = 440.0f;
    juce::TextButton closeButton, centsButton, hzButton, liveButton, refDown, refUp;
    SpeakerButton speakerButton;
};

// v0.17.13 (Sam): mini Live Tuner indicator for the bottom black bar -
// plain note letter + a plain dot that slides by cents (bright white
// in tune, grey otherwise). The indicator being visible at all means
// Live Tuner is active; the dot position is the cents reading.
class LiveTunerIndicator : public juce::Component
{
public:
    LiveTunerIndicator() { setInterceptsMouseClicks (false, false); }

    void setReading (bool isValid, int noteNumber, float centsOff)
    {
        if (isValid != valid || noteNumber != note || std::abs (centsOff - cents) > 0.5f)
        {
            valid = isValid; note = noteNumber; cents = centsOff;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const auto cream = juce::Colour (0xff3a3026);   // v0.17.19: dark ink on cream bottom bar
        g.setColour (valid ? cream : cream.withAlpha (0.35f));
        g.setFont (TLMLookAndFeel::makeFont (h * 0.62f, true));
        g.drawText (valid ? TunerDisplay::noteName (note) : juce::String ("-"),
                    juce::Rectangle<float> (0.0f, 0.0f, w * 0.34f, h),
                    juce::Justification::centredLeft, false);

        const float trackL = w * 0.40f, trackR = w * 0.97f, cy = h * 0.5f;
        g.setColour (cream.withAlpha (0.45f));
        g.fillRect (trackL, cy - 1.0f, trackR - trackL, 2.0f);
        g.setColour (cream.withAlpha (0.55f));
        g.fillRect ((trackL + trackR) * 0.5f - 1.0f, cy - h * 0.22f, 2.0f, h * 0.44f);

        const float cx = (trackL + trackR) * 0.5f
            + TunerDisplay::ballUnit (valid ? cents : 0.0f) * (trackR - trackL) * 0.5f;
        const float r = h * 0.30f;
        g.setColour (valid ? TunerDisplay::centsColour (cents)
                           : cream.withAlpha (0.30f));
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    }

private:
    bool valid = false;
    int note = 69;
    float cents = 0.0f;
};
