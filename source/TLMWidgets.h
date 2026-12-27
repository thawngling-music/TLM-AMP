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

    bool metal = false;   // v0.17.9 FXS: plain metal stomp switch

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        if (metal)
        {
            auto b = getLocalBounds().toFloat().reduced (2.0f);
            const auto c = b.getCentre();
            const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
            const float dy = down ? 1.5f : 0.0f;
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.fillEllipse (c.x - R * 0.92f, c.y - R * 0.72f, R * 1.84f, R * 1.55f);
            for (int i = 14; i >= 1; --i)
            {
                const float t = (float) i / 14.0f;
                const auto col = juce::Colour (0xff6a6e76).interpolatedWith (juce::Colour (0xffe8eaee), 1.0f - t);
                g.setColour (down ? col.darker (0.12f) : col);
                const float rr = R * 0.96f * t;
                g.fillEllipse (c.x - rr, c.y - rr + dy, rr * 2.0f, rr * 2.0f);
            }
            g.setColour (juce::Colour (0xff3c4046));
            g.drawEllipse (c.x - R * 0.96f, c.y - R * 0.96f + dy, R * 1.92f, R * 1.92f, 1.0f);
            const float pr = R * 0.56f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f4f6), c.x - pr * 0.4f, c.y - pr * 0.5f + dy,
                                                     juce::Colour (0xff8a8f98), c.x + pr * 0.5f, c.y + pr * 0.6f + dy, true));
            g.fillEllipse (c.x - pr, c.y - pr + dy, pr * 2.0f, pr * 2.0f);
            g.setColour (juce::Colours::white.withAlpha (over ? 0.55f : 0.38f));
            g.fillEllipse (c.x - pr * 0.55f, c.y - pr * 0.62f + dy, pr * 0.62f, pr * 0.42f);
            return;
        }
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

    // v0.17.9 (Sam's reference, TLM styling): round cream push-button
    // with a small LED dot above it, lit when on. Replaces the old
    // toggle lever + separate jewel lamp (editor hides the lamp).
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto b = getLocalBounds().toFloat();
        const bool on = getToggleState();
        const float cx = b.getCentreX();

        // LED dot above the button
        const float ledR = juce::jmax (2.5f, juce::jmin (b.getWidth(), b.getHeight()) * 0.11f);
        const float ledY = b.getY() + b.getHeight() * 0.15f;
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff5a40).withAlpha (0.55f), cx, ledY,
                                                     juce::Colour (0x00ff5a40), cx + ledR * 3.2f, ledY, true));
            g.fillEllipse (cx - ledR * 3.2f, ledY - ledR * 3.2f, ledR * 6.4f, ledR * 6.4f);
        }
        g.setColour (juce::Colour (0xff2a2a2e));
        g.fillEllipse (cx - ledR * 1.35f, ledY - ledR * 1.35f, ledR * 2.7f, ledR * 2.7f);
        g.setColour (on ? juce::Colour (0xffff4a36) : juce::Colour (0xff4a2020));
        g.fillEllipse (cx - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);
        if (on)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillEllipse (cx - ledR * 0.45f, ledY - ledR * 0.65f, ledR * 0.7f, ledR * 0.45f);
        }

        // round cream push-button (raised when on, pressed/flat when off)
        const float r = juce::jmin (b.getWidth() * 0.46f, b.getHeight() * 0.34f);
        const float cy = b.getY() + b.getHeight() * 0.63f + (on ? 0.0f : r * 0.06f);
        g.setColour (juce::Colours::black.withAlpha (on ? 0.35f : 0.22f));
        g.fillEllipse (cx - r, cy - r + r * (on ? 0.16f : 0.06f), r * 2.0f, r * 2.0f);
        g.setGradientFill (juce::ColourGradient (
            on ? juce::Colour (0xffffffff) : juce::Colour (0xffe6dfd2), cx - r * 0.5f, cy - r * 0.6f,
            on ? juce::Colour (0xffe9e0cc) : juce::Colour (0xffc9bfa8), cx + r * 0.6f, cy + r * 0.8f, true));
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xffc9a24d).withAlpha (on ? 1.0f : 0.55f));
        g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, juce::jmax (1.2f, r * 0.08f));
        // power glyph
        const auto glyph = on ? juce::Colour (0xff8a5a1e) : juce::Colour (0xff8a8272);
        g.setColour (glyph);
        juce::Path arc;
        arc.addArc (cx - r * 0.42f, cy - r * 0.34f, r * 0.84f, r * 0.84f, 0.65f, 5.63f, true);
        g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.6f, r * 0.13f),
                                                 juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (cx, cy - r * 0.58f, cx, cy - r * 0.08f, juce::jmax (1.6f, r * 0.13f));
        if (highlighted || down)
        {
            g.setColour (juce::Colour (0xffc9a24d).withAlpha (0.5f));
            g.drawEllipse (cx - r * 1.14f, cy - r * 1.14f, r * 2.28f, r * 2.28f, 1.4f);
        }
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
// chose - cream enclosure with corner screws and side jacks (no TLM
// lettering on pedal bodies, Sam 2026-12-23), two teal knobs on top and one in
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
        bool showMeter = false;              // compressor only - the main LED row shows the INPUT SIGNAL
        bool colourful = false;              // v0.17.9 FXS: colourful realistic body, black knobs, metal switch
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
            k.getProperties().set ("knob", s.colourful ? "fxsblack" : "teal");
            k.setPopupDisplayEnabled (true, true, popupParent);   // hover/drag value readout
            // v0.17: double-click returns the knob to its parameter default
            // v0.17.10 LAUNCH-CRASH FIX: empty slots (tremolo third knob)
            // have a nullptr id; getParameter(nullptr) null-derefs inside
            // JUCE StringRef compare - deterministic crash on editor
            // construction (Sam: standalone would not open, v0.17.9).
            if (spec.ids[i] != nullptr)
            {
                if (auto* prm = apvts.getParameter (spec.ids[i]))
                    k.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
                k.getProperties().set ("paramId", spec.ids[i]);   // v0.17 MIDI Learn
            }
            addAndMakeVisible (k);
            if (spec.ids[i] != nullptr)
                attachments[i] = std::make_unique<SliderAttachment> (apvts, spec.ids[i], k);
            else
                k.setVisible (false);   // tremolo's empty third slot
            k.onValueChange = [this] { repaint(); };   // after attachment: no repaint mid-construction
        }

        footSwitch.metal = s.colourful;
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
        const float fs = spec.colourful ? w * 0.30f : w * (56.0f / 158.0f);
        // Sam (2026-12-23): the on/off footswitch sits dead centre on
        // every pedal (PEDALS + FXS). The effect name moved up to the
        // LED row at the bottom-left so long names clear it.
        // v0.17.10: two-row FXS pedals are shorter; keep the centred
        // switch fully on the body (identical position at old sizes).
        const float switchY = std::min (0.905f * h, h - fs * 0.5f - 4.0f);
        footSwitch.setBounds (juce::Rectangle<int> ((int) std::lround (fs), (int) std::lround (fs))
                                  .withCentre ({ (int) std::lround (0.50f * w), (int) std::lround (switchY) }));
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
        if (spec.colourful)
            paintColourBody (g, w, h, wS);
        else if (bodyIndex >= 6)
            paintCodeBody (g, w, h, wS);
        else if (auto bodyImg = PedalArt::body (bodyIndex); bodyImg.isValid())
        {
            // v0.17.16 clarity pass: pre-scale the 316x600 body once to
            // 2x the displayed size (Retina) with high-quality
            // resampling and cache it; rebuild only when size changes.
            const int tw = juce::jlimit (1, bodyImg.getWidth(),  juce::roundToInt (w * 2.0f));
            const int th = juce::jlimit (1, bodyImg.getHeight(), juce::roundToInt (h * 2.0f));
            if (! cachedBody.isValid() || cachedBodyW != tw || cachedBodyH != th)
            {
                cachedBody = bodyImg.rescaled (tw, th, juce::Graphics::highResamplingQuality);
                cachedBodyW = tw; cachedBodyH = th;
            }
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.setColour (juce::Colours::white);
            g.drawImage (cachedBody, 0.0f, 0.0f, w, h, 0, 0, cachedBody.getWidth(), cachedBody.getHeight());
        }

        // knob captions UNDER each knob (white on the colourful FXS bodies)
        g.setColour (spec.colourful ? juce::Colours::white : juce::Colour (0xff3a3228));
        g.setFont (TLMLookAndFeel::makeFont (10.0f * wS, true, 0.05f));
        for (size_t i = 0; i < 3; ++i)
        {
            const auto a = knobAxis ((int) i, w, h);
            g.drawText (spec.labels[i],
                        juce::Rectangle<int> ((int) std::lround (a.x - 42.0f * wS), (int) std::lround (a.y + 0.128f * h - 6.0f * wS),
                                              (int) std::lround (84.0f * wS), (int) std::lround (12.0f * wS)),
                        juce::Justification::centred, false);
            // v0.17.9 (Sam): spring HP/LP frequency readouts under the caption
            if (spec.labels[i] == "HP" || spec.labels[i] == "LP" || spec.labels[i] == "SEMI")
            {
                const double v = knobs[i].getValue();
                const auto txt = spec.labels[i] == "HP"
                    ? juce::String (juce::roundToInt (v)) + " Hz"
                    : spec.labels[i] == "LP"
                        ? juce::String (v / 1000.0, 1) + " kHz"
                        : (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st";
                g.setColour (spec.colourful ? juce::Colours::white.withAlpha (0.95f)   /* v0.17.16: firmer readout */
                                            : juce::Colour (0xff6e5a3c));
                g.setFont (TLMLookAndFeel::makeFont (9.5f * wS, true));
                g.drawText (txt,
                            juce::Rectangle<int> ((int) std::lround (a.x - 42.0f * wS), (int) std::lround (a.y + 0.128f * h + 7.0f * wS),
                                                  (int) std::lround (84.0f * wS), (int) std::lround (12.0f * wS)),
                            juce::Justification::centred, false);
                g.setColour (spec.colourful ? juce::Colours::white : juce::Colour (0xff3a3228));
                g.setFont (TLMLookAndFeel::makeFont (10.0f * wS, true, 0.05f));
            }
        }

        // compressor INPUT SIGNAL meter (12 dots) above the name band
        if (spec.showMeter)
        {
            const int lit = juce::jlimit (0, 12, (int) std::lround ((signalDb + 45.0f) / 42.0f * 12.0f));
            g.setColour (spec.colourful ? juce::Colours::white.withAlpha (0.92f)
                                        : juce::Colour (0xff3a3228).withAlpha (0.85f));
            g.setFont (TLMLookAndFeel::makeFont (9.0f * wS, true, 0.14f));
            g.drawText ("INPUT SIGNAL", juce::Rectangle<int> (0, (int) std::lround ((spec.colourful ? 0.662f : 0.648f) * h - 5.0f * wS), (int) w, (int) std::lround (10.0f * wS)),
                        juce::Justification::centred, false);
            const float spacing = w * 0.052f, x0 = w * 0.5f - spacing * 5.5f, rowY = (spec.colourful ? 0.692f : 0.678f) * h;
            for (int i = 0; i < 12; ++i)
            {
                const float lx = x0 + (float) i * spacing;
                g.setColour (juce::Colour (0xff10131c));
                g.fillEllipse (lx - 3.6f * wS, rowY - 3.6f * wS, 7.2f * wS, 7.2f * wS);
                const auto onCol = i >= 11 ? juce::Colour (0xffff5a46) : i >= 10 ? juce::Colour (0xffffb04a) : juce::Colour (0xff5aa2ff);
                g.setColour (i < lit ? onCol : (spec.colourful ? juce::Colours::white.withAlpha (0.28f) : juce::Colour (0xff223349)));
                g.fillEllipse (lx - 2.7f * wS, rowY - 2.7f * wS, 5.4f * wS, 5.4f * wS);
            }
        }

        // bypass LED on the plate, above the footswitch
        const juce::Point<float> led (spec.colourful ? (w < 240.0f ? 0.88f * w : 0.84f * w) : 0.50f * w, 0.815f * h);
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

    // v0.17.9 FXS colourful realistic pedal (Sam's reference photo,
    // design language only - TLM's own colours/names/graphics):
    // saturated enamel body per effect, black knobs with white
    // ticks/pointers (LookAndFeel), small LED dot, simple white
    // line-art per effect, metal footswitch dead centre, effect
    // name bottom-left on the LED row, no TLM lettering (Sam).
    void paintColourBody (juce::Graphics& g, float w, float h, float wS)
    {
        auto body = juce::Rectangle<float> (2.0f, 2.0f, w - 4.0f, h - 6.0f);
        // soft shadow
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRoundedRectangle (body.translated (3.0f * wS, 6.0f * wS), 16.0f * wS);
        // enamel body, lit from top-left, darker foot
        g.setGradientFill (juce::ColourGradient (spec.plate.brighter (0.28f), body.getX(), body.getY(),
                                                 spec.plate.darker (0.34f), body.getRight(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 16.0f * wS);
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.fillRoundedRectangle (body.withHeight (h * 0.16f).reduced (6.0f * wS, 4.0f * wS), 12.0f * wS);
        g.setColour (spec.plate.darker (0.65f));
        g.drawRoundedRectangle (body.reduced (0.6f), 16.0f * wS, 1.4f);
        // corner screws
        for (auto c : { juce::Point<float> (16.0f * wS, 16.0f * wS),
                        juce::Point<float> (w - 16.0f * wS, 16.0f * wS),
                        juce::Point<float> (16.0f * wS, h - 18.0f * wS),
                        juce::Point<float> (w - 16.0f * wS, h - 18.0f * wS) })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8eaee), c.x - 3.0f * wS, c.y - 3.0f * wS,
                                                     juce::Colour (0xff6a6e76), c.x + 3.0f * wS, c.y + 3.0f * wS, true));
            g.fillEllipse (c.x - 4.5f * wS, c.y - 4.5f * wS, 9.0f * wS, 9.0f * wS);
            g.setColour (juce::Colour (0xff3c4046));
            g.drawLine (c.x - 3.0f * wS, c.y, c.x + 3.0f * wS, c.y, 1.2f);
        }
        // Sam (2026-12-23): NO TLM lettering on the pedal bodies.
        // Effect name bottom-left (white), on the LED row just above
        // the centred footswitch; long names (COMPRESSOR) shrink so
        // they clear the switch at a readable size.
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        {
            float namePt = 11.0f * wS;
            const float avail = (w < 240.0f ? 0.36f : 0.34f) * w;
            while (namePt > 8.0f
                   && juce::GlyphArrangement::getStringWidth (TLMLookAndFeel::makeFont (namePt, true, 0.06f), spec.name) > avail)
                namePt -= 0.5f;
            g.setFont (TLMLookAndFeel::makeFont (namePt, true, 0.06f));
            g.drawText (spec.name, juce::Rectangle<int> ((int) (14.0f * wS), (int) (0.815f * h - 10.0f * wS),
                                                         (int) avail, (int) (20.0f * wS)),
                        juce::Justification::centredLeft, false);
        }

        // white line-art per effect, centre band above the LED
        const float cx = w * 0.5f, cy = h * (spec.showMeter ? 0.745f : 0.720f);
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        const float lw = juce::jmax (1.8f, 2.4f * wS);
        if (spec.name == "DOUBLER")
        {
            // two overlapping circles = the doubled voice
            g.drawEllipse (cx - 30.0f * wS, cy - 17.0f * wS, 38.0f * wS, 38.0f * wS, lw);
            g.drawEllipse (cx - 8.0f * wS, cy - 17.0f * wS, 38.0f * wS, 38.0f * wS, lw);
        }
        else if (spec.name == "TREMOLO")
        {
            // amplitude wave: sine with fading bars
            juce::Path wave;
            for (int i = 0; i <= 48; ++i)
            {
                const float t = (float) i / 48.0f;
                const float x = cx + (t - 0.5f) * 92.0f * wS;
                const float y = cy + std::sin (t * juce::MathConstants<float>::twoPi * 2.0f)
                                     * 16.0f * wS * (0.35f + 0.65f * t);
                if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
            }
            g.strokePath (wave, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }
        else if (spec.name == "OVERDRIVE")
        {
            // clipped sine: sine flattened at the rails
            juce::Path clip;
            for (int i = 0; i <= 64; ++i)
            {
                const float t = (float) i / 64.0f;
                const float x = cx + (t - 0.5f) * 96.0f * wS;
                const float y = cy - juce::jlimit (-0.62f, 0.62f,
                                    std::sin (t * juce::MathConstants<float>::twoPi * 1.5f) * 1.35f) * 22.0f * wS;
                if (i == 0) clip.startNewSubPath (x, y); else clip.lineTo (x, y);
            }
            g.strokePath (clip, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }
        else if (spec.name == "COMPRESSOR")
        {
            // threshold curve bending over, small under the input meter
            const float x0 = cx - 40.0f * wS, y0 = cy + 13.0f * wS;
            g.drawLine (x0, y0, x0 + 80.0f * wS, y0, lw * 0.8f);
            g.drawLine (x0, y0, x0, y0 - 26.0f * wS, lw * 0.8f);
            juce::Path curve;
            curve.startNewSubPath (x0 + 4.0f * wS, y0 - 2.0f * wS);
            curve.lineTo (x0 + 34.0f * wS, y0 - 17.0f * wS);
            curve.quadraticTo (x0 + 44.0f * wS, y0 - 20.0f * wS, x0 + 76.0f * wS, y0 - 23.0f * wS);
            g.strokePath (curve, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }
        else if (spec.name == "CHORUS")
        {
            // two detuned sines drifting apart
            for (int k = 0; k < 2; ++k)
            {
                juce::Path wave;
                for (int i = 0; i <= 48; ++i)
                {
                    const float t = (float) i / 48.0f;
                    const float x = cx + (t - 0.5f) * 96.0f * wS;
                    const float y = cy + std::sin (t * juce::MathConstants<float>::twoPi * 2.0f
                                                   + (k == 0 ? 0.0f : 1.15f)) * 15.0f * wS
                                         + (k == 0 ? -5.0f : 5.0f) * wS;
                    if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
                }
                g.strokePath (wave, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
            }
        }
        else if (spec.name == "DELAY")
        {
            // echo repeats decaying to the right
            for (int i = 0; i < 5; ++i)
            {
                const float x = cx - 44.0f * wS + (float) i * 22.0f * wS;
                const float amp = (21.0f - (float) i * 3.6f) * wS;
                g.drawLine (x, cy - amp, x, cy + amp, lw);
                g.drawLine (x - 5.0f * wS, cy - amp, x + 5.0f * wS, cy - amp, lw);
            }
        }
        else if (spec.name == "REVERB")
        {
            // wash: radiating arcs from a point
            const float ox = cx - 42.0f * wS;
            g.fillEllipse (ox - 3.0f * wS, cy - 3.0f * wS, 6.0f * wS, 6.0f * wS);
            for (int i = 1; i <= 4; ++i)
            {
                const float r = (float) i * 11.5f * wS;   // clear of the name row
                juce::Path arc;
                arc.addCentredArc (ox, cy, r, r * 0.82f, 0.0f,
                                   -juce::MathConstants<float>::halfPi * 0.82f,
                                   juce::MathConstants<float>::halfPi * 0.82f, true);
                g.strokePath (arc, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
            }
        }
        else if (spec.name == "HALL" || spec.name == "PLATE")
        {
            // HALL: wide radiating arcs; PLATE: parallel plate lines
            if (spec.name == "HALL")
            {
                const float ox = cx - 44.0f * wS;
                g.fillEllipse (ox - 3.0f * wS, cy - 3.0f * wS, 6.0f * wS, 6.0f * wS);
                for (int i = 1; i <= 4; ++i)
                {
                    const float r = (float) i * 13.0f * wS;
                    juce::Path arc;
                    arc.addCentredArc (ox, cy, r, r * 0.70f, 0.0f,
                                       -juce::MathConstants<float>::halfPi * 0.80f,
                                       juce::MathConstants<float>::halfPi * 0.80f, true);
                    g.strokePath (arc, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                             juce::PathStrokeType::rounded));
                }
            }
            else
            {
                for (int i = 0; i < 4; ++i)
                {
                    const float y = cy + ((float) i - 1.5f) * 10.0f * wS;
                    g.drawLine (cx - 46.0f * wS, y, cx + 46.0f * wS, y, lw);
                }
                g.drawLine (cx - 46.0f * wS, cy - 15.0f * wS, cx - 46.0f * wS, cy + 15.0f * wS, lw);
                g.drawLine (cx + 46.0f * wS, cy - 15.0f * wS, cx + 46.0f * wS, cy + 15.0f * wS, lw);
            }
        }
        else if (spec.name == "AUTOWAH")
        {
            // resonant sweep curve
            juce::Path curve;
            for (int i = 0; i <= 48; ++i)
            {
                const float t = (float) i / 48.0f;
                const float x = cx + (t - 0.5f) * 92.0f * wS;
                const float y = cy + 14.0f * wS - std::exp (-std::pow ((t - 0.55f) * 3.2f, 2.0f)) * 30.0f * wS;
                if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
            }
            g.strokePath (curve, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }
        else if (spec.name == "PHASER" || spec.name == "FLANGER")
        {
            // two phase-offset waves (phaser) / comb teeth (flanger)
            if (spec.name == "PHASER")
            {
                for (int k = 0; k < 2; ++k)
                {
                    juce::Path wave;
                    for (int i = 0; i <= 48; ++i)
                    {
                        const float t = (float) i / 48.0f;
                        const float x = cx + (t - 0.5f) * 92.0f * wS;
                        const float y = cy + std::sin (t * juce::MathConstants<float>::twoPi * 1.5f
                                                       + (k == 0 ? 0.0f : 2.2f)) * 15.0f * wS;
                        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
                    }
                    g.strokePath (wave, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                              juce::PathStrokeType::rounded));
                }
            }
            else
            {
                for (int i = 0; i < 6; ++i)
                {
                    const float x = cx - 45.0f * wS + (float) i * 18.0f * wS;
                    g.drawLine (x, cy - 16.0f * wS, x, cy + 16.0f * wS, lw);
                }
                g.drawLine (cx - 45.0f * wS, cy, cx + 45.0f * wS, cy, lw * 0.8f);
            }
        }
        else if (spec.name == "PITCH")
        {
            // staircase up = shifted voice
            juce::Path steps;
            steps.startNewSubPath (cx - 44.0f * wS, cy + 14.0f * wS);
            for (int i = 0; i < 4; ++i)
            {
                const float x = cx - 44.0f * wS + (float) (i + 1) * 22.0f * wS;
                const float y = cy + 14.0f * wS - (float) i * 9.0f * wS;
                steps.lineTo (x, y);
                steps.lineTo (x, y - 9.0f * wS);
            }
            g.strokePath (steps, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }
        else if (spec.name == "VELVET")
        {
            // smooth, barely-clipped sine = transparent boost
            juce::Path wave;
            for (int i = 0; i <= 64; ++i)
            {
                const float t = (float) i / 64.0f;
                const float x = cx + (t - 0.5f) * 92.0f * wS;
                const float y = cy - std::tanh (std::sin (t * juce::MathConstants<float>::twoPi * 1.5f) * 1.25f) * 19.0f * wS;
                if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
            }
            g.strokePath (wave, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }
        else   // SPRING: coil zigzag between two tank lines
        {
            g.drawLine (cx - 48.0f * wS, cy - 18.0f * wS, cx + 48.0f * wS, cy - 18.0f * wS, lw);
            g.drawLine (cx - 48.0f * wS, cy + 18.0f * wS, cx + 48.0f * wS, cy + 18.0f * wS, lw);
            juce::Path coil;
            const int turns = 9;
            for (int i = 0; i <= turns * 2; ++i)
            {
                const float x = cx + ((float) i / (float) (turns * 2) - 0.5f) * 84.0f * wS;
                const float y = cy + ((i % 2 == 0) ? -12.0f : 12.0f) * wS;
                if (i == 0) coil.startNewSubPath (x, y); else coil.lineTo (x, y);
            }
            g.strokePath (coil, juce::PathStrokeType (lw, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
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
        // Sam (2026-12-23): no TLM lettering on pedal bodies
        // (this legacy code-drawn body is currently unused - all
        // pedals/FXS wear the colourful body - kept consistent).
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
    juce::Image cachedBody; int cachedBodyW = 0, cachedBodyH = 0;   // v0.17.16 clarity cache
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
