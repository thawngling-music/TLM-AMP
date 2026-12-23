#pragma once
#include "TLMLookAndFeel.h"
#include <functional>

// v0.17.9 (Sam-approved Variant C): tuner overlay card in TLM styling -
// dark card, gold border, -50/+50 scale, green arrows, cents (or Hz)
// top-centre, a large circle sliding along a line (green within +-5c,
// amber/red outside), big note with neighbours, Cents|Hz toggle,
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
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1c1c20));
            b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4a4a52));
            b.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffb8b4ac));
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
    static juce::Colour centsColour (float cents)
    {
        const float a = std::abs (cents);
        if (a <= 5.0f)  return juce::Colour (0xff3ddc5a);   // green: in tune
        if (a <= 15.0f) return juce::Colour (0xffffb04a);   // amber: close
        return juce::Colour (0xffff5a46);                   // red: far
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
        centsButton.setBounds ((int) (w * 0.035f), by, (int) (w * 0.085f), bh);
        hzButton.setBounds ((int) (w * 0.122f), by, (int) (w * 0.06f), bh);
        liveButton.setBounds ((int) (w * 0.42f), by, (int) (w * 0.16f), bh);
        refDown.setBounds ((int) (w * 0.795f), by, (int) (w * 0.032f), bh);
        refUp.setBounds ((int) (w * 0.93f), by, (int) (w * 0.032f), bh);
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const auto b = getLocalBounds().toFloat();
        const auto cream = juce::Colour (0xfff5eeda);
        const auto dimText = juce::Colour (0xffb8b4ac);
        const auto green = juce::Colour (0xff3ddc5a);

        // shadow + dark card + gold border
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (6.0f, 8.0f), h * 0.045f);
        g.setColour (juce::Colour (0xff26262b));
        g.fillRoundedRectangle (b, h * 0.045f);
        g.setColour (juce::Colour (0xffc9a24d));
        g.drawRoundedRectangle (b.reduced (1.0f), h * 0.045f, 1.6f);

        g.setColour (cream);
        g.setFont (TLMLookAndFeel::makeFont (h * 0.075f, true));
        g.drawText ("Tuner", juce::Rectangle<float> (w * 0.035f, h * 0.03f, w * 0.3f, h * 0.09f),
                    juce::Justification::centredLeft, false);

        // scale labels + arrows + readout
        const float scaleY = h * 0.30f;
        g.setFont (TLMLookAndFeel::makeFont (h * 0.052f, true));
        g.setColour (dimText);
        g.drawText ("-50", juce::Rectangle<float> (w * 0.035f, scaleY - h * 0.04f, w * 0.09f, h * 0.08f),
                    juce::Justification::centredLeft, false);
        g.drawText ("+50", juce::Rectangle<float> (w * 0.875f, scaleY - h * 0.04f, w * 0.09f, h * 0.08f),
                    juce::Justification::centredRight, false);

        const bool inTune = valid && std::abs (targetCents) <= 5.0f;
        const bool flat = valid && targetCents < -5.0f;
        const bool sharp = valid && targetCents > 5.0f;
        g.setFont (TLMLookAndFeel::makeFont (h * 0.07f, true));
        g.setColour ((flat || inTune) ? green : dimText.withAlpha (0.35f));
        g.drawText (">", juce::Rectangle<float> (w * 0.24f, scaleY - h * 0.045f, w * 0.06f, h * 0.09f),
                    juce::Justification::centred, false);
        g.setColour ((sharp || inTune) ? green : dimText.withAlpha (0.35f));
        g.drawText ("<", juce::Rectangle<float> (w * 0.70f, scaleY - h * 0.045f, w * 0.06f, h * 0.09f),
                    juce::Justification::centred, false);

        g.setColour (valid ? cream : dimText.withAlpha (0.5f));
        g.setFont (TLMLookAndFeel::makeFont (h * 0.055f, true));
        const auto readout = ! valid ? juce::String ("--")
            : showHz ? juce::String (freq, 1) + " Hz"
                     : (targetCents >= 0.0f ? "+" : "") + juce::String (targetCents, 1);
        g.drawText (readout, juce::Rectangle<float> (w * 0.38f, scaleY - h * 0.04f, w * 0.24f, h * 0.08f),
                    juce::Justification::centred, false);

        // line + sliding circle
        const float lineY = h * 0.52f;
        const float lineL = w * 0.07f, lineR = w * 0.93f;
        g.setColour (cream.withAlpha (0.85f));
        g.fillRect (lineL, lineY - 1.2f, lineR - lineL, 2.4f);
        // centre tick
        g.fillRect (w * 0.5f - 1.0f, lineY - h * 0.035f, 2.0f, h * 0.07f);

        const float cx = lineL + centsToUnit (valid ? displayCents : 0.0f) * (lineR - lineL);
        const float r = h * 0.085f;
        const auto col = valid ? centsColour (displayCents) : dimText.withAlpha (0.4f);
        if (valid && inTune)
        {
            g.setColour (green.withAlpha (0.25f));
            g.fillEllipse (cx - r * 1.45f, lineY - r * 1.45f, r * 2.9f, r * 2.9f);
        }
        g.setColour (juce::Colour (0xff26262b));
        g.fillEllipse (cx - r * 1.18f, lineY - r * 1.18f, r * 2.36f, r * 2.36f);
        g.setColour (cream);
        g.drawEllipse (cx - r * 1.18f, lineY - r * 1.18f, r * 2.36f, r * 2.36f, 2.0f);
        g.setColour (col);
        g.fillEllipse (cx - r, lineY - r, r * 2.0f, r * 2.0f);

        // big note + neighbours
        const float noteY = h * 0.66f;
        g.setColour (valid ? juce::Colours::white : dimText.withAlpha (0.5f));
        g.setFont (TLMLookAndFeel::makeFont (h * 0.17f, true));
        g.drawText (valid ? noteName (note) : juce::String ("--"),
                    juce::Rectangle<float> (w * 0.34f, noteY, w * 0.32f, h * 0.19f),
                    juce::Justification::centred, false);
        g.setColour (dimText);
        g.setFont (TLMLookAndFeel::makeFont (h * 0.075f, true));
        g.drawText (valid ? noteName (note - 1) : juce::String(),
                    juce::Rectangle<float> (w * 0.035f, noteY + h * 0.055f, w * 0.24f, h * 0.1f),
                    juce::Justification::centredLeft, false);
        g.drawText (valid ? noteName (note + 1) : juce::String(),
                    juce::Rectangle<float> (w * 0.725f, noteY + h * 0.055f, w * 0.24f, h * 0.1f),
                    juce::Justification::centredRight, false);

        // reference pitch readout (between - / +)
        g.setColour (juce::Colour (0xff1c1c20));
        g.fillRoundedRectangle (juce::Rectangle<float> (w * 0.83f, h * 0.875f, w * 0.097f,
                                                        juce::jmax (22.0f, h * 0.075f)), 6.0f);
        g.setColour (cream);
        g.setFont (TLMLookAndFeel::makeFont (h * 0.05f, true));
        g.drawText (juce::String (refA, 1),
                    juce::Rectangle<float> (w * 0.83f, h * 0.875f, w * 0.097f, juce::jmax (22.0f, h * 0.075f)),
                    juce::Justification::centred, false);

        if (! speaker && ! live)
        {
            g.setColour (dimText.withAlpha (0.75f));
            g.setFont (TLMLookAndFeel::makeFont (h * 0.038f, true));
            g.drawText ("OUTPUT MUTED", juce::Rectangle<float> (w * 0.035f, h * 0.125f, w * 0.3f, h * 0.05f),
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
            const auto col = isOn ? juce::Colour (0xfff5eeda)
                                  : juce::Colour (0xff8a867e);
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
                g.setColour (juce::Colour (0xffff5a46));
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

// v0.17.9 (Sam's photo): mini Live Tuner indicator for the bottom black
// bar - note letter + a dot that slides/colours by cents (green in tune).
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
        const auto cream = juce::Colour (0xfff5eeda);
        g.setColour (valid ? cream : cream.withAlpha (0.35f));
        g.setFont (TLMLookAndFeel::makeFont (h * 0.62f, true));
        g.drawText (valid ? TunerDisplay::noteName (note) : juce::String ("-"),
                    juce::Rectangle<float> (0.0f, 0.0f, w * 0.34f, h),
                    juce::Justification::centredLeft, false);

        const float trackL = w * 0.40f, trackR = w * 0.97f, cy = h * 0.5f;
        g.setColour (cream.withAlpha (0.30f));
        g.fillRect (trackL, cy - 1.0f, trackR - trackL, 2.0f);
        g.setColour (cream.withAlpha (0.55f));
        g.fillRect ((trackL + trackR) * 0.5f - 1.0f, cy - h * 0.22f, 2.0f, h * 0.44f);

        const float cx = trackL + TunerDisplay::centsToUnit (valid ? cents : 0.0f) * (trackR - trackL);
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
