#pragma once
#include "PluginProcessor.h"
#include "TLMLookAndFeel.h"

using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

//==============================================================================
// Chrome stomp switch
class FootSwitch : public juce::Button
{
public:
    FootSwitch() : juce::Button ("footswitch") { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto b = getLocalBounds().toFloat().reduced (2.0f);
        const auto c = b.getCentre();
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const float dy = down ? 1.5f : 0.0f;

        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (c.x - r + 1.0f, c.y - r + 4.0f, r * 2.0f, r * 2.0f);

        // hex nut / collar
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb9b9c2), c.x, c.y - r, juce::Colour (0xff4f4f58), c.x, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r + dy, r * 2.0f, r * 2.0f);

        // dome
        const float dr = r * 0.78f;
        const auto hi = over ? juce::Colour (0xffffffff) : juce::Colour (0xfff4f4f7);
        g.setGradientFill (juce::ColourGradient (hi, c.x - dr * 0.5f, c.y - dr * 0.7f + dy,
                                                 juce::Colour (0xff868691), c.x + dr * 0.6f, c.y + dr * 0.8f + dy, false));
        g.fillEllipse (c.x - dr, c.y - dr + dy, dr * 2.0f, dr * 2.0f);
        g.setColour (juce::Colour (0xff3d3d45));
        g.drawEllipse (c.x - dr, c.y - dr + dy, dr * 2.0f, dr * 2.0f, 1.0f);
    }
};

//==============================================================================
// Bat-handle power toggle
class PowerSwitch : public juce::Button
{
public:
    PowerSwitch() : juce::Button ("power") { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool, bool) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff8f8fa), c.x - 14.0f, c.y - 14.0f,
                                                 juce::Colour (0xff6e6e78), c.x + 14.0f, c.y + 14.0f, false));
        g.fillEllipse (c.x - 15.0f, c.y - 15.0f, 30.0f, 30.0f);
        g.setColour (juce::Colour (0xff1a1a1d));
        g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);

        // lever: up = on, down = off
        juce::Path lever;
        lever.addRoundedRectangle (-3.5f, 0.0f, 7.0f, 19.0f, 3.5f);
        const float rot = getToggleState() ? juce::MathConstants<float>::pi : 0.0f;
        const auto tf = juce::AffineTransform::rotation (rot).translated (c.x, c.y);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafafc), c.x - 4.0f, c.y, juce::Colour (0xff80808a), c.x + 4.0f, c.y, false));
        g.fillPath (lever, tf);
        g.setColour (juce::Colour (0xff2b2b30));
        g.strokePath (lever, juce::PathStrokeType (0.8f), tf);
    }
};

//==============================================================================
// Red jewel pilot lamp
class JewelLamp : public juce::Component
{
public:
    JewelLamp() { setInterceptsMouseClicks (false, false); }

    void setLevel (float newLevel)
    {
        if (std::abs (newLevel - level) > 0.01f)
        {
            level = newLevel;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float lens = 10.0f, bezel = 13.0f;
        const float lit = juce::jlimit (0.0f, 1.0f, level);

        if (lit > 0.05f)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff5a40).withAlpha (0.5f * lit), c.x, c.y,
                                                     juce::Colour (0x00ff5a40), c.x + 28.0f, c.y, true));
            g.fillEllipse (c.x - 28.0f, c.y - 28.0f, 56.0f, 56.0f);
        }

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3dc9e), c.x - bezel, c.y - bezel,
                                                 juce::Colour (0xff7d5a22), c.x + bezel, c.y + bezel, false));
        g.fillEllipse (c.x - bezel, c.y - bezel, bezel * 2.0f, bezel * 2.0f);

        const auto base = juce::Colour (0xff4a0906).interpolatedWith (juce::Colour (0xffff4a36), lit);
        g.setGradientFill (juce::ColourGradient (base.brighter (0.5f), c.x - 3.0f, c.y - 4.0f, base.darker (0.5f), c.x + lens, c.y + lens, true));
        g.fillEllipse (c.x - lens, c.y - lens, lens * 2.0f, lens * 2.0f);

        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillEllipse (c.x - 5.0f, c.y - 7.0f, 6.0f, 4.0f);
    }

private:
    float level = 0.0f;
};

