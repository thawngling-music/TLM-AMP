#pragma once
#include "TLMLookAndFeel.h"

// Fixed window geometry (the editor is 1040 x 740)
struct AmpLayout
{
    static constexpr int W = 1040, H = 740;
    static constexpr int numCols = 9;                      // input level | gain | bass | mid | treble | presence | output | amp head | power
    static constexpr float knobR = 27.0f, knobY = 62.0f, labelY = 126.0f, jackW = 84.0f;

    juce::Rectangle<int> bar     { 24, 12, 992, 54 };
    juce::Rectangle<int> handle  { 400, 74, 240, 22 };
    juce::Rectangle<int> head    { 24, 90, 992, 292 };
    juce::Rectangle<int> plate   { 40, 106, 960, 152 };
    juce::Rectangle<int> grille  { 40, 266, 960, 104 };
    juce::Rectangle<int> strip   { 24, 394, 992, 38 };     // amp-head chooser
    juce::Rectangle<int> board   { 0, 440, 1040, 300 };

    static constexpr int numPedals = 6, pedalW = 160, pedalH = 276, pedalGap = 8, pedalY = 452;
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
    static juce::Rectangle<int> headButton (int i) { return { 116 + i * 258, 400, 250, 26 }; }
    static juce::Rectangle<int> lockButton() { return { 896, 400, 100, 26 }; }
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
                return { C (0xffcdb488), C (0xff6b4a2a), C (0xfff6efdd), C (0xffd8c49a), C (0xff2a2018),
                         C (0xffbfa071), C (0xffe6cf9e), C (0xff8a6a42), C (0xff4a2f18), C (0xff7a5a30) };
            case 2:  // Crimson Gain: black tolex, dark brushed panel, red piping/accent
                return { C (0xff0c0c0e), C (0xffc0392b), C (0xff4a4a52), C (0xff18181b), C (0xffeee6d2),
                         C (0xff150f0f), C (0xff7a2a24), C (0xff060404), C (0xffffe6d0), C (0xffd94f3d) };
            case 1:
            default: // Warm Blend: warm tweed-brown tolex, brown-gold panel, tan grille cloth
                return { C (0xff8a5a2e), C (0xffe8d8a8), C (0xffc99a52), C (0xff8a5f26), C (0xff2e1c08),
                         C (0xff6e4a26), C (0xffb08348), C (0xff3a2410), C (0xfff2ddab), C (0xffd9a95e) };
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

    void paint (juce::Graphics& g) override
    {
        paintWindow (g);
        paintWood (g, L.bar);
        paintBarText (g);
        paintWood (g, L.strip);
        paintStripText (g);
        paintHead (g);
        paintBoard (g);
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
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a1511), 0.0f, 0.0f, juce::Colour (0xff0b0907), 0.0f, (float) getHeight(), false));
        g.fillAll();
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
        g.setColour (F::cream.withAlpha (0.85f));
        g.setFont (F::makeFont (9.5f, true, 0.25f));
        // starts clear of the bar's left rivet (centre x=35) and ends before the
        // preset "<" button at x=94 - the old rect overlapped the rivet and the
        // letter-spaced text clipped at both edges
        g.drawText ("PRESET", juce::Rectangle<int> (43, 24, 50, 30), juce::Justification::centredLeft, false);
        g.drawText ("NAM", juce::Rectangle<int> (516, 24, 38, 30), juce::Justification::centredLeft, false);
        divider (g, 508, 22, 34);
        divider (g, 812, 22, 34);
    }

    void paintStripText (juce::Graphics& g)
    {
        g.setColour (F::cream.withAlpha (0.85f));
        g.setFont (F::makeFont (9.5f, true, 0.25f));
        // clear of the strip's left rivet and of the first head button (x=116);
        // the old 70 px rect was too narrow for the letter-spaced text
        g.drawText ("AMP HEAD", juce::Rectangle<int> (43, L.strip.getY() + 4, 70, 30), juce::Justification::centredLeft, false);
        divider (g, 889, L.strip.getY() + 4, 30);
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

    void paintHandle (juce::Graphics& g)
    {
        const auto h = L.handle.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (h.translated (0.0f, 4.0f), 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a3426), 0.0f, h.getY(), juce::Colour (0xff1c120b), 0.0f, h.getBottom(), false));
        g.fillRoundedRectangle (h, 10.0f);
        g.setColour (juce::Colour (0xffc9a85c).withAlpha (0.55f));       // stitching
        for (float x = h.getX() + 16.0f; x < h.getRight() - 14.0f; x += 8.0f)
            g.fillRect (x, h.getCentreY() - 0.5f, 4.0f, 1.2f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (h, 10.0f, 1.2f);
        rivet (g, { h.getX() + 9.0f, h.getCentreY() }, 5.0f);
        rivet (g, { h.getRight() - 9.0f, h.getCentreY() }, 5.0f);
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

        // socket: shadowed well, hex nut, chrome bushing
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (jc.x - 23.0f, jc.y - 20.0f, 46.0f, 46.0f);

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

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9e9ee), jc.x - 8.0f, jc.y - 9.0f, juce::Colour (0xff7c7c86), jc.x + 9.0f, jc.y + 10.0f, false));
        g.fillEllipse (jc.x - 12.0f, jc.y - 12.0f, 24.0f, 24.0f);
        g.setColour (juce::Colour (0xff1c1c20));
        g.drawEllipse (jc.x - 12.0f, jc.y - 12.0f, 24.0f, 24.0f, 1.0f);

        // cable path (drawn first so the plug sits on top)
        const auto along = [&] (float d) { return juce::Point<float> (jc.x + u.x * d, jc.y + u.y * d); };
        const auto start = along (92.0f);
        juce::Path cable;
        cable.startNewSubPath (start);
        cable.cubicTo (start.x - 10.0f, start.y + 8.0f, start.x - 24.0f, start.y + 18.0f, -6.0f, start.y + 54.0f);

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (cable, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (3.0f, 5.0f));
        g.setColour (juce::Colour (0xff0d0d0f));
        g.strokePath (cable, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.strokePath (cable, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (-1.5f, -1.5f));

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

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff25262a), 0.0f, (float) b.getY(), juce::Colour (0xff141517), 0.0f, (float) b.getBottom(), false));
        g.fillRect (b);
        speckle (g, b, 14000, 3, 0.10f);

        // aluminium rail along the top of the pedalboard
        const auto rail = juce::Rectangle<float> (0.0f, (float) b.getY(), (float) b.getWidth(), 9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd0d0d6), 0.0f, rail.getY(), juce::Colour (0xff6f6f78), 0.0f, rail.getBottom(), false));
        g.fillRect (rail);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (0.0f, rail.getBottom(), (float) b.getWidth(), 2.0f);
        for (float x = 20.0f; x < (float) b.getWidth(); x += 70.0f)
        {
            g.setColour (juce::Colour (0xff3a3a40));
            g.fillEllipse (x - 2.0f, rail.getCentreY() - 2.0f, 4.0f, 4.0f);
        }
    }

    AmpLayout L;
    int skinIndex = 1;
    AmpSkin skin = AmpSkin::forVoice (1);
};
