#pragma once
#include "TLMLookAndFeel.h"
#include "BinaryData.h"   // v0.8: embedded artwork (TLMImages CMake target)

// Fixed window geometry (the editor is 1040 x 740)
// Since v0.7 the amp is drawn as a head unit SITTING in a studio scene - centred
// with dark backdrop around it, an arched carry handle on top, the control panel
// as a strip across the upper part of the box and the grille cloth below it -
// instead of a faceplate filling the whole window edge to edge.
// Since v0.8 the interface is split into two views over a real studio-room
// photograph (BinaryData) in a larger 1280x880 window: an AMP view (head unit
// + mascot sticker on the room's floor line), a PEDALS view (the six pedals
// on a board slab) and a SETTINGS view (About panel). Per Sam's composition
// note the head is MODERATE, not huge: 840 px wide (66% of the window) and
// 302 tall, with open photo around it on every side; the sticker (~280 tall,
// slightly shorter than the head) stands in that open space to its right.
// Layout (hand-verified): the head plate's column pitch is
// (804 - 32 - 84) / 9 = 76.4 px, clear of the 62 px knob bounds and the tick
// ring (35 px radius); the pedal row is 6 x 185 + 5 x 16 gaps = 1190 px,
// centred with 45 px margins inside the board slab; the sticker's feet and
// the head box share the same floor line (y = 452).
struct AmpLayout
{
    static constexpr int W = 1280, H = 880;
    static constexpr int numCols = 9;                      // input level | gain | bass | mid | treble | presence | output | amp head | power
    static constexpr float knobR = 27.0f, knobY = 68.0f, labelY = 136.0f, jackW = 84.0f;

    juce::Rectangle<int> bar     { 28, 14, 1224, 54 };
    juce::Rectangle<int> handle  { 460, 118, 180, 36 };    // arched strap above the head box (drawn from the head's centre)
    juce::Rectangle<int> head    { 130, 150, 840, 302 };
    juce::Rectangle<int> plate   { 148, 168, 804, 162 };
    juce::Rectangle<int> grille  { 148, 340, 804, 102 };
    juce::Rectangle<int> sticker { 996, 172, 162, 280 };   // v0.8: mascot, feet on the head's floor line (y = 452)
    juce::Rectangle<int> strip   { 110, 472, 880, 38 };    // amp-head chooser, directly under the head
    juce::Rectangle<int> board   { 25, 290, 1230, 380 };   // pedalboard slab (pedals view only)
    juce::Rectangle<int> about   { 365, 215, 550, 410 };   // About panel (settings view only)
    juce::Rectangle<int> bottomBar { 28, 838, 1224, 34 };  // v0.8: slim bottom strip (SETTINGS button lives here, all views)

    // on the pedals view, a channel above the enclosures (y 308..330) carries
    // the patch cables between pedals
    static constexpr int numPedals = 6, pedalW = 185, pedalH = 300, pedalGap = 16, pedalY = 330;
    static constexpr int pedalJackIn = 35;                 // x offset of a pedal's top input jack
    static constexpr int pedalJackOut = pedalW - 35;       // x offset of a pedal's top output jack
    static int pedalX (int i) { return (W - (numPedals * pedalW + (numPedals - 1) * pedalGap)) / 2 + i * (pedalW + pedalGap); }

    float colWidth() const { return ((float) plate.getWidth() - 32.0f - jackW) / (float) numCols; }

    juce::Point<float> colCentre (int col, float yOff) const
    {
        return { (float) plate.getX() + 16.0f + jackW + colWidth() * ((float) col + 0.5f), (float) plate.getY() + yOff };
    }

    juce::Point<float> jackCentre() const
    {
        return { (float) plate.getX() + 16.0f + jackW * 0.5f, (float) plate.getY() + knobY };
    }

    // amp-head chooser buttons (3 wide ones since v0.6) and the LOCK button, inside the strip
    static juce::Rectangle<int> headButton (int i) { return { 214 + i * 210, 478, 198, 26 }; }
    static juce::Rectangle<int> lockButton() { return { 848, 478, 124, 26 }; }
};

// Colour scheme of each amp head (index = amp model). Since v0.6 each of the
// three heads has its own face, Cory-Wong style: a blonde clean amp, a warm
// tweed blend amp and a black/red high-gain amp - not one panel re-tinted.
struct AmpSkin
{
    juce::Colour tolex, piping, plateTop, plateBot, ink, grille, grilleH, grilleV, logo, logoSub;

    static AmpSkin forVoice (int v)
    {
        using C = juce::Colour;
        switch (v)
        {
            case 0:  // Clean Glass: blonde tolex, light wheat grille cloth, cream/silver panel, dark ink
                     // (v0.8: lifted a touch - cleaner cream panel, less muddy tolex)
                return { C (0xffdbc79c), C (0xff6b4a2a), C (0xfffcf6e8), C (0xffe6d0a8), C (0xff2a2018),
                         C (0xffc9ab7c), C (0xfff0d8a8), C (0xff96754a), C (0xff4a2f18), C (0xff7a5a30) };
            case 2:  // Crimson Gain: black tolex, dark brushed panel, red piping/accent
                return { C (0xff0e0e10), C (0xffc0392b), C (0xff585860), C (0xff1c1c20), C (0xffeee6d2),
                         C (0xff181212), C (0xff84302a), C (0xff070505), C (0xffffe6d0), C (0xffd94f3d) };
            case 1:
            default: // Warm Blend: warm tweed-brown tolex, brown-gold panel, tan grille cloth
                     // (v0.8: lifted a touch so the tweed reads warm, not muddy)
                return { C (0xff9e6836), C (0xffe8d8a8), C (0xffd9ab60), C (0xff99682c), C (0xff2e1c08),
                         C (0xff7c522a), C (0xffbe8f52), C (0xff422a12), C (0xfff2ddab), C (0xffd9a95e) };
        }
    }
};