//==============================================================================
// One tall metal stompbox in the classic hardware-pedal language: brushed metal
// enclosure, two large knobs flanking the LED on the top row, a third knob below,
// a bold name band across the lower middle, a chrome footswitch and the maker's
// brand line at the very bottom. Top-edge jacks (drawn) take the patch cables
// that the editor's backdrop draws between pedals.
class PedalComponent : public juce::Component
{
public:
    struct Spec
    {
        juce::String name, subtitle;
        juce::Colour top, bottom, text;      // enclosure gradient + control lettering
        juce::Colour band, bandText;         // name band across the lower middle
        const char* onId;
        std::array<const char*, 3> ids;
        std::array<const char*, 3> labels;
    };

    PedalComponent (juce::AudioProcessorValueTreeState& apvts, const Spec& s, juce::Component* popupParent)
        : spec (s)
    {
        for (size_t i = 0; i < 3; ++i)
        {
            auto& k = knobs[i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
            k.getProperties().set ("knob", "pedal");
            k.setPopupDisplayEnabled (true, true, popupParent);
            addAndMakeVisible (k);
            attachments[i] = std::make_unique<SliderAttachment> (apvts, spec.ids[i], k);
        }

        addAndMakeVisible (footSwitch);
        onAttachment = std::make_unique<ButtonAttachment> (apvts, spec.onId, footSwitch);
    }

    // called from the editor timer so the LED follows host automation / preset changes
    void pollLed()
    {
        const bool on = footSwitch.getToggleState();
        if (on != ledOn)
        {
            ledOn = on;
            repaint();
        }
    }

    // knob geometry shared by resized() and paint(): two large knobs on the top
    // row (LED between them), the third knob centred below
    static juce::Point<float> knobCentre (int i, float w)
    {
        static constexpr float xs[3] = { 0.2625f, 0.7375f, 0.5f };
        static constexpr float ys[3] = { 46.0f, 46.0f, 116.0f };
        return { w * xs[i], ys[i] };
    }

    static constexpr int knobSize (int i) { return i < 2 ? 54 : 48; }

    void resized() override
    {
        const float w = (float) getWidth();
        for (size_t i = 0; i < 3; ++i)
        {
            const auto c = knobCentre ((int) i, w);
            const int s = knobSize ((int) i);
            knobs[i].setBounds (juce::Rectangle<int> (s, s).withCentre (c.toInt()));
        }
        footSwitch.setBounds (juce::Rectangle<int> (44, 44).withCentre ({ getWidth() / 2, 225 }));
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (3.0f);
        const float w = (float) getWidth();

        // shadow
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0.0f, 5.0f), 12.0f);

