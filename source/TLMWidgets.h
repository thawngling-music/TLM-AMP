#pragma once
#include "PluginProcessor.h"
#include "TLMLookAndFeel.h"
#include "BinaryData.h"   // v0.15: pedal body artwork (rendered from the approved design)

using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

//==============================================================================
// v0.15: the pedal BODIES are rendered artwork (Sam asked for the
// images, exactly like the final approved preview) - cream enclosure,
// gold script, name band and patterned plate are baked in. The knobs,
// footswitch, LED, meter and captions stay live in code on top.
// Repo file names: pedal-gate.png / pedal-drive.png / pedal-comp.png /
// pedal-chorus.png / pedal-delay.png / pedal-reverb.png; JUCE's symbol
// rule ('-' dropped, '.' -> '_', case kept) gives the names below.
struct PedalArt
{
    static juce::Image body (int index)
    {
        static juce::Image imgs[6];
        static bool loaded = false;
        if (! loaded)
        {
            loaded = true;
            imgs[0] = juce::ImageFileFormat::loadFrom (BinaryData::pedalgate_png,   (size_t) BinaryData::pedalgate_pngSize);
            imgs[1] = juce::ImageFileFormat::loadFrom (BinaryData::pedaldrive_png,  (size_t) BinaryData::pedaldrive_pngSize);
            imgs[2] = juce::ImageFileFormat::loadFrom (BinaryData::pedalcomp_png,   (size_t) BinaryData::pedalcomp_pngSize);
            imgs[3] = juce::ImageFileFormat::loadFrom (BinaryData::pedalchorus_png, (size_t) BinaryData::pedalchorus_pngSize);
            imgs[4] = juce::ImageFileFormat::loadFrom (BinaryData::pedaldelay_png,  (size_t) BinaryData::pedaldelay_pngSize);
            imgs[5] = juce::ImageFileFormat::loadFrom (BinaryData::pedalreverb_png, (size_t) BinaryData::pedalreverb_pngSize);
        }
        return imgs[juce::jlimit (0, 5, index)];
    }
};

// Chrome stomp switch
class FootSwitch : public juce::Button
{
public:
    FootSwitch() : juce::Button ("footswitch") { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        // v0.15: the gold-bezel stomp switch from Sam's Asato reference -
        // a brass ring with a teal plunger (the photo sprite and the
        // vector chrome are both gone).
        auto b = getLocalBounds().toFloat().reduced (2.0f);
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const float dy = down ? 1.5f : 0.0f;

        // soft shadow pooling above the bezel
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.20f), c.x, c.y - R * 0.45f,
                                                 juce::Colours::transparentBlack, c.x, c.y - R * 1.25f, true));
        g.fillEllipse (c.x - R * 0.98f, c.y - R * 1.30f, R * 1.96f, R * 1.55f);

        // brass bezel: concentric rings from a dark edge to a lit centre
        for (int i = 14; i >= 1; --i)
        {
            const float t = (float) i / 14.0f;
            const auto col = juce::Colour (0xff966e2c).interpolatedWith (juce::Colour (0xffe8c46e), 1.0f - t);
            g.setColour (down ? col.darker (0.12f) : col);
            const float rr = R * 0.96f * t;
            g.fillEllipse (c.x - rr, c.y - rr + dy, rr * 2.0f, rr * 2.0f);
        }
        g.setColour (juce::Colour (0xff5e4514));
        g.drawEllipse (c.x - R * 0.96f, c.y - R * 0.96f + dy, R * 1.92f, R * 1.92f, 1.0f);

        // teal plunger
        const float pr = R * 0.56f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6fb3a4), c.x - pr * 0.4f, c.y - pr * 0.5f + dy,
                                                 juce::Colour (0xff1d4f45), c.x + pr * 0.5f, c.y + pr * 0.6f + dy, true));
        g.fillEllipse (c.x - pr, c.y - pr + dy, pr * 2.0f, pr * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (over ? 0.42f : 0.30f));
        g.fillEllipse (c.x - pr * 0.55f, c.y - pr * 0.62f + dy, pr * 0.62f, pr * 0.42f);
    }
};