// All static artwork. It is cached as an image, so it is only drawn once per amp head.
class AmpBackdrop : public juce::Component
{
public:
    AmpBackdrop()
    {
        setInterceptsMouseClicks (false, false);
        setBufferedToImage (true);

        // v0.8: load the embedded artwork once. Either may come back invalid
        // (corrupt/missing data) - the painters fall back gracefully.
        bgImage      = juce::ImageFileFormat::loadFrom (BinaryData::studio_bg_jpg,  (size_t) BinaryData::studio_bg_jpgSize);
        stickerImage = juce::ImageFileFormat::loadFrom (BinaryData::sam_sticker_png, (size_t) BinaryData::sam_sticker_pngSize);
    }

    void setSkin (int voice)
    {
        const int v = juce::jlimit (0, 2, voice);
        if (v != skinIndex)
        {
            skinIndex = v;
            skin = AmpSkin::forVoice (v);
            repaint();     // re-renders the cached image
        }
    }

    // v0.8: which view the scene shows - 0 = amp head in the room,
    // 1 = pedalboard, 2 = settings (About panel). The editor calls this on
    // view switches.
    void setViewMode (int newMode)
    {
        if (newMode != viewMode)
        {
            viewMode = newMode;
            repaint();     // re-renders the cached image
        }
    }

    void paint (juce::Graphics& g) override
    {
        paintWindow (g);
        paintBarShade (g);
        paintBarText (g);
        paintBottomShade (g);

        if (viewMode == 1)
        {
            paintBoard (g);
        }
        else if (viewMode == 2)
        {
            paintAbout (g);
        }
        else
        {
            paintScene (g);
            paintWood (g, L.strip);
            paintStripText (g);
            paintHead (g);
        }
    }

private:
    using F = TLMLookAndFeel;

    static void speckle (juce::Graphics& g, juce::Rectangle<int> r, int count, int seed, float alpha)
    {
        juce::Random rng (seed);
        for (int i = 0; i < count; ++i)
        {
            const int x = r.getX() + rng.nextInt (juce::jmax (1, r.getWidth()));
            const int y = r.getY() + rng.nextInt (juce::jmax (1, r.getHeight()));
            const bool light = rng.nextBool();
            const float a = alpha * (0.4f + rng.nextFloat());
            g.setColour ((light ? juce::Colours::white : juce::Colours::black).withAlpha (a));
            g.fillRect (x, y, 1, 1);
        }
    }

    // Pebbled vinyl ("tolex"): thousands of tiny bumps, each with a lit and a shaded side.
    static void pebble (juce::Graphics& g, juce::Rectangle<int> r, int seed)
    {
        juce::Random rng (seed);
        for (int y = r.getY(); y < r.getBottom(); y += 4)
            for (int x = r.getX(); x < r.getRight(); x += 4)
            {
                const float px = (float) x + rng.nextFloat() * 4.0f, py = (float) y + rng.nextFloat() * 4.0f;
                const float s = 2.4f + rng.nextFloat() * 1.8f;
                g.setColour (juce::Colours::black.withAlpha (0.30f));
                g.fillEllipse (px - s * 0.5f + 0.8f, py - s * 0.5f + 0.8f, s, s);
                g.setColour (juce::Colours::white.withAlpha (0.06f + rng.nextFloat() * 0.06f));
                g.fillEllipse (px - s * 0.5f - 0.5f, py - s * 0.5f - 0.5f, s * 0.75f, s * 0.75f);
            }
    }