        // enclosure: brushed metal - vertical colour gradient, a soft cylindrical
        // sheen across the face and fine vertical brushing, all clipped to the body
        g.setGradientFill (juce::ColourGradient (spec.top, 0.0f, r.getY(), spec.bottom, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (r, 12.0f);
            g.reduceClipRegion (clip);

            juce::ColourGradient sheen (juce::Colours::black.withAlpha (0.16f), r.getX(), 0.0f,
                                        juce::Colours::black.withAlpha (0.16f), r.getRight(), 0.0f, false);
            sheen.addColour (0.28, juce::Colours::white.withAlpha (0.13f));
            sheen.addColour (0.55, juce::Colours::transparentWhite);
            sheen.addColour (0.85, juce::Colours::black.withAlpha (0.08f));
            g.setGradientFill (sheen);
            g.fillRect (r);

            juce::Random rng (spec.name.hashCode());
            for (int i = 0; i < 260; ++i)
            {
                const float x = r.getX() + rng.nextFloat() * r.getWidth();
                g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.028f + rng.nextFloat() * 0.03f));
                g.fillRect (x, r.getY(), 1.0f, r.getHeight());
            }
            for (int i = 0; i < 500; ++i)   // faint metal grain
            {
                const float x = r.getX() + rng.nextFloat() * r.getWidth();
                const float y = r.getY() + rng.nextFloat() * r.getHeight();
                g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (rng.nextFloat() * 0.07f));
                g.fillRect (x, y, 1.0f, 1.0f);
            }

            // top edge catch-light
            g.setColour (juce::Colours::white.withAlpha (0.20f));
            g.fillRect (r.getX() + 8.0f, r.getY(), r.getWidth() - 16.0f, 1.5f);
        }

        // bevel
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.drawRoundedRectangle (r.reduced (1.0f), 11.0f, 1.2f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 12.0f, 1.5f);

        // top-edge jack sockets: the backdrop's patch-cable plugs land on these
        for (float jx : { 30.0f, w - 30.0f })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9e9ee), jx - 6.0f, 0.0f, juce::Colour (0xff5d5d66), jx + 6.0f, 10.0f, false));
            g.fillEllipse (jx - 7.5f, -2.0f, 15.0f, 15.0f);
            g.setColour (juce::Colour (0xff101013));
            g.fillEllipse (jx - 4.0f, 1.5f, 8.0f, 8.0f);
        }

        // screws
        for (auto p : { juce::Point<float> (r.getX() + 11.0f, r.getY() + 15.0f), juce::Point<float> (r.getRight() - 11.0f, r.getY() + 15.0f),
                        juce::Point<float> (r.getX() + 11.0f, r.getBottom() - 11.0f), juce::Point<float> (r.getRight() - 11.0f, r.getBottom() - 11.0f) })
            drawScrew (g, p);

        // knob ticks + labels
        for (size_t i = 0; i < 3; ++i)
        {
            const auto c = knobCentre ((int) i, w);
            const float tickR = (float) knobSize ((int) i) * 0.5f - 2.0f + 5.5f;
            g.setColour (spec.text.withAlpha (0.75f));
            for (int t = 0; t <= 10; ++t)
            {
                const float a = juce::degreesToRadians (225.0f) + (float) t / 10.0f * juce::degreesToRadians (270.0f);
                const float sn = std::sin (a), cs = -std::cos (a);
                const float rr = (t % 5 == 0) ? 1.6f : 1.0f;
                g.fillEllipse (c.x + sn * tickR - rr * 0.5f, c.y + cs * tickR - rr * 0.5f, rr, rr);
            }
            g.setFont (TLMLookAndFeel::makeFont (8.5f, true, 0.08f));
            g.drawText (spec.labels[i], juce::Rectangle<int> ((int) c.x - 32, (int) c.y + (i < 2 ? 34 : 30), 64, 13), juce::Justification::centred, false);
        }

        // LED, between the two top knobs
        const juce::Point<float> led (w * 0.5f, 46.0f);
        if (ledOn)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff4030).withAlpha (0.55f), led.x, led.y,
                                                     juce::Colour (0x00ff4030), led.x + 20.0f, led.y, true));
            g.fillEllipse (led.x - 20.0f, led.y - 20.0f, 40.0f, 40.0f);
        }
        g.setColour (juce::Colour (0xff2a2a2e));
        g.fillEllipse (led.x - 7.0f, led.y - 7.0f, 14.0f, 14.0f);
        g.setColour (ledOn ? juce::Colour (0xffff5a46) : juce::Colour (0xff4a1410));
        g.fillEllipse (led.x - 5.0f, led.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (ledOn ? 0.55f : 0.2f));
        g.fillEllipse (led.x - 3.0f, led.y - 4.0f, 3.5f, 2.5f);

        // bold name band across the lower middle, with the pedal's name
        auto band = juce::Rectangle<float> (12.0f, 164.0f, w - 24.0f, 38.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (band.translated (0.0f, 2.0f), 4.0f);
        g.setGradientFill (juce::ColourGradient (spec.band.brighter (0.12f), 0.0f, band.getY(), spec.band.darker (0.25f), 0.0f, band.getBottom(), false));
        g.fillRoundedRectangle (band, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (band.reduced (0.75f), 4.0f, 1.0f);
        g.setColour (spec.bandText);
        g.setFont (TLMLookAndFeel::makeFont (15.5f, true, 0.10f));
        g.drawText (spec.name.toUpperCase(), band.toNearestInt(), juce::Justification::centred, false);

        // maker's brand line at the very bottom
        g.setColour (spec.text.withAlpha (0.85f));
        g.setFont (TLMLookAndFeel::makeFont (7.5f, true, 0.22f));
        g.drawText (spec.subtitle, juce::Rectangle<int> (0, 247, (int) w, 11), juce::Justification::centred, false);
    }

private:
    static void drawScrew (juce::Graphics& g, juce::Point<float> c)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9e9ee), c.x - 3.0f, c.y - 3.0f, juce::Colour (0xff6c6c75), c.x + 3.0f, c.y + 3.0f, false));
        g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
        g.setColour (juce::Colour (0xff2b2b30));
        g.drawLine (c.x - 2.5f, c.y - 0.5f, c.x + 2.5f, c.y + 0.5f, 1.0f);
    }

    Spec spec;
    std::array<juce::Slider, 3> knobs;
    std::array<std::unique_ptr<SliderAttachment>, 3> attachments;
    FootSwitch footSwitch;
    std::unique_ptr<ButtonAttachment> onAttachment;
    bool ledOn = false;
};
