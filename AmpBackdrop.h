#pragma once
#include "TLMLookAndFeel.h"

// Fixed window geometry (the editor is 1040 x 700)
struct AmpLayout
{
    static constexpr int W = 1040, H = 700;
    static constexpr int numCols = 9;                      // input | gain | bass | mid | treble | presence | output | voicing | power
    static constexpr float knobR = 30.0f, knobY = 62.0f, labelY = 126.0f;

    juce::Rectangle<int> bar     { 24, 12, 992, 54 };
    juce::Rectangle<int> handle  { 400, 74, 240, 22 };
    juce::Rectangle<int> head    { 24, 90, 992, 292 };
    juce::Rectangle<int> plate   { 40, 106, 960, 152 };
    juce::Rectangle<int> grille  { 40, 266, 960, 104 };
    juce::Rectangle<int> board   { 0, 396, 1040, 304 };

    static constexpr int numPedals = 6, pedalW = 160, pedalH = 276, pedalGap = 8, pedalY = 408;
    static int pedalX (int i) { return (W - (numPedals * pedalW + (numPedals - 1) * pedalGap)) / 2 + i * (pedalW + pedalGap); }

    juce::Point<float> colCentre (int col, float yOff) const
    {
        const float colW = (float) (plate.getWidth() - 32) / (float) numCols;
        return { (float) plate.getX() + 16.0f + colW * ((float) col + 0.5f), (float) plate.getY() + yOff };
    }
    float colWidth() const { return (float) (plate.getWidth() - 32) / (float) numCols; }
};

// Colour scheme of each amp head (index = amp model)
struct AmpSkin
{
    juce::Colour tolex, piping, plateTop, plateBot, ink, grille, grilleH, grilleV, logo, logoSub;

    static AmpSkin forVoice (int v)
    {
        using C = juce::Colour;
        switch (v)
        {
            case 3:  // Pearl Clean: black tolex, silver blackface plate, blue-silver cloth
                return { C (0xff101216), C (0xffc4ccd6), C (0xffeef1f5), C (0xffaab4c2), C (0xff16202c),
                         C (0xff1a2736), C (0xff5d7c9c), C (0xff0b121a), C (0xffe8f0f8), C (0xff9fb6cc) };
            case 4:  // Plexi Drive: oxblood tolex, pale gold plate
                return { C (0xff3d1412), C (0xffe8d8a8), C (0xfff0dd9c), C (0xffc09a48), C (0xff2a1608),
                         C (0xff1c1410), C (0xff8a6a2c), C (0xff0c0805), C (0xfff4e2a8), C (0xffd2a64e) };
            case 5:  // Crimson Gain: black tolex, dark brushed plate, red trim
                return { C (0xff0c0c0e), C (0xffc0392b), C (0xff4a4a52), C (0xff18181b), C (0xffeee6d2),
                         C (0xff150f0f), C (0xff5a1c18), C (0xff060404), C (0xffffe6d0), C (0xffd94f3d) };
            default: // the three original heads: black tolex + brushed gold
                return { C (0xff141210), C (0xffd9c9a0), C (0xffe2c581), C (0xffb08a47), C (0xff2a1d0c),
                         C (0xff2c2218), C (0xff6a5238), C (0xff120d08), C (0xfff2e3b8), C (0xffc8a965) };
        }
    }
};