    static void rivet (juce::Graphics& g, juce::Point<float> c, float r = 4.0f)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6e2a6), c.x - r * 0.6f, c.y - r * 0.6f,
                                                 juce::Colour (0xff6e5018), c.x + r * 0.7f, c.y + r * 0.7f, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xff2b1c08));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
    }

    void paintWindow (juce::Graphics& g)
    {
        // v0.8: the studio-room photograph fills the whole window (cover-fit:
        // scale to cover, centre-crop). The shipped photo is exactly 1.5x the
        // window, so in practice nothing is cropped.
        if (bgImage.isValid())
        {
            const float scale = juce::jmax ((float) getWidth()  / (float) bgImage.getWidth(),
                                            (float) getHeight() / (float) bgImage.getHeight());
            const float dw = (float) bgImage.getWidth()  * scale;
            const float dh = (float) bgImage.getHeight() * scale;
            g.drawImage (bgImage, juce::Rectangle<float> (((float) getWidth() - dw) * 0.5f, ((float) getHeight() - dh) * 0.5f, dw, dh),
                         juce::RectanglePlacement::stretchToFit);
            return;
        }

        // Fallback (image failed to load): the v0.7 procedural wall - dark studio
        // charcoal, lighter behind the amp, vignetted corners.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a231b), 0.0f, 0.0f, juce::Colour (0xff0d0b09), 0.0f, (float) getHeight(), false));
        g.fillAll();
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, (float) getWidth() * 0.5f, (float) getHeight() * 0.42f,
                                                 juce::Colours::black.withAlpha (0.42f), 0.0f, 0.0f, true));
        g.fillAll();

        const float cx = (float) L.head.getCentreX();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), cx, 225.0f,
                                                 juce::Colours::transparentWhite, cx + 430.0f, 225.0f, true));
        g.fillEllipse (cx - 430.0f, -60.0f, 860.0f, 570.0f);
    }

    // Grounding for the scene: a soft contact shadow pooling under the head box
    // (and a smaller one under the mascot's feet), so both read as standing on
    // the photograph's floor rather than floating over it. Then the mascot
    // itself - drawn here, in the backdrop, so it can never intercept a click.
    void paintScene (juce::Graphics& g)
    {
        const float cx = (float) L.head.getCentreX();
        const float top = (float) L.head.getBottom() - 2.0f;

        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.50f), cx, top + 4.0f,
                                                 juce::Colours::transparentBlack, cx + 350.0f, top + 4.0f, true));
        g.fillEllipse (cx - 350.0f, top - 6.0f, 700.0f, 26.0f);

        if (stickerImage.isValid())
        {
            const auto st = L.sticker;

            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.40f), (float) st.getCentreX(), (float) st.getBottom(),
                                                     juce::Colours::transparentBlack, (float) st.getCentreX() + 70.0f, (float) st.getBottom(), true));
            g.fillEllipse ((float) st.getX() + 6.0f, (float) st.getBottom() - 7.0f, (float) st.getWidth() - 12.0f, 15.0f);

            g.drawImageWithin (stickerImage, st.getX(), st.getY(), st.getWidth(), st.getHeight(),
                               juce::RectanglePlacement::centred, false);
        }
    }

    // v0.8: the top bar floats over the background photo - just a translucent
    // dark shade behind its controls for readability, no opaque wood strip.
    void paintBarShade (juce::Graphics& g)
    {
        const auto r = L.bar.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    }

    //--------------------------------------------------------------------------
    // Walnut strip (used for the top bar and the amp-head chooser)
    void paintWood (juce::Graphics& g, juce::Rectangle<int> rect)
    {
        const auto r = rect.toFloat();

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff53321e), 0.0f, r.getY(), juce::Colour (0xff2a190e), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);

        juce::Random rng (77 + rect.getY());
        for (int i = 0; i < 90; ++i)
        {
            const float y = r.getY() + rng.nextFloat() * r.getHeight();
            const float x1 = r.getX() + rng.nextFloat() * r.getWidth() * 0.5f;
            const float x2 = x1 + 60.0f + rng.nextFloat() * 380.0f;
            g.setColour ((rng.nextBool() ? juce::Colours::black : juce::Colour (0xffb98a5a)).withAlpha (0.05f + rng.nextFloat() * 0.07f));
            g.drawLine (x1, y, juce::jmin (x2, r.getRight() - 4.0f), y + (rng.nextFloat() - 0.5f) * 2.0f, 1.0f);
        }

        g.setColour (juce::Colour (0xffc9a85c).withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (1.0f), 6.0f, 1.4f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        rivet (g, { r.getX() + 11.0f, r.getCentreY() });
        rivet (g, { r.getRight() - 11.0f, r.getCentreY() });
    }

    static void divider (juce::Graphics& g, int x, int y, int h)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (x, y, 2, h);
        g.setColour (juce::Colour (0xffc9a85c).withAlpha (0.35f));
        g.fillRect (x + 2, y, 1, h);
    }

    void paintBarText (juce::Graphics& g)
    {
        // v0.8: plain simple font, one flat cream colour, drawn straight onto the
        // translucent bar shade - no embossing, no offset shadow lettering.
        g.setColour (juce::Colour (0xfff5eeda).withAlpha (0.92f));
        g.setFont (F::makeFont (9.5f, true, 0.18f));
        g.drawText ("PRESET", juce::Rectangle<int> (52, L.bar.getY() + 12, 60, 30), juce::Justification::centredLeft, false);

        // faint separators between the bar's control groups
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.fillRect (584, L.bar.getY() + 10, 1, 34);
        g.fillRect (860, L.bar.getY() + 10, 1, 34);
    }

    void paintStripText (juce::Graphics& g)
    {
        // v0.8: same flat treatment as the top bar - plain font, single colour
        g.setColour (juce::Colour (0xfff5eeda).withAlpha (0.92f));
        g.setFont (F::makeFont (9.5f, true, 0.18f));
        // clear of the strip's left rivet and of the first head button (x=214)
        g.drawText ("AMP HEAD", juce::Rectangle<int> (L.strip.getX() + 19, L.strip.getY() + 4, 74, 30), juce::Justification::centredLeft, false);
        divider (g, AmpLayout::lockButton().getX() - 12, L.strip.getY() + 4, 30);
    }

    // v0.8: the slim bottom bar floats over the photo on every view, like the
    // top bar - just a translucent shade; the SETTINGS button is an editor
    // child drawn on top of it (bottom-right corner).
    void paintBottomShade (juce::Graphics& g)
    {
        const auto r = L.bottomBar.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    }

    // v0.8 SETTINGS view: a simple About panel centred on the photo - flat
    // plain text on a translucent dark panel, no embossing. The version text
    // here is a literal that must stay in sync with the CMake project VERSION.
    void paintAbout (juce::Graphics& g)
    {
        const auto p = L.about;

        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 18, { 0, 8 }).drawForRectangle (g, p);
        g.setColour (juce::Colours::black.withAlpha (0.58f));
        g.fillRoundedRectangle (p.toFloat(), 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (p.toFloat().reduced (0.5f), 14.0f, 1.0f);

        const auto cream = juce::Colour (0xfff5eeda);
        const int cx = p.getCentreX();

        g.setColour (cream);
        g.setFont (F::makeFont (32.0f, true, 0.22f));
        g.drawText ("TLM AMP", juce::Rectangle<int> (p.getX(), p.getY() + 34, p.getWidth(), 44), juce::Justification::centred, false);

        g.setColour (cream.withAlpha (0.85f));
        g.setFont (F::makeFont (15.0f, true));
        g.drawText ("Version 0.8.0", juce::Rectangle<int> (p.getX(), p.getY() + 92, p.getWidth(), 22), juce::Justification::centred, false);

        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.fillRect (cx - 90, p.getY() + 138, 180, 1);

        g.setColour (cream.withAlpha (0.92f));
        g.setFont (F::makeFont (14.0f, false));
        g.drawText ("Created by Thawng Ling Music", juce::Rectangle<int> (p.getX(), p.getY() + 158, p.getWidth(), 22), juce::Justification::centred, false);
        g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9")) + " 2026 Thawng Ling Music",
                    juce::Rectangle<int> (p.getX(), p.getY() + 188, p.getWidth(), 22), juce::Justification::centred, false);

        g.setColour (cream.withAlpha (0.60f));
        g.setFont (F::makeFont (10.5f, false));
        g.drawText ("Built with JUCE " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " NAM engine: NeuralAmpModelerCore (MIT)",
                    juce::Rectangle<int> (p.getX() + 20, p.getY() + 232, p.getWidth() - 40, 18), juce::Justification::centred, false);

        // Sam's mascot, small, standing at the panel's lower-right side
        if (stickerImage.isValid())
        {
            const auto st = juce::Rectangle<int> (p.getRight() - 96, p.getBottom() - 138, 69, 120);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.40f), (float) st.getCentreX(), (float) st.getBottom(),
                                                     juce::Colours::transparentBlack, (float) st.getCentreX() + 34.0f, (float) st.getBottom(), true));
            g.fillEllipse ((float) st.getX() + 3.0f, (float) st.getBottom() - 5.0f, (float) st.getWidth() - 6.0f, 9.0f);
            g.drawImageWithin (stickerImage, st.getX(), st.getY(), st.getWidth(), st.getHeight(),
                               juce::RectanglePlacement::centred, false);
        }
    }

    //--------------------------------------------------------------------------
    void paintHead (juce::Graphics& g)
    {
        const auto head = L.head;

        juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 22, { 0, 10 }).drawForRectangle (g, head);

        // pebbled tolex body
        g.setColour (skin.tolex);
        g.fillRoundedRectangle (head.toFloat(), 14.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (head.toFloat(), 14.0f);
            g.reduceClipRegion (clip);
            pebble (g, head, 11);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.08f), 0.0f, (float) head.getY(),
                                                     juce::Colours::transparentBlack, 0.0f, (float) head.getY() + 110.0f, false));
            g.fillRect (head);
        }
        g.setColour (skin.piping.withAlpha (0.9f));                         // piping
        g.drawRoundedRectangle (head.toFloat().reduced (3.0f), 12.0f, 2.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (head.toFloat(), 14.0f, 1.5f);

        paintPlate (g);
        paintGrille (g);
        paintHandle (g);

        for (auto p : { juce::Point<float> ((float) head.getX() + 9.0f, (float) head.getY() + 9.0f),
                        juce::Point<float> ((float) head.getRight() - 9.0f, (float) head.getY() + 9.0f),
                        juce::Point<float> ((float) head.getX() + 9.0f, (float) head.getBottom() - 9.0f),
                        juce::Point<float> ((float) head.getRight() - 9.0f, (float) head.getBottom() - 9.0f) })
            rivet (g, p, 3.5f);

        paintJackAndCable (g);
    }

    // Arched leather carry handle on top of the head box, on two chrome mounts -
    // the strap rises clear of the cabinet like the handle on a real amp head.
    void paintHandle (juce::Graphics& g)
    {
        const float cx = (float) L.head.getCentreX();
        const float baseY = (float) L.head.getY() + 3.0f;
        const juce::Point<float> p0 (cx - 78.0f, baseY), p2 (cx + 78.0f, baseY);
        const juce::Point<float> pc (cx, baseY - 52.0f);                 // quadratic control point (peak ~26 px up)

        const auto curve = [&] (juce::Point<float> ctrl, float t)
        {
            const float u = 1.0f - t;
            return juce::Point<float> (u * u * p0.x + 2.0f * u * t * ctrl.x + t * t * p2.x,
                                       u * u * p0.y + 2.0f * u * t * ctrl.y + t * t * p2.y);
        };

        // soft shadow the strap casts on the wall / box top
        juce::Path shadowPath;
        shadowPath.startNewSubPath (curve (pc, 0.0f) + juce::Point<float> (3.0f, 5.0f));
        for (float t = 0.05f; t <= 1.001f; t += 0.05f)
            shadowPath.lineTo (curve (pc, t) + juce::Point<float> (3.0f, 5.0f));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.strokePath (shadowPath, juce::PathStrokeType (13.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // strap body: outer curve out, inner curve back, filled with leather gradient
        const juce::Point<float> pcIn (cx, baseY - 30.0f);
        juce::Path strap;
        strap.startNewSubPath (curve (pc, 0.0f));
        for (float t = 0.05f; t <= 1.001f; t += 0.05f)
            strap.lineTo (curve (pc, t));
        for (float t = 1.0f; t >= -0.001f; t -= 0.05f)
            strap.lineTo (curve (pcIn, t));
        strap.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff54382a), 0.0f, baseY - 30.0f, juce::Colour (0xff1e130c), 0.0f, baseY + 4.0f, false));
        g.fillPath (strap);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.strokePath (strap, juce::PathStrokeType (1.0f));

        // lit centre line of the strap
        const juce::Point<float> pcMid (cx, baseY - 41.0f);
        juce::Path mid;
        mid.startNewSubPath (curve (pcMid, 0.03f));
        for (float t = 0.08f; t <= 0.971f; t += 0.05f)
            mid.lineTo (curve (pcMid, t));
        g.setColour (juce::Colour (0xff8a6248).withAlpha (0.65f));
        g.strokePath (mid, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // stitching: short dashes along the strap centre
        g.setColour (juce::Colour (0xffd9b878).withAlpha (0.55f));
        for (float t = 0.07f; t <= 0.931f; t += 0.055f)
        {
            const auto a = curve (pcMid, t), b = curve (pcMid, t + 0.028f);
            g.drawLine (a.x, a.y, b.x, b.y, 1.2f);
        }

        // chrome mounting brackets + rivets where the strap meets the box
        for (float mx : { p0.x, p2.x })
        {
            const auto mount = juce::Rectangle<float> (mx - 13.0f, baseY - 3.0f, 26.0f, 11.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f2f5), mount.getX(), mount.getY(), juce::Colour (0xff62626c), mount.getRight(), mount.getBottom(), false));
            g.fillRoundedRectangle (mount, 3.0f);
            g.setColour (juce::Colour (0xff232328));
            g.drawRoundedRectangle (mount, 3.0f, 0.8f);
            rivet (g, { mx, baseY + 2.5f }, 3.2f);
        }
    }

    //--------------------------------------------------------------------------
    void paintPlate (juce::Graphics& g)
    {
        const auto pl = L.plate.toFloat();

        // brushed metal faceplate
        g.setGradientFill (juce::ColourGradient (skin.plateTop, 0.0f, pl.getY(), skin.plateBot, 0.0f, pl.getBottom(), false));
        g.fillRoundedRectangle (pl, 6.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (pl, 6.0f);
            g.reduceClipRegion (clip);
            juce::Random rng (5);
            for (int y = L.plate.getY(); y < L.plate.getBottom(); ++y)
            {
                g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (rng.nextFloat() * 0.07f));
                g.drawHorizontalLine (y, pl.getX(), pl.getRight());
            }
        }
        g.setColour (skin.plateBot.darker (0.8f));
        g.drawRoundedRectangle (pl, 6.0f, 1.5f);
        g.setColour (skin.ink.withAlpha (0.8f));                            // engraved inner border
        g.drawRoundedRectangle (pl.reduced (6.0f), 4.0f, 1.0f);

        for (auto p : { juce::Point<float> (pl.getX() + 14.0f, pl.getY() + 14.0f), juce::Point<float> (pl.getRight() - 14.0f, pl.getY() + 14.0f),
                        juce::Point<float> (pl.getX() + 14.0f, pl.getBottom() - 14.0f), juce::Point<float> (pl.getRight() - 14.0f, pl.getBottom() - 14.0f) })
            plateScrew (g, p);

        // group dividers (after the input jack, before GAIN, before the amp-head selector)
        for (int col : { 0, 1, 7 })
        {
            const float x = L.colCentre (col, 0.0f).x - L.colWidth() * 0.5f;
            g.setColour (skin.ink.withAlpha (0.55f));
            g.fillRect (x, pl.getY() + 22.0f, 1.0f, pl.getHeight() - 44.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (x + 1.0f, pl.getY() + 22.0f, 1.0f, pl.getHeight() - 44.0f);
        }

        // ticks + numbers around the six rotary controls, captions under every column
        static const char* names[AmpLayout::numCols] = { "INPUT LVL", "GAIN", "BASS", "MID", "TREBLE", "PRESENCE", "OUTPUT", "AMP HEAD", "POWER" };

        const float a0 = juce::degreesToRadians (225.0f), a1 = juce::degreesToRadians (495.0f);
        const float R = AmpLayout::knobR;
        for (int col = 0; col < 7; ++col)
        {
            const auto c = L.colCentre (col, AmpLayout::knobY);
            for (int i = 0; i <= 10; ++i)
            {
                const float a = a0 + (float) i / 10.0f * (a1 - a0);
                const float sn = std::sin (a), cs = -std::cos (a);
                g.setColour (skin.ink);
                g.drawLine (c.x + sn * (R + 4.0f), c.y + cs * (R + 4.0f), c.x + sn * (R + 8.0f), c.y + cs * (R + 8.0f), i % 5 == 0 ? 1.6f : 1.0f);
                g.setFont (F::makeFont (8.0f, true));
                g.drawText (juce::String (i), juce::Rectangle<float> (c.x + sn * (R + 15.0f) - 8.0f, c.y + cs * (R + 15.0f) - 5.0f, 16.0f, 10.0f),
                            juce::Justification::centred, false);
            }
        }

        // amp-head selector: three positions (v0.6)
        {
            const auto c = L.colCentre (7, AmpLayout::knobY);
            for (int i = 0; i < 3; ++i)
            {
                const float a = a0 + (float) i / 2.0f * (a1 - a0);
                const float sn = std::sin (a), cs = -std::cos (a);
                g.setColour (skin.ink);
                g.drawLine (c.x + sn * (R + 4.0f), c.y + cs * (R + 4.0f), c.x + sn * (R + 9.0f), c.y + cs * (R + 9.0f), 1.6f);
                g.setFont (F::makeFont (9.0f, true));
                g.drawText (juce::String (i + 1), juce::Rectangle<float> (c.x + sn * (R + 16.0f) - 8.0f, c.y + cs * (R + 16.0f) - 6.0f, 16.0f, 12.0f),
                            juce::Justification::centred, false);
            }
        }

        g.setColour (skin.ink);
        g.setFont (F::makeFont (10.5f, true, 0.2f));
        for (int col = 0; col < AmpLayout::numCols; ++col)
        {
            if (col == 7)
                continue;       // live label (shows the selected head's name)
            const auto c = L.colCentre (col, AmpLayout::labelY);
            g.drawText (names[col], juce::Rectangle<float> (c.x - 46.0f, c.y - 8.0f, 92.0f, 16.0f), juce::Justification::centred, false);
        }
        const auto jc = L.jackCentre();
        g.drawText ("INPUT", juce::Rectangle<float> (jc.x - 30.0f, (float) L.plate.getY() + AmpLayout::labelY - 8.0f, 60.0f, 16.0f), juce::Justification::centred, false);
    }

    static void plateScrew (juce::Graphics& g, juce::Point<float> c)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f0f2), c.x - 3.5f, c.y - 3.5f, juce::Colour (0xff62626b), c.x + 4.0f, c.y + 4.0f, false));
        g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff25252a));
        g.drawLine (c.x - 3.0f, c.y + 1.0f, c.x + 3.0f, c.y - 1.0f, 1.2f);
    }

    //--------------------------------------------------------------------------
    // Woven speaker-cloth grille behind the logo
    void paintGrille (juce::Graphics& g)
    {
        const auto gr = L.grille;
        const auto f = gr.toFloat();

        g.setColour (skin.grille);
        g.fillRoundedRectangle (f, 4.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (f, 4.0f);
            g.reduceClipRegion (clip);

            // basket weave: alternating over/under threads, each lit like a little cylinder
            const int cell = 5;
            juce::Random rng (99);
            const auto thread = [&] (float x, float y, bool horizontal, float tint, bool sparkle)
            {
                auto light = skin.grilleH.withMultipliedBrightness (tint);
                auto dark = skin.grilleV.interpolatedWith (skin.grille, 0.4f);
                juce::ColourGradient cg (dark, horizontal ? x : x, horizontal ? y : y,
                                         dark, horizontal ? x : x + (float) cell, horizontal ? y + (float) cell : y, false);
                cg.addColour (0.5, sparkle ? skin.logoSub.withMultipliedBrightness (tint) : light);
                g.setGradientFill (cg);
                g.fillRect (x, y, (float) cell, (float) cell);
            };

            int row = 0;
            for (int y = gr.getY(); y < gr.getBottom(); y += cell, ++row)
            {
                int colIdx = 0;
                for (int x = gr.getX(); x < gr.getRight(); x += cell, ++colIdx)
                {
                    const bool horizontal = ((row + colIdx) & 1) == 0;
                    const float tint = 0.80f + rng.nextFloat() * 0.35f;
                    const bool sparkle = (horizontal && (row % 6 == 0) && rng.nextFloat() > 0.25f);
                    thread ((float) x, (float) y, horizontal, tint, sparkle);
                }
            }

            // fabric slubs (uneven threads)
            for (int i = 0; i < 260; ++i)
            {
                const float x = f.getX() + rng.nextFloat() * f.getWidth();
                const float y = f.getY() + rng.nextFloat() * f.getHeight();
                g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.10f));
                g.drawLine (x, y, x + 6.0f + rng.nextFloat() * 14.0f, y, 1.0f);
            }

            // lighting: soft vignette + a gentle sheen from the top
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, f.getCentreX(), f.getCentreY(),
                                                     juce::Colours::black.withAlpha (0.60f), f.getX(), f.getY(), true));
            g.fillRect (f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), 0.0f, f.getY(),
                                                     juce::Colours::transparentBlack, 0.0f, f.getY() + 46.0f, false));
            g.fillRect (f);

            // shadow pool behind the lettering so the logo pops off the cloth
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.62f), f.getCentreX(), f.getY() + 44.0f,
                                                     juce::Colours::transparentBlack, f.getCentreX() + 310.0f, f.getY() + 44.0f, true));
            g.fillEllipse (f.getCentreX() - 310.0f, f.getY() + 8.0f, 620.0f, 82.0f);
        }

        g.setColour (skin.piping);
        g.drawRoundedRectangle (f.expanded (1.0f), 5.0f, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (f.reduced (1.0f), 3.0f, 1.2f);

        // logo: embossed lettering
        const auto logoArea = juce::Rectangle<int> (gr.getX() + 140, gr.getY() + 6, gr.getWidth() - 280, 66);
        g.setFont (F::makeScript (60.0f));
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawText ("Archetype Thawng", logoArea.translated (3, 4), juce::Justification::centred, false);
        g.setColour (skin.logo);
        g.drawText ("Archetype Thawng", logoArea, juce::Justification::centred, false);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("Archetype Thawng", logoArea.translated (-1, -1), juce::Justification::centred, false);

        const float cx = (float) gr.getCentreX();
        const float ly = (float) gr.getY() + 78.0f;
        g.setColour (skin.logoSub.withAlpha (0.9f));
        g.fillRect (cx - 200.0f, ly + 6.0f, 80.0f, 1.0f);
        g.fillRect (cx + 120.0f, ly + 6.0f, 80.0f, 1.0f);
        g.setFont (F::makeFont (9.5f, true, 0.45f));
        g.drawText ("HAND-BUILT TONE  *  R&B / NEO-SOUL", juce::Rectangle<float> (cx - 130.0f, ly, 260.0f, 13.0f), juce::Justification::centred, false);
    }

    //--------------------------------------------------------------------------
    // Chrome 1/4" input jack with a guitar cable plugged in (cable runs off to the left)
    void paintJackAndCable (juce::Graphics& g)
    {
        const auto jc = L.jackCentre();
        const juce::Point<float> u (-0.80f, 0.60f);          // plug direction, pointing away from the jack
        const juce::Point<float> n (-u.y, u.x);              // perpendicular

        // socket: shadowed well, flat washer, hex nut, chrome bushing
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (jc.x - 23.0f, jc.y - 20.0f, 46.0f, 46.0f);

        // flat washer the nut tightens against (with its own cast shadow)
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (jc.x - 23.5f, jc.y - 21.5f, 47.0f, 47.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d9de), jc.x - 16.0f, jc.y - 18.0f, juce::Colour (0xff83838d), jc.x + 18.0f, jc.y + 20.0f, false));
        g.fillEllipse (jc.x - 23.0f, jc.y - 23.0f, 46.0f, 46.0f);
        g.setColour (juce::Colour (0xff33333a));
        g.drawEllipse (jc.x - 23.0f, jc.y - 23.0f, 46.0f, 46.0f, 1.0f);

        juce::Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const float a = juce::MathConstants<float>::pi / 3.0f * (float) i + 0.26f;
            const juce::Point<float> p (jc.x + 20.0f * std::cos (a), jc.y + 20.0f * std::sin (a));
            if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
        }
        hex.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafafc), jc.x - 14.0f, jc.y - 16.0f, juce::Colour (0xff6c6c76), jc.x + 16.0f, jc.y + 18.0f, false));
        g.fillPath (hex);
        g.setColour (juce::Colour (0xff2b2b30));
        g.strokePath (hex, juce::PathStrokeType (1.0f));
        {   // specular edge along the nut's upper-left facets
            juce::Path glint;
            glint.addCentredArc (jc.x, jc.y, 19.0f, 19.0f, 0.0f, juce::degreesToRadians (-128.0f), juce::degreesToRadians (-38.0f), true);
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.strokePath (glint, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9e9ee), jc.x - 8.0f, jc.y - 9.0f, juce::Colour (0xff7c7c86), jc.x + 9.0f, jc.y + 10.0f, false));
        g.fillEllipse (jc.x - 12.0f, jc.y - 12.0f, 24.0f, 24.0f);
        g.setColour (juce::Colour (0xff1c1c20));
        g.drawEllipse (jc.x - 12.0f, jc.y - 12.0f, 24.0f, 24.0f, 1.0f);

        // cable path (drawn first so the plug sits on top). v0.8 route, Cory
        // Wong style: out of the jack the cable falls straight DOWN along the
        // LEFT SIDE of the head, hugging just outside the cabinet's left edge,
        // then pools along the floor line at the head's bottom-left - it never
        // crosses the grille cloth.
        const auto along = [&] (float d) { return juce::Point<float> (jc.x + u.x * d, jc.y + u.y * d); };
        const auto start = along (92.0f);
        const float edgeX = (float) L.head.getX() - 10.0f;          // just outside the cabinet's left edge
        const float floorY = (float) L.head.getBottom() + 5.0f;    // the surface the head stands on
        juce::Path cable;
        cable.startNewSubPath (start);
        cable.cubicTo (start.x - 14.0f, start.y + 26.0f, edgeX + 6.0f, start.y + 62.0f, edgeX, start.y + 108.0f);
        cable.cubicTo (edgeX - 3.0f, floorY - 34.0f, edgeX + 16.0f, floorY - 4.0f, edgeX + 62.0f, floorY - 2.0f);
        cable.cubicTo (edgeX + 96.0f, floorY + 1.0f, edgeX + 118.0f, floorY - 7.0f, edgeX + 152.0f, floorY - 5.0f);

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (cable, juce::PathStrokeType (10.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (3.0f, 5.0f));
        g.setColour (juce::Colour (0xff0d0d0f));
        g.strokePath (cable, juce::PathStrokeType (8.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xff2e2e34));                       // braided-jacket mid tone
        g.strokePath (cable, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (-1.2f, -1.8f));
        g.setColour (juce::Colours::white.withAlpha (0.22f));          // sheen along the top of the jacket
        g.strokePath (cable, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (-2.2f, -2.4f));

        // plug pieces, each a quad along the axis with a gradient across it
        const auto segment = [&] (float d0, float d1, float w0, float w1, juce::Colour edge, juce::Colour mid)
        {
            const auto a = along (d0), b = along (d1);
            juce::Path p;
            p.startNewSubPath (a.x - n.x * w0 * 0.5f, a.y - n.y * w0 * 0.5f);
            p.lineTo (b.x - n.x * w1 * 0.5f, b.y - n.y * w1 * 0.5f);
            p.lineTo (b.x + n.x * w1 * 0.5f, b.y + n.y * w1 * 0.5f);
            p.lineTo (a.x + n.x * w0 * 0.5f, a.y + n.y * w0 * 0.5f);
            p.closeSubPath();
            const float w = juce::jmax (w0, w1) * 0.5f;
            juce::ColourGradient cg (edge, a.x - n.x * w, a.y - n.y * w, edge, a.x + n.x * w, a.y + n.y * w, false);
            cg.addColour (0.35, mid);
            cg.addColour (0.5, mid.brighter (0.35f));
            g.setGradientFill (cg);
            g.fillPath (p);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.strokePath (p, juce::PathStrokeType (0.8f));
        };

        segment (6.0f, 40.0f, 10.0f, 10.0f, juce::Colour (0xff5d5d67), juce::Colour (0xffe8e8ee));      // chrome barrel
        segment (40.0f, 46.0f, 13.0f, 13.0f, juce::Colour (0xff3a3a40), juce::Colour (0xffb0b0ba));      // collar
        for (float d : { 42.0f, 44.5f })                                                                // grooves
        {
            const auto a = along (d);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawLine (a.x - n.x * 6.5f, a.y - n.y * 6.5f, a.x + n.x * 6.5f, a.y + n.y * 6.5f, 0.8f);
        }
        segment (46.0f, 78.0f, 15.0f, 15.0f, juce::Colour (0xff101012), juce::Colour (0xff3b3b42));      // sleeve
        for (float d = 52.0f; d < 76.0f; d += 4.0f)                                                     // grip ribs
        {
            const auto a = along (d);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.drawLine (a.x - n.x * 7.0f, a.y - n.y * 7.0f, a.x + n.x * 7.0f, a.y + n.y * 7.0f, 1.0f);
        }
        segment (78.0f, 94.0f, 15.0f, 8.0f, juce::Colour (0xff0b0b0d), juce::Colour (0xff2c2c32));       // strain relief
    }

    //--------------------------------------------------------------------------
    void paintBoard (juce::Graphics& g)
    {
        const auto b = L.board;

        // v0.8: the board is a physical slab sitting in the room (pedals view) -
        // a soft shadow on the photograph's floor, then the dark board itself
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 18, { 0, 8 }).drawForRectangle (g, b);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2b30), 0.0f, (float) b.getY(), juce::Colour (0xff16171a), 0.0f, (float) b.getBottom(), false));
        g.fillRoundedRectangle (b.toFloat(), 10.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (b.toFloat(), 10.0f);
            g.reduceClipRegion (clip);
            speckle (g, b, 14000, 3, 0.10f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.drawRoundedRectangle (b.toFloat(), 10.0f, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (b.toFloat().reduced (1.5f), 9.0f, 1.0f);

        // aluminium rail along the top edge of the board
        const auto rail = juce::Rectangle<float> ((float) b.getX() + 12.0f, (float) b.getY() + 7.0f, (float) b.getWidth() - 24.0f, 9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd0d0d6), 0.0f, rail.getY(), juce::Colour (0xff6f6f78), 0.0f, rail.getBottom(), false));
        g.fillRect (rail);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (rail.getX(), rail.getBottom(), rail.getWidth(), 2.0f);
        for (float x = rail.getX() + 18.0f; x < rail.getRight() - 8.0f; x += 70.0f)
        {
            g.setColour (juce::Colour (0xff3a3a40));
            g.fillEllipse (x - 2.0f, rail.getCentreY() - 2.0f, 4.0f, 4.0f);
        }

        paintPatchCables (g);
    }

    // Short patch cables linking each pedal's top output jack to the next pedal's
    // top input jack, like a wired-up pedalboard. LAYERING CHOICE: they are drawn
    // here, in the backdrop (which sits behind every child component), and routed
    // through the channel just above the pedal enclosures (between the board rail
    // and the pedal tops) - so they can never cover a knob, switch or label, and
    // never intercept a mouse event. The plug barrels disappear behind the pedal
    // tops, and each pedal draws its own socket washer at the same spot, so the
    // plugs read as seated in the top jacks.
    void paintPatchCables (juce::Graphics& g)
    {
        static const juce::Colour cableColours[] = { juce::Colour (0xff35312c), juce::Colour (0xff4a2320),
                                                     juce::Colour (0xff22333a), juce::Colour (0xff3a3230),
                                                     juce::Colour (0xff2c2c30) };
        const float topY = (float) AmpLayout::pedalY;

        for (int i = 0; i < AmpLayout::numPedals - 1; ++i)
        {
            const juce::Point<float> outPt ((float) (AmpLayout::pedalX (i)     + AmpLayout::pedalJackOut), topY);
            const juce::Point<float> inPt  ((float) (AmpLayout::pedalX (i + 1) + AmpLayout::pedalJackIn),  topY);
            const auto col = cableColours[i % 5];

            // plug barrels first (the cable lies over their tops); their lower
            // halves are painted over by the pedal enclosures themselves
            for (auto p : { outPt, inPt })
            {
                const auto barrel = juce::Rectangle<float> (p.x - 5.5f, topY - 13.0f, 11.0f, 17.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f0f3), barrel.getX(), barrel.getY(),
                                                         juce::Colour (0xff5d5d66), barrel.getRight(), barrel.getY(), false));
                g.fillRoundedRectangle (barrel, 3.0f);
                g.setColour (juce::Colours::black.withAlpha (0.65f));
                g.drawRoundedRectangle (barrel, 3.0f, 0.8f);
                g.setColour (juce::Colour (0xff17171a));
                g.fillRect (barrel.getX() + 0.5f, topY - 4.5f, barrel.getWidth() - 1.0f, 3.0f);   // rubber collar ring
            }

            // the cable itself: a gentle hump between the two plugs, sagging
            // nowhere near any control (it stays inside the channel)
            juce::Path cable;
            cable.startNewSubPath (outPt.x, topY - 11.0f);
            cable.cubicTo (outPt.x + 12.0f, topY - 21.0f, inPt.x - 12.0f, topY - 21.0f, inPt.x, topY - 11.0f);

            g.setColour (juce::Colours::black.withAlpha (0.40f));
            g.strokePath (cable, juce::PathStrokeType (5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                          juce::AffineTransform::translation (1.5f, 2.5f));
            g.setColour (col);
            g.strokePath (cable, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colours::white.withAlpha (0.20f));
            g.strokePath (cable, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                          juce::AffineTransform::translation (-1.0f, -1.2f));
        }
    }

    AmpLayout L;
    int skinIndex = 1;
    AmpSkin skin = AmpSkin::forVoice (1);

    // v0.8: embedded artwork + which view the scene shows (0 amp, 1 pedals, 2 settings)
    juce::Image bgImage, stickerImage;
    int viewMode = 0;
};