//==============================================================================
// Bat-handle power toggle//==============================================================================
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
// v0.15: one compact stompbox in the Mateus Asato pedal language Sam
// chose - cream enclosure with corner screws and side jacks, a gold TLM
// script at the top, two teal knurled knobs across the top and one in
// the middle (tick rings drawn by the LookAndFeel), a bold name band,
// and a patterned bottom plate carrying the bypass LED and the gold
// footswitch. The backdrop draws the floor shadow and patch cables.
class PedalComponent : public juce::Component
{
public:
    struct Spec
    {
        juce::String name;                   // v0.15: the pedal's name (printed on the body art's name band)
        juce::Colour plate;                  // v0.15: the body art's plate colour (recorded palette; the finish itself is baked into the art)
        int plateKind = 0;                   // v0.15: the body art's plate pattern: 0 stripes, 1 lattice, 2 weave, 3 arcs, 4 hatch, 5 waves
        juce::Colour band;                   // bypass LED colour on the plate (blue; orange on the Overdrive)
        const char* onId;
        std::array<const char*, 3> ids;
        std::array<const char*, 3> labels;
        bool showMeter = false;              // compressor only - the main LED row shows the INPUT SIGNAL (LAST: the editor's Spec list passes it last)
    };

    PedalComponent (juce::AudioProcessorValueTreeState& apvts, const Spec& s, juce::Component* popupParent,
                    PedalDragHandler* dragHandlerIn = nullptr, int bodyIndexIn = 0)
        : spec (s), bodyIndex (bodyIndexIn), dragHandler (dragHandlerIn)
    {
        for (size_t i = 0; i < 3; ++i)
        {
            auto& k = knobs[i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
            k.getProperties().set ("knob", "teal");
            k.setPopupDisplayEnabled (true, true, popupParent);   // hover/drag value readout
            // v0.17: double-click returns the knob to its parameter default
            if (auto* prm = apvts.getParameter (spec.ids[i]))
                k.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
            k.getProperties().set ("paramId", spec.ids[i]);       // v0.17 MIDI Learn (editor listens)
            addAndMakeVisible (k);
            attachments[i] = std::make_unique<SliderAttachment> (apvts, spec.ids[i], k);
        }

        addAndMakeVisible (footSwitch);
        onAttachment = std::make_unique<ButtonAttachment> (apvts, spec.onId, footSwitch);
    }

    // v0.14: the editor timer feeds the compressor's INPUT level (dB)
    // here - the main LED row is an input-signal meter (Sam).
    void setSignalDb (float db)
    {
        if (std::abs (db - signalDb) > 0.8f)
        {
            signalDb = db;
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

    // v0.15 geometry: compact stompbox (158x300 design) in the Asato
    // layout - two knobs across the top, one centred below them; each
    // knob slider's box is 64 design px so the LookAndFeel can draw
    // the tick ring in the margin around the knob itself.
    static juce::Point<float> knobAxis (int i, float w, float h)
    {
        static constexpr float xs[3] = { 0.265f, 0.735f, 0.50f };
        static constexpr float ys[3] = { 0.225f, 0.225f, 0.475f };
        return { w * xs[i], h * ys[i] };
    }

    static float knobBox (float w) { return w * (64.0f / 158.0f); }

    void resized() override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const float sb = knobBox (w);
        for (size_t i = 0; i < 3; ++i)
        {
            const auto a = knobAxis ((int) i, w, h);
            knobs[i].setBounds (juce::Rectangle<int> ((int) std::lround (sb), (int) std::lround (sb))
                                    .withCentre ({ (int) std::lround (a.x), (int) std::lround (a.y) }));
        }
        const float fs = w * (56.0f / 158.0f);
        footSwitch.setBounds (juce::Rectangle<int> ((int) std::lround (fs), (int) std::lround (fs))
                                  .withCentre ({ (int) std::lround (0.50f * w), (int) std::lround (0.905f * h) }));
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const float wS = w / 158.0f;   // design scale (the pedal is 158x300 in design space)

        // the body IS the rendered artwork - enclosure, screws, jack
        // sockets, gold script, name band and patterned plate are baked
        // in; only the live controls and readouts are drawn in code.
        // v0.17: the three new pedals (bodyIndex >= 6) have no rendered
        // artwork yet, so their enclosures are drawn in the same language.
        if (bodyIndex >= 6)
            paintCodeBody (g, w, h, wS);
        else if (auto bodyImg = PedalArt::body (bodyIndex); bodyImg.isValid())
            g.drawImage (bodyImg, 0.0f, 0.0f, w, h, 0, 0, bodyImg.getWidth(), bodyImg.getHeight());

        // knob captions UNDER each knob
        g.setColour (juce::Colour (0xff3a3228));
        g.setFont (TLMLookAndFeel::makeFont (10.0f * wS, true, 0.05f));
        for (size_t i = 0; i < 3; ++i)
        {
            const auto a = knobAxis ((int) i, w, h);
            g.drawText (spec.labels[i],
                        juce::Rectangle<int> ((int) std::lround (a.x - 42.0f * wS), (int) std::lround (a.y + 0.128f * h - 6.0f * wS),
                                              (int) std::lround (84.0f * wS), (int) std::lround (12.0f * wS)),
                        juce::Justification::centred, false);
        }

        // compressor INPUT SIGNAL meter (12 dots) above the name band
        if (spec.showMeter)
        {
            const int lit = juce::jlimit (0, 12, (int) std::lround ((signalDb + 45.0f) / 42.0f * 12.0f));
            g.setColour (juce::Colour (0xff3a3228).withAlpha (0.85f));
            g.setFont (TLMLookAndFeel::makeFont (9.0f * wS, true, 0.14f));
            g.drawText ("INPUT SIGNAL", juce::Rectangle<int> (0, (int) std::lround (0.648f * h - 5.0f * wS), (int) w, (int) std::lround (10.0f * wS)),
                        juce::Justification::centred, false);
            const float spacing = w * 0.052f, x0 = w * 0.5f - spacing * 5.5f, rowY = 0.678f * h;
            for (int i = 0; i < 12; ++i)
            {
                const float lx = x0 + (float) i * spacing;
                g.setColour (juce::Colour (0xff10131c));
                g.fillEllipse (lx - 3.6f * wS, rowY - 3.6f * wS, 7.2f * wS, 7.2f * wS);
                const auto onCol = i >= 11 ? juce::Colour (0xffff5a46) : i >= 10 ? juce::Colour (0xffffb04a) : juce::Colour (0xff5aa2ff);
                g.setColour (i < lit ? onCol : juce::Colour (0xff223349));
                g.fillEllipse (lx - 2.7f * wS, rowY - 2.7f * wS, 5.4f * wS, 5.4f * wS);
            }
        }

        // bypass LED on the plate, above the footswitch
        const juce::Point<float> led (0.50f * w, 0.815f * h);
        const auto ledCol = spec.band;
        if (ledOn)
        {
            g.setGradientFill (juce::ColourGradient (ledCol.withAlpha (0.55f), led.x, led.y,
                                                     ledCol.withAlpha (0.0f), led.x + 10.0f * wS, led.y, true));
            g.fillEllipse (led.x - 10.0f * wS, led.y - 10.0f * wS, 20.0f * wS, 20.0f * wS);
        }
        g.setColour (juce::Colour (0xff2a2a2e));
        g.fillEllipse (led.x - 5.5f * wS, led.y - 5.5f * wS, 11.0f * wS, 11.0f * wS);
        g.setColour (ledOn ? ledCol : ledCol.darker (1.6f).withSaturation (0.3f));
        g.fillEllipse (led.x - 4.0f * wS, led.y - 4.0f * wS, 8.0f * wS, 8.0f * wS);
        g.setColour (juce::Colours::white.withAlpha (ledOn ? 0.55f : 0.2f));
        g.fillEllipse (led.x - 2.0f * wS, led.y - 3.0f * wS, 2.6f * wS, 1.9f * wS);

        // while carried, a bright rim so the lifted pedal reads clearly (v0.8)
        if (dragging)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawRoundedRectangle (juce::Rectangle<float> (0.75f, 0.75f, w - 1.5f, h - 1.5f), 11.5f * wS, 1.8f);
        }
    }

    // v0.17 code-drawn enclosure for the new pedals, matching the rendered
    // bodies: cream box, corner screws, gold script, name band, patterned
    // plate in the pedal's colour.
    void paintCodeBody (juce::Graphics& g, float w, float h, float wS)
    {
        auto body = juce::Rectangle<float> (1.0f, 1.0f, w - 2.0f, h - 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6efdd), 0.0f, 0.0f,
                                                 juce::Colour (0xffe3d5b8), 0.0f, h, false));
        g.fillRoundedRectangle (body, 12.0f * wS);
        g.setColour (juce::Colour (0xff8a7a5c));
        g.drawRoundedRectangle (body.reduced (0.5f), 12.0f * wS, 1.2f);
        // corner screws
        for (auto c : { juce::Point<float> (14.0f * wS, 14.0f * wS),
                        juce::Point<float> (w - 14.0f * wS, 14.0f * wS),
                        juce::Point<float> (14.0f * wS, h - 14.0f * wS),
                        juce::Point<float> (w - 14.0f * wS, h - 14.0f * wS) })
        {
            g.setColour (juce::Colour (0xffb8a888));
            g.fillEllipse (c.x - 4.0f * wS, c.y - 4.0f * wS, 8.0f * wS, 8.0f * wS);
            g.setColour (juce::Colour (0xff6a5c44));
            g.drawLine (c.x - 3.0f * wS, c.y, c.x + 3.0f * wS, c.y, 1.2f);
        }
        // gold script
        g.setColour (juce::Colour (0xffa87c1e));
        g.setFont (TLMLookAndFeel::makeFont (17.0f * wS, true, 0.04f));
        g.drawText ("TLM", juce::Rectangle<int> (0, (int) (0.045f * h), (int) w, (int) (22.0f * wS)),
                    juce::Justification::centred, false);
        // patterned plate (lower third)
        auto plate = juce::Rectangle<float> (8.0f * wS, 0.70f * h, w - 16.0f * wS, 0.26f * h);
        g.setColour (spec.plate);
        g.fillRoundedRectangle (plate, 8.0f * wS);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        for (float x = plate.getX() - plate.getHeight(); x < plate.getRight(); x += 10.0f * wS)
            g.drawLine (x, plate.getBottom(), x + plate.getHeight(), plate.getY(), 2.0f * wS);
        g.setColour (juce::Colour (0xff5e4c2c));
        g.drawRoundedRectangle (plate.reduced (0.5f), 8.0f * wS, 1.0f);
        // name band
        auto band = juce::Rectangle<float> (8.0f * wS, 0.615f * h, w - 16.0f * wS, 0.075f * h);
        g.setColour (juce::Colour (0xff2e2a24));
        g.fillRoundedRectangle (band, 4.0f * wS);
        g.setColour (juce::Colour (0xfff5eeda));
        g.setFont (TLMLookAndFeel::makeFont (12.5f * wS, true, 0.10f));
        g.drawText (spec.name, band.toNearestInt(), juce::Justification::centred, false);
    }

    Spec spec;
    int bodyIndex = 0;   // v0.15: which rendered body this pedal wears (6+ = code-drawn, v0.17)
    float signalDb = -60.0f;   // v0.14: compressor input level for the LED meter row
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
