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
class PedalComponent;

// Callbacks for dragging a pedal to a different slot (v0.8). Implemented by the
// editor, which owns the slot layout; the pedal itself only reports the gesture.
// The drag is VISUAL only - it never changes the audio chain order.
struct PedalDragHandler
{
    virtual ~PedalDragHandler() = default;
    virtual void pedalDragStarted (PedalComponent& pedal) = 0;
    virtual void pedalDragEnded   (PedalComponent& pedal) = 0;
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
        juce::Colour band, bandText;         // (v0.13: no name band any more - kept for layout compat)
        const char* onId;
        std::array<const char*, 3> ids;
        std::array<const char*, 3> labels;
        bool showGr = false;                 // v0.13: compressor only - blue gain-reduction LED row (LAST: the editor's Spec list passes it last)
    };

    PedalComponent (juce::AudioProcessorValueTreeState& apvts, const Spec& s, juce::Component* popupParent,
                    PedalDragHandler* dragHandlerIn = nullptr)
        : spec (s), dragHandler (dragHandlerIn)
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

    // v0.13: the editor timer feeds the compressor's measured gain
    // reduction (dB) here for its LED meter row.
    void setCompGr (float db)
    {
        if (std::abs (db - grDb) > 0.4f)
        {
            grDb = db;
            repaint();
        }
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

    // --- v0.8 drag to rearrange ---------------------------------------------------
    // Only clicks that land on the pedal's own painted body reach these handlers -
    // the knobs and the footswitch are child components and keep their own mouse
    // behaviour (rotary drag, stomp). Dragging is horizontal, along the pedal row;
    // the editor works out the drop slot and re-lays out the row on mouse-up.
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (dragHandler == nullptr || ! e.mods.isLeftButtonDown())
            return;

        dragging = true;
        dragOrigX = getX();
        if (auto* parent = getParentComponent())
            dragStartParentX = e.getEventRelativeTo (parent).getPosition().x;

        toFront (false);   // float above its neighbours while carried
        repaint();
        dragHandler->pedalDragStarted (*this);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;

        auto* parent = getParentComponent();
        if (parent == nullptr)
            return;

        const int dx = e.getEventRelativeTo (parent).getPosition().x - dragStartParentX;
        const int newX = juce::jlimit (0, juce::jmax (0, parent->getWidth() - getWidth()), dragOrigX + dx);
        setTopLeftPosition (newX, getY());
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::ignoreUnused (e);
        if (! dragging)
            return;

        dragging = false;
        repaint();
        if (dragHandler != nullptr)
            dragHandler->pedalDragEnded (*this);
    }

    bool isBeingDragged() const { return dragging; }

    // knob geometry shared by resized() and paint(): two large knobs on the top
    // row (LED between them), the third knob centred below. All geometry is
    // defined at the reference size 160x260 and scaled by the component's actual
    // bounds, so the same drawing works at any pedal size (185x300 in v0.8).
    static float yScaleFor (float h) { return h / 260.0f; }

    static juce::Point<float> knobCentre (int i, float w, float h)
    {
        static constexpr float xs[3] = { 0.2625f, 0.7375f, 0.5f };
        static constexpr float ys[3] = { 46.0f, 46.0f, 116.0f };
        return { w * xs[i], ys[i] * yScaleFor (h) };
    }

    static int knobSize (int i, float w) { return (int) std::lround ((i < 2 ? 54.0f : 48.0f) * (w / 160.0f)); }

    void resized() override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        for (size_t i = 0; i < 3; ++i)
        {
            const auto c = knobCentre ((int) i, w, h);
            const int s = knobSize ((int) i, w);
            knobs[i].setBounds (juce::Rectangle<int> (s, s).withCentre (c.toInt()));
        }
        const int fs = (int) std::lround (44.0f * (w / 160.0f));
        footSwitch.setBounds (juce::Rectangle<int> (fs, fs).withCentre ({ getWidth() / 2, (int) std::lround (225.0f * yScaleFor (h)) }));
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (3.0f);
        const float w = (float) getWidth(), h = (float) getHeight();
        const float yS = yScaleFor (h);            // v0.8: vertical offsets scale with the pedal's height
        const float wS = w / 160.0f;               // ...and font sizes with its width

        // shadow (deeper and lower while the pedal is being carried, v0.8)
        g.setColour (juce::Colours::black.withAlpha (dragging ? 0.62f : 0.45f));
        g.fillRoundedRectangle (r.translated (0.0f, dragging ? 10.0f : 5.0f), 12.0f);

        // enclosure: brushed metal - vertical colour gradient, a soft cylindrical
        // sheen across the face and fine vertical brushing, all clipped to the body.
        // v0.8: the finish is pushed more saturated and glossier ("wet" look) than
        // the dry matte v0.7 rendering - richer colour, stronger sheen and a
        // distinct vertical gloss streak down the face.
        // v0.13: matte solid nature tones (Sam) - no saturation push, the
        // colours in the Spec are used as-is.
        const auto bodyTop = spec.top;
        const auto bodyBot = spec.bottom;
        g.setGradientFill (juce::ColourGradient (bodyTop, 0.0f, r.getY(), bodyBot, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (r, 12.0f);
            g.reduceClipRegion (clip);

            juce::ColourGradient sheen (juce::Colours::black.withAlpha (0.10f), r.getX(), 0.0f,
                                        juce::Colours::black.withAlpha (0.10f), r.getRight(), 0.0f, false);
            sheen.addColour (0.28, juce::Colours::white.withAlpha (0.09f));   // v0.13: matte - just a breath of sheen
            sheen.addColour (0.55, juce::Colours::white.withAlpha (0.02f));
            sheen.addColour (0.85, juce::Colours::black.withAlpha (0.05f));
            g.setGradientFill (sheen);
            g.fillRect (r);

            // (v0.13: the v0.8 gloss streak is gone - matte finish)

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

            // top edge catch-light (soft in v0.13) + a floor bounce along the bottom
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRect (r.getX() + 8.0f, r.getY(), r.getWidth() - 16.0f, 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (r.getX() + 10.0f, r.getBottom() - 3.0f, r.getWidth() - 20.0f, 2.0f);
        }

        // bevel
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.drawRoundedRectangle (r.reduced (1.0f), 11.0f, 1.2f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 12.0f, 1.5f);

        // while carried, a bright rim so the lifted pedal reads clearly (v0.8)
        if (dragging)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawRoundedRectangle (r.reduced (0.75f), 11.5f, 1.8f);
        }

        // top-edge jack sockets: the backdrop's patch-cable plugs land on these
        // (x positions are width fractions, matching AmpLayout::pedalJackIn/Out)
        for (float jx : { w * 0.1892f, w * (1.0f - 0.1892f) })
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
            const auto c = knobCentre ((int) i, w, h);
            const float tickR = (float) knobSize ((int) i, w) * 0.5f - 2.0f + 5.5f;
            g.setColour (spec.text.withAlpha (0.75f));
            for (int t = 0; t <= 10; ++t)
            {
                const float a = juce::degreesToRadians (225.0f) + (float) t / 10.0f * juce::degreesToRadians (270.0f);
                const float sn = std::sin (a), cs = -std::cos (a);
                const float rr = (t % 5 == 0) ? 1.6f : 1.0f;
                g.fillEllipse (c.x + sn * tickR - rr * 0.5f, c.y + cs * tickR - rr * 0.5f, rr, rr);
            }
            g.setFont (TLMLookAndFeel::makeFont (8.5f, true, 0.08f));
            g.drawText (spec.labels[i], juce::Rectangle<int> ((int) c.x - 32, (int) c.y + (int) std::lround ((i < 2 ? 34.0f : 30.0f) * yS), 64, 13), juce::Justification::centred, false);
        }

        // LED, between the two top knobs
        const juce::Point<float> led (w * 0.5f, 46.0f * yS);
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

        // v0.13: the name is plain printed text now (Sam) - no banner plate.
        g.setColour (spec.text);
        g.setFont (TLMLookAndFeel::makeFont (15.5f * wS, true, 0.10f));
        g.drawText (spec.name.toUpperCase(), juce::Rectangle<int> (0, (int) std::lround (148.0f * yS), (int) w, 22), juce::Justification::centred, false);

        // v0.13: compressor gain-reduction meter - a row of blue LEDs lit
        // by the processor's measured GR (0..20 dB across 8 LEDs).
        if (spec.showGr)
        {
            const int lit = juce::jlimit (0, 8, (int) std::lround (grDb / 20.0f * 8.0f));
            const float rowY = 181.0f * yS, spacing = 13.0f * wS, x0 = w * 0.5f - spacing * 3.5f;
            g.setColour (spec.text.withAlpha (0.75f));
            g.setFont (TLMLookAndFeel::makeFont (6.5f, true, 0.18f));
            g.drawText ("GAIN REDUCTION", juce::Rectangle<int> (0, (int) std::lround (168.0f * yS), (int) w, 9), juce::Justification::centred, false);
            for (int i = 0; i < 8; ++i)
            {
                const float lx = x0 + (float) i * spacing;
                g.setColour (juce::Colour (0xff10131c));
                g.fillEllipse (lx - 4.0f, rowY - 4.0f, 8.0f, 8.0f);
                g.setColour (i < lit ? juce::Colour (0xff5aa2ff) : juce::Colour (0xff223349));
                g.fillEllipse (lx - 3.0f, rowY - 3.0f, 6.0f, 6.0f);
            }
        }

        // v0.13: small gold script TLM above the footswitch, on every pedal
        // (same script + gold as the amp panel logo).
        g.setColour (juce::Colour (0xffc9a227));
        g.setFont (TLMLookAndFeel::makeScript (16.0f * wS));
        g.drawText ("TLM", juce::Rectangle<int> (0, (int) std::lround ((spec.showGr ? 190.0f : 184.0f) * yS), (int) w, 18), juce::Justification::centred, false);

        // maker's brand line at the very bottom
        g.setColour (spec.text.withAlpha (0.85f));
        g.setFont (TLMLookAndFeel::makeFont (7.5f, true, 0.22f));
        g.drawText (spec.subtitle, juce::Rectangle<int> (0, (int) std::lround (247.0f * yS), (int) w, 11), juce::Justification::centred, false);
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
    float grDb = 0.0f;   // v0.13: compressor gain reduction for the LED row
    std::array<juce::Slider, 3> knobs;
    std::array<std::unique_ptr<SliderAttachment>, 3> attachments;
    FootSwitch footSwitch;
    std::unique_ptr<ButtonAttachment> onAttachment;
    bool ledOn = false;

    // v0.8 drag-to-rearrange state
    PedalDragHandler* dragHandler = nullptr;
    bool dragging = false;
    int dragOrigX = 0, dragStartParentX = 0;
};
