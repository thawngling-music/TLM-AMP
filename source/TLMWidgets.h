#pragma once
#include "PluginProcessor.h"
#include "TLMLookAndFeel.h"
#include "BinaryData.h"   // v0.14: pedal photo artwork

using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

//==============================================================================
// v0.14: Sam's pedal photo, sliced into artwork - six body images plus
// the chrome footswitch sprite (the knob sprite lives in the
// LookAndFeel, which paints the sliders). Repo file names:
// pedal-gate.png / pedal-drive.png / pedal-comp.png / pedal-chorus.png /
// pedal-delay.png / pedal-reverb.png / switch.png; JUCE's symbol rule
// ('-' dropped, '.' -> '_', case kept) gives the BinaryData names below.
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

    static juce::Image switchImg()
    {
        static juce::Image img = juce::ImageFileFormat::loadFrom (BinaryData::switch_png, (size_t) BinaryData::switch_pngSize);
        return img;
    }
};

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

        // v0.14: Sam's photo switch (switch.png) - chrome dome, hex nut
        // and shading are all in the sprite; the vector chrome below is
        // only a fallback if the image ever fails to load.
        if (auto img = PedalArt::switchImg(); img.isValid())
        {
            auto sb = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.30f));
            g.fillEllipse (sb.getX() + sb.getWidth() * 0.18f, sb.getBottom() - sb.getHeight() * 0.15f,
                           sb.getWidth() * 0.64f, sb.getHeight() * 0.12f);
            g.drawImage (img, sb.translated (0.0f, dy), juce::RectanglePlacement::stretchToFit);
            return;
        }

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - r * 0.92f, c.y + r * 0.55f, r * 1.84f, r * 0.5f);

        // v0.14: a real hex nut (Sam's reference photo) - six facets with
        // alternating machined shades under a vertical metal gradient
        juce::Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const float a = juce::MathConstants<float>::pi / 3.0f * (float) i + juce::MathConstants<float>::pi / 6.0f;
            const auto pt = juce::Point<float> (c.x + std::cos (a) * r * 0.98f, c.y + std::sin (a) * r * 0.98f + dy);
            if (i == 0) hex.startNewSubPath (pt); else hex.lineTo (pt);
        }
        hex.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9c9d1), c.x, c.y - r,
                                                 juce::Colour (0xff55555e), c.x, c.y + r, false));
        g.fillPath (hex);
        for (int i = 1; i < 6; i += 2)
        {
            const float a0 = juce::MathConstants<float>::pi / 3.0f * (float) i + juce::MathConstants<float>::pi / 6.0f;
            const float a1 = juce::MathConstants<float>::pi / 3.0f * (float) (i + 1) + juce::MathConstants<float>::pi / 6.0f;
            juce::Path facet;
            facet.startNewSubPath (c.x, c.y + dy);
            facet.lineTo (c.x + std::cos (a0) * r * 0.98f, c.y + std::sin (a0) * r * 0.98f + dy);
            facet.lineTo (c.x + std::cos (a1) * r * 0.98f, c.y + std::sin (a1) * r * 0.98f + dy);
            facet.closeSubPath();
            g.setColour (juce::Colours::black.withAlpha (0.13f));
            g.fillPath (facet);
        }
        g.setColour (juce::Colour (0xff2c2c32));
        g.strokePath (hex, juce::PathStrokeType (1.0f));

        // washer ring
        const float wr = r * 0.80f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe3e3e9), c.x, c.y - wr + dy,
                                                 juce::Colour (0xff77777f), c.x, c.y + wr + dy, false));
        g.fillEllipse (c.x - wr, c.y - wr + dy, wr * 2.0f, wr * 2.0f);

        // chrome dome: hard horizontal reflection bands are what make
        // it read as polished metal
        const float dr = r * 0.66f;
        juce::ColourGradient chrome (juce::Colour (0xff5c5c64), c.x, c.y - dr + dy,
                                     juce::Colour (0xff2a2a2f), c.x, c.y + dr + dy, false);
        chrome.addColour (0.30, juce::Colour (0xffd7d7dd));
        chrome.addColour (0.44, juce::Colour (0xfffbfbfc));
        chrome.addColour (0.58, juce::Colour (0xff8f8f98));
        chrome.addColour (0.82, juce::Colour (0xff3f3f46));
        g.setGradientFill (chrome);
        g.fillEllipse (c.x - dr, c.y - dr + dy, dr * 2.0f, dr * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (over ? 0.75f : 0.55f));
        g.fillEllipse (c.x - dr * 0.42f, c.y - dr * 0.58f + dy, dr * 0.5f, dr * 0.26f);
        g.setColour (juce::Colour (0xff26262c));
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
        juce::String name;                   // internal only - the printed name is baked into the body art
        int imageIndex = 0;                  // v0.14: photo body (PedalArt::body): 0 gate, 1 drive, 2 comp, 3 chorus, 4 delay, 5 reverb
        juce::Colour band;                   // bypass LED colour by the footswitch (blue; orange on the Overdrive)
        const char* onId;
        std::array<const char*, 3> ids;
        std::array<const char*, 3> labels;
        bool showMeter = false;              // compressor only - the main LED row shows the INPUT SIGNAL (LAST: the editor's Spec list passes it last)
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
            k.getProperties().set ("knob", "sprite");
            k.setPopupDisplayEnabled (true, true, popupParent);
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

    // v0.14 photo geometry: the knobs' rotation axes on the photo
    // bodies, as fractions of the component's bounds (the bodies are
    // 178x563 and the component keeps that aspect). Each knob slider
    // gets the sprite's box (knob.png is a 112 px crop) as its bounds,
    // positioned so the box's pivot point (0.51, 0.18) - the top-face
    // centre - lands exactly on the axis.
    static juce::Point<float> knobAxis (int i, float w, float h)
    {
        static constexpr float xs[3] = { 0.247f, 0.753f, 0.514f };
        static constexpr float ys[3] = { 0.092f, 0.092f, 0.364f };
        return { w * xs[i], h * ys[i] };
    }

    static float knobBox (float w) { return w * (112.0f / 178.0f); }

    void resized() override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const float s = knobBox (w);
        for (size_t i = 0; i < 3; ++i)
        {
            const auto a = knobAxis ((int) i, w, h);
            knobs[i].setBounds ((int) std::lround (a.x - 0.51f * s), (int) std::lround (a.y - 0.18f * s),
                                (int) std::lround (s), (int) std::lround (s));
        }
        const float fs = w * (92.0f / 178.0f);
        footSwitch.setBounds (juce::Rectangle<int> ((int) std::lround (fs), (int) std::lround (fs))
                                  .withCentre ({ (int) std::lround (0.506f * w), (int) std::lround (0.758f * h) }));
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const float wS = w / 178.0f;   // the photo bodies are 178 px wide

        // drop shadow (deeper while the pedal is being carried, v0.8)
        g.setColour (juce::Colours::black.withAlpha (dragging ? 0.62f : 0.45f));
        g.fillRoundedRectangle (juce::Rectangle<float> (2.0f, dragging ? 10.0f : 6.0f, w - 4.0f, h - 6.0f), 12.0f);

        // v0.14: the pedal IS Sam's photo - the body image carries the
        // matte enclosure, the gold TLM script and the printed name.
        // Only the control captions, the bypass LED and the compressor
        // meter are drawn in code (they must stay live and correct).
        auto bodyImg = PedalArt::body (spec.imageIndex);
        if (bodyImg.isValid())
            g.drawImage (bodyImg, 0.0f, 0.0f, w, h, 0, 0, bodyImg.getWidth(), bodyImg.getHeight());

        // while carried, a bright rim so the lifted pedal reads clearly (v0.8)
        if (dragging)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawRoundedRectangle (juce::Rectangle<float> (0.75f, 0.75f, w - 1.5f, h - 1.5f), 11.5f, 1.8f);
        }

        // knob captions, above each knob (TLM's real control names)
        const float s = knobBox (w);
        g.setColour (juce::Colour (0xff2b2320));
        g.setFont (TLMLookAndFeel::makeFont (13.0f * wS, true, 0.06f));
        for (size_t i = 0; i < 3; ++i)
        {
            const auto a = knobAxis ((int) i, w, h);
            const float boxTop = a.y - 0.18f * s;
            g.drawText (spec.labels[i],
                        juce::Rectangle<int> ((int) std::lround (a.x - 40.0f * wS), (int) std::lround (boxTop - 16.0f * wS),
                                              (int) std::lround (80.0f * wS), (int) std::lround (13.0f * wS)),
                        juce::Justification::centred, false);
        }

        // bypass LED beside the footswitch (spec.band colour: blue,
        // orange on the Overdrive), lit while the pedal is on
        const juce::Point<float> led (0.208f * w, 0.758f * h);
        const auto ledCol = spec.band;
        if (ledOn)
        {
            g.setGradientFill (juce::ColourGradient (ledCol.withAlpha (0.55f), led.x, led.y,
                                                     ledCol.withAlpha (0.0f), led.x + 16.0f * wS, led.y, true));
            g.fillEllipse (led.x - 16.0f * wS, led.y - 16.0f * wS, 32.0f * wS, 32.0f * wS);
        }
        g.setColour (juce::Colour (0xff2a2a2e));
        g.fillEllipse (led.x - 6.0f * wS, led.y - 6.0f * wS, 12.0f * wS, 12.0f * wS);
        g.setColour (ledOn ? ledCol : ledCol.darker (1.6f).withSaturation (0.3f));
        g.fillEllipse (led.x - 4.2f * wS, led.y - 4.2f * wS, 8.4f * wS, 8.4f * wS);
        g.setColour (juce::Colours::white.withAlpha (ledOn ? 0.55f : 0.2f));
        g.fillEllipse (led.x - 2.2f * wS, led.y - 3.2f * wS, 2.8f * wS, 2.0f * wS);

        // compressor INPUT SIGNAL meter - the main LED row (12 dots),
        // lit by the input level at the compressor (-45..-3 dB)
        if (spec.showMeter)
        {
            const int lit = juce::jlimit (0, 12, (int) std::lround ((signalDb + 45.0f) / 42.0f * 12.0f));
            g.setColour (juce::Colour (0xff2b2320).withAlpha (0.8f));
            g.setFont (TLMLookAndFeel::makeFont (10.5f * wS, true, 0.16f));
            g.drawText ("INPUT SIGNAL", juce::Rectangle<int> (0, (int) std::lround (0.528f * h), (int) w, (int) std::lround (11.0f * wS)),
                        juce::Justification::centred, false);
            const float spacing = w * 0.62f / 11.0f, x0 = w * 0.5f - spacing * 5.5f, rowY = 0.578f * h;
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