// All static artwork. It is cached as an image, so it is only drawn once.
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
        const int v = juce::jlimit (0, 5, voice);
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
        paintBar (g);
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
    void paintBar (juce::Graphics& g)
    {
        const auto r = L.bar.toFloat();

        // walnut
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff53321e), 0.0f, r.getY(), juce::Colour (0xff2a190e), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);

        juce::Random rng (77);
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

        // engraved section captions
        g.setColour (F::cream.withAlpha (0.85f));
        g.setFont (F::makeFont (10.0f, true, 0.3f));
        g.drawText ("PRESET", juce::Rectangle<int> (38, 24, 54, 30), juce::Justification::centredLeft, false);
        g.drawText ("NAM", juce::Rectangle<int> (516, 24, 38, 30), juce::Justification::centredLeft, false);

        for (int x : { 508, 812 })
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRect (x, 22, 2, 34);
            g.setColour (juce::Colour (0xffc9a85c).withAlpha (0.35f));
            g.fillRect (x + 2, 22, 1, 34);
        }
    }

    //--------------------------------------------------------------------------
    void paintHead (juce::Graphics& g)
    {
        const auto head = L.head;

        juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 22, { 0, 10 }).drawForRectangle (g, head);

        // tolex body
        g.setColour (skin.tolex);
        g.fillRoundedRectangle (head.toFloat(), 14.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (head.toFloat(), 14.0f);
            g.reduceClipRegion (clip);
            speckle (g, head, 9000, 11, 0.10f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), 0.0f, (float) head.getY(),
                                                     juce::Colours::transparentBlack, 0.0f, (float) head.getY() + 90.0f, false));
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

        // brushed gold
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

        // group dividers
        for (int col : { 1, 7 })
        {
            const float x = L.colCentre (col, 0.0f).x - L.colWidth() * 0.5f;
            g.setColour (skin.ink.withAlpha (0.55f));
            g.fillRect (x, pl.getY() + 22.0f, 1.0f, pl.getHeight() - 44.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (x + 1.0f, pl.getY() + 22.0f, 1.0f, pl.getHeight() - 44.0f);
        }

        // ticks + numbers around the six rotary controls, labels under every column
        static const char* names[AmpLayout::numCols] = { "INPUT", "GAIN", "BASS", "MID", "TREBLE", "PRESENCE", "OUTPUT", "AMP HEAD", "POWER" };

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
                g.setFont (F::makeFont (8.5f, true));
                g.drawText (juce::String (i), juce::Rectangle<float> (c.x + sn * (R + 16.0f) - 8.0f, c.y + cs * (R + 16.0f) - 5.5f, 16.0f, 11.0f),
                            juce::Justification::centred, false);
            }
        }

        // amp-head selector: six positions
        {
            const auto c = L.colCentre (7, AmpLayout::knobY);
            for (int i = 0; i < 6; ++i)
            {
                const float a = a0 + (float) i / 5.0f * (a1 - a0);
                const float sn = std::sin (a), cs = -std::cos (a);
                g.setColour (skin.ink);
                g.drawLine (c.x + sn * (R + 4.0f), c.y + cs * (R + 4.0f), c.x + sn * (R + 9.0f), c.y + cs * (R + 9.0f), 1.6f);
                g.setFont (F::makeFont (9.5f, true));
                g.drawText (juce::String (i + 1), juce::Rectangle<float> (c.x + sn * (R + 17.0f) - 8.0f, c.y + cs * (R + 17.0f) - 6.0f, 16.0f, 12.0f),
                            juce::Justification::centred, false);
            }
        }

        g.setColour (skin.ink);
        g.setFont (F::makeFont (11.0f, true, 0.2f));
        for (int col = 0; col < AmpLayout::numCols; ++col)
        {
            if (col == 7)
                continue;
            const auto c = L.colCentre (col, AmpLayout::labelY);
            g.drawText (names[col], juce::Rectangle<float> (c.x - 50.0f, c.y - 8.0f, 100.0f, 16.0f), juce::Justification::centred, false);
        }
    }

    static void plateScrew (juce::Graphics& g, juce::Point<float> c)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f0f2), c.x - 3.5f, c.y - 3.5f, juce::Colour (0xff62626b), c.x + 4.0f, c.y + 4.0f, false));
        g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff25252a));
        g.drawLine (c.x - 3.0f, c.y + 1.0f, c.x + 3.0f, c.y - 1.0f, 1.2f);
    }

    //--------------------------------------------------------------------------
    void paintGrille (juce::Graphics& g)
    {
        const auto gr = L.grille;
        const auto f = gr.toFloat();

        g.setColour (skin.grille);
        g.fillRoundedRectangle (f, 4.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (gr);
            for (int y = gr.getY(); y < gr.getBottom(); y += 3)
            {
                g.setColour (skin.grilleH.withAlpha (0.45f));
                g.drawHorizontalLine (y, f.getX(), f.getRight());
            }
            for (int x = gr.getX(); x < gr.getRight(); x += 3)
            {
                g.setColour (skin.grilleV.withAlpha (0.45f));
                g.drawVerticalLine (x, f.getY(), f.getBottom());
            }
            speckle (g, gr, 2500, 21, 0.07f);
        }

        g.setColour (skin.piping);
        g.drawRoundedRectangle (f.expanded (1.0f), 5.0f, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (f.reduced (1.0f), 3.0f, 1.2f);

        // logo plaque
        const auto logoArea = juce::Rectangle<int> (gr.getX() + 140, gr.getY() + 6, gr.getWidth() - 280, 66);
        auto script = F::makeScript (60.0f);
        g.setFont (script);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.drawText ("Archetype Thawng", logoArea.translated (3, 3), juce::Justification::centred, false);
        g.setColour (skin.logo);
        g.drawText ("Archetype Thawng", logoArea, juce::Justification::centred, false);

        const float cx = (float) gr.getCentreX();
        const float ly = (float) gr.getY() + 78.0f;
        g.setColour (skin.logoSub.withAlpha (0.9f));
        g.fillRect (cx - 200.0f, ly + 6.0f, 80.0f, 1.0f);
        g.fillRect (cx + 120.0f, ly + 6.0f, 80.0f, 1.0f);
        g.setFont (F::makeFont (9.5f, true, 0.45f));
        g.drawText ("HAND-BUILT TONE  *  R&B / NEO-SOUL", juce::Rectangle<float> (cx - 130.0f, ly, 260.0f, 13.0f), juce::Justification::centred, false);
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
