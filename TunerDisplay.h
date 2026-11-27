#pragma once
#include "TLMLookAndFeel.h"

// Chromatic tuner readout. It sits over the grille cloth while the tuner is on.
class TunerDisplay : public juce::Component
{
public:
    TunerDisplay()
    {
        refDown.setButtonText ("-");
        refUp.setButtonText ("+");
        addAndMakeVisible (refDown);
        addAndMakeVisible (refUp);
        refDown.onClick = [this] { setRef (refA - 1.0f); };
        refUp.onClick   = [this] { setRef (refA + 1.0f); };
    }

    float getRef() const { return refA; }

    void setReading (bool isValid, int noteNumber, float centsOff, float frequency)
    {
        if (isValid != valid || noteNumber != note || std::abs (centsOff - cents) > 0.4f || std::abs (frequency - freq) > 0.05f)
        {
            valid = isValid; note = noteNumber; cents = centsOff; freq = frequency;
            repaint();
        }
    }

    void resized() override
    {
        refDown.setBounds (getWidth() - 96, getHeight() - 36, 26, 24);
        refUp.setBounds (getWidth() - 36, getHeight() - 36, 26, 24);
    }

    void paint (juce::Graphics& g) override
    {
        using F = TLMLookAndFeel;
        const auto b = getLocalBounds().toFloat();
        const auto green = juce::Colour (0xff6dff7a);

        g.setColour (F::vfdBlack);
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (F::gold.darker (0.4f));
        g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.5f);

        const bool inTune = valid && std::abs (cents) < 5.0f;
        const auto lit = inTune ? green : F::amber;
        const auto dim = F::amber.withAlpha (0.22f);
        const auto mono = [] (float size) { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold)); };

        g.setFont (mono (9.5f));
        g.setColour (dim.withAlpha (0.8f));
        g.drawText ("TUNER   OUTPUT MUTED", juce::Rectangle<int> (16, 6, 200, 12), juce::Justification::centredLeft, false);

        // note name
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        g.setFont (mono (64.0f));
        g.setColour (valid ? lit : dim);
        g.drawText (valid ? juce::String (names[((note % 12) + 12) % 12]) : juce::String ("--"),
                    juce::Rectangle<int> (24, 14, 130, 80), juce::Justification::centredLeft, false);
        if (valid)
        {
            g.setFont (mono (22.0f));
            g.drawText (juce::String (note / 12 - 1), juce::Rectangle<int> (150, 54, 40, 30), juce::Justification::centredLeft, false);
        }

        // cents scale
        const float cx = (float) getWidth() * 0.5f;
        const float scale = 4.4f;      // px per cent
        const float baseY = 80.0f;
        for (int c = -50; c <= 50; c += 10)
        {
            const float h = c == 0 ? 34.0f : (std::abs (c) == 50 ? 24.0f : 15.0f);
            g.setColour (c == 0 ? lit.withAlpha (valid ? 0.9f : 0.3f) : F::amber.withAlpha (0.55f));
            g.fillRect (cx + (float) c * scale - 0.75f, baseY - h, 1.5f, h);
        }
        g.setFont (mono (9.0f));
        g.setColour (F::amber.withAlpha (0.6f));
        g.drawText ("-50", juce::Rectangle<float> (cx - 50.0f * scale - 18.0f, baseY + 4.0f, 36.0f, 12.0f), juce::Justification::centred, false);
        g.drawText ("0",   juce::Rectangle<float> (cx - 18.0f, baseY + 4.0f, 36.0f, 12.0f), juce::Justification::centred, false);
        g.drawText ("+50", juce::Rectangle<float> (cx + 50.0f * scale - 18.0f, baseY + 4.0f, 36.0f, 12.0f), juce::Justification::centred, false);

        if (valid)
        {
            const float nx = cx + juce::jlimit (-50.0f, 50.0f, cents) * scale;
            g.setColour (lit.withAlpha (0.25f));
            g.fillRoundedRectangle (nx - 6.0f, 22.0f, 12.0f, 58.0f, 4.0f);
            g.setColour (lit);
            g.fillRoundedRectangle (nx - 2.0f, 24.0f, 4.0f, 54.0f, 2.0f);
        }

        // flat / sharp / in-tune lamps
        g.setFont (mono (15.0f));
        g.setColour (valid && cents < -5.0f ? F::amber : dim);
        g.drawText ("FLAT", juce::Rectangle<int> ((int) (cx - 50.0f * scale) - 82, 40, 70, 20), juce::Justification::centredRight, false);
        g.setColour (valid && cents > 5.0f ? F::amber : dim);
        g.drawText ("SHARP", juce::Rectangle<int> ((int) (cx + 50.0f * scale) + 12, 40, 70, 20), juce::Justification::centredLeft, false);
        g.setColour (inTune ? green : dim);
        g.drawText ("IN TUNE", juce::Rectangle<int> ((int) cx - 50, 6, 100, 16), juce::Justification::centred, false);

        // frequency + reference pitch
        g.setFont (mono (16.0f));
        g.setColour (valid ? F::amber : dim);
        g.drawText (valid ? juce::String (freq, 1) + " Hz" : juce::String ("--- Hz"),
                    juce::Rectangle<int> (getWidth() - 150, 16, 134, 22), juce::Justification::centredRight, false);
        g.setFont (mono (11.0f));
        g.setColour (F::amber.withAlpha (0.8f));
        g.drawText ("A4 = " + juce::String ((int) refA), juce::Rectangle<int> (getWidth() - 96, getHeight() - 58, 96, 16), juce::Justification::centred, false);
    }

private:
    void setRef (float newRef)
    {
        refA = juce::jlimit (430.0f, 450.0f, newRef);
        repaint();
    }

    bool valid = false;
    int note = 69;
    float cents = 0.0f, freq = 0.0f, refA = 440.0f;
    juce::TextButton refDown, refUp;
};
