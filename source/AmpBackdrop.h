#pragma once
#include "TLMLookAndFeel.h"
#include "BinaryData.h"   // v0.8: embedded artwork (TLMImages CMake target)

// Fixed window geometry (1280 x 880 since v0.8)
// v0.9 "TLM Signature" redesign (UI ONLY - no audio code changed): the dark
// studio photograph is gone. The scene is a code-drawn pastel blue-grey room
// in the Neural Archetype design language Sam confirmed: a black top bar
// with the utility controls, a gold script "TLM Signature" title under it
// with the AMP | PEDALS | EQ view pills beneath, and a thin black bottom
// bar (TUNER + SETTINGS left, "DEVELOPED BY Thawng Ling" right). The amp
// head is centred (840 wide) in a pastel skin; on its grille sits a gold
// engraved plate carrying the "TLM Signature" script and Sam's mascot
// sticker (Mateus Asato plate style). A fourth view, EQ, shows the amp's
// existing tone controls as large faders (same parameters - no new DSP).
// Layout: head plate column pitch (804 - 32 - 84) / 9 = 76.4 px, clear of
// the 62 px knob bounds; the pedal row is 6 x 185 + 5 x 16 gaps = 1190 px,
// centred with 45 px margins inside the board slab.
struct AmpLayout
{
    static constexpr int W = 1280, H = 880;
    static constexpr int numCols = 9;                      // input level | gain | bass | mid | treble | presence | output | amp head | power
    static constexpr float knobR = 27.0f, knobY = 68.0f, labelY = 136.0f, jackW = 84.0f;

    juce::Rectangle<int> bar     { 28, 14, 1224, 54 };
    juce::Rectangle<int> handle  { 460, 170, 180, 36 };    // arched strap above the head box (drawn from the head's centre)
    juce::Rectangle<int> head    { 220, 196, 840, 302 };   // v0.9: centred in the window
    juce::Rectangle<int> plate   { 238, 214, 804, 162 };
    juce::Rectangle<int> grille  { 238, 386, 804, 102 };
    juce::Rectangle<int> goldPlate { 756, 396, 272, 82 };  // v0.9: engraved TLM Signature plate on the grille (lower-right)
    juce::Rectangle<int> strip   { 200, 784, 880, 38 };    // v0.10: amp-head chooser, under the amp image
    juce::Rectangle<int> eqPanel { 200, 216, 880, 440 };   // v0.11: widened for six faders (faders placed by the editor)

    // EQ view: six fader slots across the panel (HIGH PASS / BASS / MID / TREBLE / PRESENCE / LOW PASS)
    static int eqSlotCentreX (int i) { return 290 + i * 140; }
    static constexpr int eqFaderY = 300, eqFaderH = 250;
    juce::Rectangle<int> board   { 55, 271, 1170, 565 };   // pedalboard slab (pedals view only)
    juce::Rectangle<int> about   { 365, 215, 550, 410 };   // About panel (settings view only)
    juce::Rectangle<int> bottomBar { 0, 840, 1280, 40 };   // v0.11: full-bleed bottom bar, flush to both side edges and the bottom edge (SETTINGS/TUNER buttons live here, all views)

    // on the pedals view, a channel above the enclosures (y 308..330) carries
    // the patch cables between pedals
    static constexpr int numPedals = 5, pedalW = 168, pedalH = 318, pedalGap = 26, pedalY = 300;   // v0.17.1: five pedals (gate -> AMP view, doubler/env/octaver -> FXS)
    static constexpr int pedalJackIn = 0;                  // v0.15: the input jack is the pedal's left edge (side jacks now)
    static constexpr int pedalJackOut = pedalW;            // v0.15: the output jack is the pedal's right edge
    static int pedalX (int i) { return (W - (numPedals * pedalW + (numPedals - 1) * pedalGap)) / 2 + i * (pedalW + pedalGap); }

    // v0.17.1 FXS view: three larger units (ENV FILTER / OCTAVER /
    // DOUBLER) standing on the room floor like the pedals.
    static constexpr int numFxs = 3, fxsW = 210, fxsH = 398, fxsGap = 90, fxsY = 260;
    static int fxsX (int i) { return (W - (numFxs * fxsW + (numFxs - 1) * fxsGap)) / 2 + i * (fxsW + fxsGap); }

    // v0.17.1 gate cluster on the AMP view (bottom-left, clear of the
    // head-names row and the view icon row).
    static juce::Rectangle<int> gatePanel() { return { 36, 748, 424, 80 }; }

    float colWidth() const { return ((float) plate.getWidth() - 32.0f - jackW) / (float) numCols; }

    juce::Point<float> colCentre (int col, float yOff) const
    {
        return { (float) plate.getX() + 16.0f + jackW + colWidth() * ((float) col + 0.5f), (float) plate.getY() + yOff };
    }

    juce::Point<float> jackCentre() const
    {
        return { (float) plate.getX() + 16.0f + jackW * 0.5f, (float) plate.getY() + knobY };
    }

    // amp-head chooser (v0.13): the three head names are plain transparent
    // text centred under the amp (no black strip any more - Sam), and LOCK
    // HEAD sits on its own at the right-hand side.
    // v0.16.2: the names row moved up to sit directly under the new stack
    // (the view icon buttons sit under the names).
    static juce::Rectangle<int> headButton (int i) { return { 385 + i * 180, 724, 170, 26 }; }
    static juce::Rectangle<int> lockButton() { return { 1130, 724, 124, 26 }; }

    // CAB view (v0.16.2): the same stack artwork (head on cab in one
    // image), drawn smaller and higher, with the mic controls in the left
    // (A) and right (B) columns as before.
    static juce::Rectangle<int> cabStackRect() { return { 180, 130, 920, 421 }; }
    // Map an AMP-view design point onto the stacked head in the CAB view:
    // an affine map between the two stack placements (ampScene below and
    // cabStackRect above). The editor uses this to keep the head's real
    // knobs / power / lamp / bright on the stacked head.
    static juce::Point<int> cabStackPoint (juce::Point<int> design)
    {
        const double sx = 920.0 / 1364.0, sy = 421.0 / 624.0;
        return { juce::roundToInt (180.0 + (design.x + 42) * sx),
                 juce::roundToInt (130.0 + (design.y - 62) * sy) };
    }
    static juce::Point<int> cabGrilleCentre() { return { 640, 325 }; }
    static juce::Point<int> micKnobCentre (bool micB, int i)   // i: 0 position, 1 distance, 2 level
    {
        return { micB ? 1130 : 150, 372 + i * 110 };
    }
    static juce::Point<int> roomKnobCentre() { return { 150, 716 }; }
    static juce::Rectangle<int> micTypeBox (bool micB) { return { micB ? 1016 : 36, 276, 228, 28 }; }

    // EQ view (v0.13): one rack panel, two switchable units.
    juce::Rectangle<int> eqUnitPanel { 150, 196, 980, 486 };
    static juce::Point<int> paraFreqCentre (int i) { return { 400 + i * 160, 340 }; }
    static juce::Point<int> paraGainCentre (int i) { return { 400 + i * 160, 520 }; }
    static juce::Point<int> paraHpCentre() { return { 245, 340 }; }
    static juce::Point<int> paraLpCentre() { return { 1035, 340 }; }
    static juce::Point<int> pultKnobCentre (int i) { return { 350 + i * 170, 334 }; }   // boost, atten, boost, atten
    static juce::Point<int> pultBandwidthCentre() { return { 565, 512 }; }
    static juce::Rectangle<int> pultLowFreqBox()  { return { 262, 486, 150, 30 }; }
    static juce::Rectangle<int> pultHighFreqBox() { return { 718, 486, 150, 30 }; }
    static juce::Rectangle<int> pultAttenSelBox() { return { 906, 486, 120, 30 }; }

    // v0.16.2: the amp is ONE rendered stack artwork per voice (head on
    // cab, studio background keyed out) drawn into ampScene - the rect the
    // approved preview was composed with (the image is wider than the
    // window; its transparent margins fall off the sides). The real knobs
    // sit on the artwork's blank silver strip along the TOP of the face:
    // centres measured from the artwork (the baked jack + cable are at
    // the strip's right end, purely decorative). Lamp + power + the new
    // BRIGHT toggle sit at the strip's left end.
    juce::Rectangle<int> ampScene { -42, 62, 1364, 624 };
    juce::Rectangle<int> tunerRect { 199, 300, 882, 210 };   // over the artwork's grille + cab top
    static juce::Point<int> panelKnobCentre (int i)
    {
        static const int xs[8] = { 262, 371, 480, 588, 697, 806, 914, 1023 };
        return { xs[juce::jlimit (0, 7, i)], 190 };
    }
    static juce::Point<int> powerCentre()  { return { 170, 204 }; }
    static juce::Point<int> lampCentre()   { return { 170, 170 }; }
    static juce::Point<int> brightCentre() { return { 208, 190 }; }
    static juce::Point<int> grilleCentre() { return { 640, 334 }; }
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
            case 0:  // Clean Glass: v0.9 pastel pink tolex (the confirmed TLM Signature
                     // render), cream panel, wheat-pink grille cloth, dark brown ink
                return { C (0xffe7b3c2), C (0xfff3e3c8), C (0xfffdf8ee), C (0xfff5dfc2), C (0xff33231a),
                         C (0xffdcae86), C (0xfff6ddae), C (0xffa87f52), C (0xff5a3a20), C (0xffa87c3e) };
            case 2:  // Crimson Gain: charcoal tolex, dark brushed panel, pastel-red piping
                return { C (0xff232326), C (0xffe0584c), C (0xff5c5c64), C (0xff1e1e22), C (0xffeee6d2),
                         C (0xff1c1515), C (0xffa03a30), C (0xff090606), C (0xffffe6d0), C (0xffe0584c) };
            case 1:
            default: // Warm Blend: pastel tan/brown tolex, warm cream-gold panel, tan grille
                return { C (0xffd9b98a), C (0xfff0deb4), C (0xfffbeecb), C (0xffe3b96e), C (0xff2e1c08),
                         C (0xffc49a5e), C (0xffe8c88a), C (0xff8a5c28), C (0xfff2ddab), C (0xffd9a95e) };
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
        // v0.15.1: NO setBufferedToImage. On macOS the cached-image path
        // washed the artwork draws out to a ~10% ghost (the pedal body
        // images, painted by unbuffered components, were fine - that was
        // the tell). The backdrop now paints directly like every other
        // component. Verified with a JUCE 8.0.4 harness: the PNG files,
        // the loader and both drawImage calls are all correct - only the
        // buffered macOS render lost the artwork's alpha.

        // v0.9: the only embedded artwork left is Sam's mascot sticker (drawn
        // on the amp's gold plate). It may come back invalid (missing data) -
        // the plate painter then just draws the script on its own.
        stickerImage = juce::ImageFileFormat::loadFrom (BinaryData::samsticker_png, (size_t) BinaryData::samsticker_pngSize);

        // v0.10: the three amp artworks (same geometry, one per voice). In
        // the repo they are source/IMG_4017.JPG (Clean), IMG_4018.JPG (Warm)
        // and IMG_4019.JPG (Crimson). Symbol names verified against JUCE
        // 8.0.4's own generator (juce_BinaryResourceFile /
        // makeBinaryDataIdentifierName): '.' -> '_', '-' dropped, case kept,
        // so IMG_4017.JPG -> BinaryData::IMG_4017_JPG. (Build #19 embedded
        // the images fine but loaded them via getNamedResource with the
        // ORIGINAL file name, which never matches - that lookup compares
        // against these mangled names, so the scene came up blank.)
        // v0.13: new amp artworks (small grille plate, sticker touching it)
        // and the three matching dual-mic cab artworks. File names in the
        // v0.14: the artworks are transparent PNGs now (the baked studio
        // background is keyed out, so head and cab sit directly on the
        // room - no BG boxes, one continuous stack). Repo file names are
        // amp-clean.png / amp-warm.png / amp-crimson.png / cab-clean.png /
        // cab-warm.png / cab-crimson.png; JUCE's symbol
        // rule ('-' dropped, '.' -> '_', case kept) gives the names below.
        // v0.16.2: ONE stack artwork per voice - the Fender-style head on
        // its matching cab in a single image, studio background keyed out
        // (transparent PNGs, so the stack sits directly in the room).
        // Repo file names are amp-stack-clean.png / amp-stack-warm.png /
        // amp-stack-crimson.png; JUCE's symbol rule ('-' dropped,
        // '.' -> '_', case kept) gives the names below. The AMP view
        // draws the whole stack; the CAB view draws the same image
        // smaller (the v0.13-v0.15 separate amp/cab artworks are retired).
        stackImages[0] = juce::ImageFileFormat::loadFrom (BinaryData::ampstackclean_png,   (size_t) BinaryData::ampstackclean_pngSize);
        stackImages[1] = juce::ImageFileFormat::loadFrom (BinaryData::ampstackwarm_png,    (size_t) BinaryData::ampstackwarm_pngSize);
        stackImages[2] = juce::ImageFileFormat::loadFrom (BinaryData::ampstackcrimson_png, (size_t) BinaryData::ampstackcrimson_pngSize);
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

    // v0.10: the editor is resizable; the backdrop always paints in the
    // 1280x880 design space and the editor sets this scale to match.
    void setUiScale (float newScale)
    {
        if (std::abs (newScale - uiScale) > 0.001f)
        {
            uiScale = newScale;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.addTransform (juce::AffineTransform::scale (uiScale));

        paintWindow (g);
        if (viewMode == 0)
        {
            paintAmpArtwork (g);
            paintUnitShadow (g, 640.0f, 472.0f, 980.0f, 22.0f, 0.16f);   // v0.16.2: contact shadow where the feet meet the cab
            paintPlateOnGrille (g, AmpLayout::grilleCentre(), 300, 64, 118);
            paintUnitShadow (g, 640.0f, 688.0f, 1080.0f, 26.0f, 0.20f);   // v0.16.2: soft shadow pooling under the stack
        }
        else if (viewMode == 4)
        {
            paintCabView (g);
        }
        // v0.11: no top bar background - the preset row floats directly on
        // the room background (Sam: "transparency, just text").
        // v0.16.2: no big gold title either - the approved Fender preview
        // carries the brand only on the head's grille plate.
        paintBarText (g);
        paintBottomShade (g);

        if (viewMode == 1)
        {
            paintPedalFloor (g);
        }
        else if (viewMode == 5)
        {
            paintFxsFloor (g);
        }
        else if (viewMode == 2)
        {
            paintAbout (g);
        }
        else if (viewMode == 3)
        {
            paintEq (g);
        }
        else if (viewMode == 0)
        {
            // v0.13: no chooser strip - the head names are transparent
            // text buttons floating on the floor (editor children).
            paintKnobLabels (g);
        }
    }

    // v0.13 EQ view state: which unit is shown + each unit's power, set by
    // the editor (the switch is editor-only; the powers are parameters).
    void setEqUnit (int unit, bool paraOnIn, bool pultOnIn)
    {
        if (unit != eqUnit || paraOnIn != eqParaOn || pultOnIn != eqPultOn)
        {
            eqUnit = unit; eqParaOn = paraOnIn; eqPultOn = pultOnIn;
            repaint();
        }
    }

    // v0.16.2: the amp itself is the rendered stack artwork for the
    // current voice - head, cab, jack and cable are all in the image;
    // only the knobs / power / lamp / bright are real controls, overlaid
    // by the editor on the blank silver strip.
    void paintAmpArtwork (juce::Graphics& g)
    {
        const auto& im = stackImages[juce::jlimit (0, 2, skinIndex)];
        if (im.isValid())
        {
            // v0.16.3: reset the fill colour first - on CoreGraphics a
            // drawImage picks up the alpha of the last setColour, and no
            // earlier painter may wash the artwork out (see paintCabView).
            g.setColour (juce::Colours::white);
            g.drawImage (im, L.ampScene.toFloat(), juce::RectanglePlacement::stretchToFit, false);
        }
    }

    // v0.16.2: the gold TLM Signature plate + Sam's sticker, drawn on the
    // new artwork's plain grille (the old artworks had the plate baked
    // in). The plate is centred on the grille; the sticker overlaps its
    // right edge, as on the old heads.
    void paintPlateOnGrille (juce::Graphics& g, juce::Point<int> centre, int plateW, int plateH, int stickerH)
    {
        const auto plate = juce::Rectangle<int> (plateW, plateH).withCentre (centre).toFloat();
        juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 6, { 0, 3 }).drawForRectangle (g, plate.toNearestInt());
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3d9a0), plate.getX(), plate.getY(),
                                                 juce::Colour (0xffc39a4a), plate.getX(), plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 6.0f);
        g.setColour (juce::Colour (0xff7d5a22));
        g.drawRoundedRectangle (plate.reduced (0.5f), 6.0f, 1.0f);
        for (auto pt : { plate.getTopLeft(), plate.getTopRight(), plate.getBottomLeft(), plate.getBottomRight() })
            rivet (g, pt.translated (pt.x < (float) centre.x ? 9.0f : -9.0f, pt.y < (float) centre.y ? 9.0f : -9.0f), 2.6f);

        g.setColour (juce::Colour (0xff5a3a20));
        g.setFont (F::makeScript (juce::jmin (34.0f, (float) plateH * 0.52f)));
        g.drawText ("TLM Signature", plate.withTrimmedRight ((float) stickerH * 0.35f), juce::Justification::centred, false);

        if (stickerImage.isValid())
        {
            const float sw = (float) stickerH * (float) stickerImage.getWidth() / (float) stickerImage.getHeight();
            const auto st = juce::Rectangle<float> (plate.getRight() - sw * 0.62f, (float) centre.y - (float) stickerH * 0.5f, sw, (float) stickerH);
            g.drawImageWithin (stickerImage, (int) st.getX(), (int) st.getY(), (int) st.getWidth(), (int) st.getHeight(),
                               juce::RectanglePlacement::centred, false);
        }
    }

    // v0.13 CAB view: the head stacked physically on its cab (feet on the
    // cab's top edge), dual mics baked into the artwork, control captions
    // for the editor's mic knobs / type boxes in the side columns.
    void paintCabView (juce::Graphics& g)
    {
        const int v = juce::jlimit (0, 2, skinIndex);
        // v0.16.2: the same stack artwork as the AMP view, drawn smaller;
        // its feet land at design y ~ 130 + 0.655 x 421 = 406 and the cab
        // runs to the rect's bottom (551), clear of the mic columns.
        // v0.16.3: the artwork is drawn FIRST, before any shadow fill.
        // On macOS (CoreGraphics) a drawImage inherits the alpha of the
        // most recent fill colour, so the old order - paintUnitShadow's
        // ~5%-alpha ellipses first - washed the stack out to a ghost
        // (the same trap as the v0.15 CAB ghost, via fills instead of
        // buffering; the AMP view was immune because it draws its image
        // before its shadows, and v0.13's CAB view did the same).
        const auto& im = stackImages[v];
        if (im.isValid())
        {
            g.setColour (juce::Colours::white);
            g.drawImage (im, AmpLayout::cabStackRect().toFloat(), juce::RectanglePlacement::stretchToFit, false);
        }
        paintUnitShadow (g, 640.0f, 560.0f, 900.0f, 24.0f, 0.22f);   // soft floor shadow under the stack
        paintUnitShadow (g, 640.0f, 408.0f, 620.0f, 14.0f, 0.16f);   // contact shadow where the head meets the cab
        paintPlateOnGrille (g, AmpLayout::cabGrilleCentre(), 202, 43, 80);

        const auto ink = juce::Colour (0xff43301d);
        g.setColour (ink);
        g.setFont (F::makeFont (13.0f, true, 0.22f));
        g.drawText ("MIC A", juce::Rectangle<int> (36, 246, 228, 20), juce::Justification::centred, false);
        g.drawText ("MIC B", juce::Rectangle<int> (1016, 246, 228, 20), juce::Justification::centred, false);

        static const char* caps[3] = { "POSITION", "DISTANCE", "MIC LEVEL" };
        g.setFont (F::makeFont (10.5f, true, 0.16f));
        for (int i = 0; i < 3; ++i)
        {
            for (bool b : { false, true })
            {
                const auto c = AmpLayout::micKnobCentre (b, i);
                g.drawText (caps[i], juce::Rectangle<int> (c.x - 70, c.y + 34, 140, 16), juce::Justification::centred, false);
            }
        }
        const auto rc = AmpLayout::roomKnobCentre();
        g.setFont (F::makeFont (13.0f, true, 0.22f));
        g.drawText ("ROOM SEND", juce::Rectangle<int> (rc.x - 90, rc.y - 62, 180, 20), juce::Justification::centred, false);
        g.setFont (F::makeFont (10.5f, true, 0.16f));
        g.drawText ("LEVEL", juce::Rectangle<int> (rc.x - 70, rc.y + 34, 140, 16), juce::Justification::centred, false);

        // v0.15: tick rings around the mic + room knobs (the knobs
        // themselves are the editor's "mic" sliders; the ring's gap
        // sits at the bottom, under the caption)
        g.setColour (juce::Colour (0xff463c30));
        auto drawTicks = [&g] (juce::Point<int> c)
        {
            for (int i = 0; i < 11; ++i)
            {
                const float a = juce::degreesToRadians (-135.0f + (float) i * 27.0f);
                const float sn = std::sin (a), cs = -std::cos (a);
                g.drawLine ((float) c.x + sn * 37.0f, (float) c.y + cs * 37.0f,
                            (float) c.x + sn * 43.0f, (float) c.y + cs * 43.0f, 2.0f);
            }
        };
        for (int i = 0; i < 3; ++i) { drawTicks (AmpLayout::micKnobCentre (false, i)); drawTicks (AmpLayout::micKnobCentre (true, i)); }
        drawTicks (AmpLayout::roomKnobCentre());

    }

    // v0.16.2: Fender-panel printing on the silver strip - each knob's
    // caption ABOVE it, a tick arc around it and the 0 / 10 numerals at
    // the arc's feet, all in the skin's ink (dark on the silver + brass
    // strips, cream on the Crimson gunmetal strip). Plus the BRIGHT
    // caption under its toggle.
    void paintKnobLabels (juce::Graphics& g)
    {
        static const char* names[8] = { "INPUT LVL", "GAIN", "BASS", "MID", "TREBLE", "PRESENCE", "OUTPUT", "AMP HEAD" };
        g.setColour (skin.ink);
        for (int i = 0; i < 8; ++i)
        {
            const auto c = AmpLayout::panelKnobCentre (i);
            g.setFont (F::makeFont (10.5f, true, 0.14f));
            g.drawText (names[i], juce::Rectangle<int> (c.x - 51, c.y - 48, 102, 14), juce::Justification::centred, false);

            for (int t = 0; t < 11; ++t)
            {
                const float a = juce::degreesToRadians (225.0f + (float) t * 27.0f);
                const float sn = std::sin (a), cs = -std::cos (a);
                const bool major = (t % 5 == 0);
                const float r0 = major ? 33.0f : 34.5f;
                g.drawLine ((float) c.x + sn * r0, (float) c.y + cs * r0,
                            (float) c.x + sn * 38.0f, (float) c.y + cs * 38.0f, major ? 1.8f : 1.2f);
            }

            g.setFont (F::makeFont (9.0f, true));
            const float na = juce::degreesToRadians (225.0f);
            const float sn0 = std::sin (na), cs0 = -std::cos (na);
            g.drawText ("0",  juce::Rectangle<int> ((int) ((float) c.x + sn0 * 45.0f) - 10, (int) ((float) c.y + cs0 * 45.0f) - 7, 20, 14), juce::Justification::centred, false);
            g.drawText ("10", juce::Rectangle<int> ((int) ((float) c.x - sn0 * 45.0f) - 10, (int) ((float) c.y + cs0 * 45.0f) - 7, 20, 14), juce::Justification::centred, false);
        }

        g.setFont (F::makeFont (8.5f, true, 0.10f));
        g.drawText ("BRIGHT", juce::Rectangle<int> (AmpLayout::brightCentre().x - 30, AmpLayout::brightCentre().y + 19, 60, 12), juce::Justification::centred, false);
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
        // v0.9: code-drawn pastel room in the confirmed design language - a
        // soft periwinkle blue-grey wall melting into a pale warm floor, with
        // a gentle pool of light behind the centre where the amp stands.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffaebadd), 0.0f, 0.0f,
                                                 juce::Colour (0xffdfe3f2), 0.0f, (float) AmpLayout::H * 0.62f, false));
        g.fillRect (0.0f, 0.0f, (float) AmpLayout::W, (float) AmpLayout::H);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2e9d8), 0.0f, (float) AmpLayout::H * 0.62f,
                                                 juce::Colour (0xffe3d3b8), 0.0f, (float) AmpLayout::H, false));
        g.fillRect (0.0f, (float) AmpLayout::H * 0.62f, (float) AmpLayout::W, (float) AmpLayout::H * 0.38f);

        const float cx = (float) AmpLayout::W * 0.5f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), cx, 330.0f,
                                                 juce::Colours::transparentWhite, cx + 520.0f, 330.0f, true));
        g.fillEllipse (cx - 520.0f, -40.0f, 1040.0f, 740.0f);
    }

    // v0.9: the gold script brand title, centred under the black top bar -
    // the view pills (editor children) sit directly beneath it.
    void paintTitle (juce::Graphics& g)
    {
        if (viewMode == 2)
            return;   // the About panel carries its own title

        const auto area = juce::Rectangle<int> (340, 74, 600, 46);
        g.setFont (F::makeScript (42.0f));
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.drawText ("TLM Signature", area.translated (1, 2), juce::Justification::centred, false);
        g.setColour (juce::Colour (0xffa87c1e));
        g.drawText ("TLM Signature", area, juce::Justification::centred, false);

        g.setColour (juce::Colour (0xffa87c1e).withAlpha (0.55f));
        g.fillRect (352.0f, 96.0f, 92.0f, 1.0f);
        g.fillRect (836.0f, 96.0f, 92.0f, 1.0f);
    }

    // Grounding for the scene: a soft contact shadow pooling under the head
    // box, so it reads as standing on the room's floor. (The mascot moved
    // onto the gold plate on the grille in v0.9 - see paintGoldPlate.)
    void paintScene (juce::Graphics& g)
    {
        const float cx = (float) L.head.getCentreX();
        const float top = (float) L.head.getBottom() - 2.0f;

        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.38f), cx, top + 4.0f,
                                                 juce::Colours::transparentBlack, cx + 360.0f, top + 4.0f, true));
        g.fillEllipse (cx - 360.0f, top - 6.0f, 720.0f, 26.0f);
    }

    // v0.9: the amp-head chooser strip under the head, in the same black/gold
    // language as the bars (replaces the walnut strip).
    void paintStrip (juce::Graphics& g)
    {
        const auto r = L.strip.toFloat();
        juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 10, { 0, 4 }).drawForRectangle (g, L.strip);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff26262c), 0.0f, r.getY(),
                                                 juce::Colour (0xff0c0c0f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (juce::Colour (0xffd9bc7c).withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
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
        // v0.11: no bar behind the text any more - plain dark ink straight
        // on the room background, so it stays readable on the pastel wall.
        g.setColour (juce::Colour (0xff43301d).withAlpha (0.92f));
        g.setFont (F::makeFont (9.5f, true, 0.18f));
        g.drawText ("PRESET", juce::Rectangle<int> (52, L.bar.getY() + 12, 60, 30), juce::Justification::centredLeft, false);

        // faint separators between the row's control groups
        g.setColour (juce::Colour (0xff43301d).withAlpha (0.28f));
        g.fillRect (584, L.bar.getY() + 10, 1, 34);
        g.fillRect (860, L.bar.getY() + 10, 1, 34);
    }

    void paintStripText (juce::Graphics& g)
    {
        // v0.9: plain font, soft gold on the black strip
        g.setColour (juce::Colour (0xffd9bc7c).withAlpha (0.95f));
        g.setFont (F::makeFont (9.5f, true, 0.18f));
        // clear of the strip's left rivet and of the first head button (x=214)
        g.drawText ("AMP HEAD", juce::Rectangle<int> (L.strip.getX() + 19, L.strip.getY() + 4, 74, 30), juce::Justification::centredLeft, false);
        divider (g, AmpLayout::lockButton().getX() - 12, L.strip.getY() + 4, 30);
    }

    // v0.11: black bottom bar on every view, taken full-bleed to the left,
    // right and bottom window edges (Sam) - TUNER and SETTINGS buttons
    // (editor children) sit at its left; the credit is drawn at its right.
    void paintBottomShade (juce::Graphics& g)
    {
        const auto r = L.bottomBar.toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff26262c), 0.0f, r.getY(),
                                                 juce::Colour (0xff0c0c0f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
        g.setColour (juce::Colour (0xffd9bc7c).withAlpha (0.65f));
        g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);

        g.setColour (juce::Colour (0xffd9bc7c));
        g.setFont (F::makeFont (11.0f, true, 0.28f));
        g.drawText ("DEVELOPED BY Thawng Ling",
                    juce::Rectangle<int> ((int) r.getRight() - 316, (int) r.getY(), 300, (int) r.getHeight()),
                    juce::Justification::centredRight, false);
    }

    // EQ view (v0.13): one brushed rack panel carrying two switchable
    // hardware-style units - the parametric (Mayer layout) and the Pultec-
    // style program EQ. The backdrop draws the panel, scales and captions;
    // the knobs and selectors are editor children on the AmpLayout centres.
    void paintEq (juce::Graphics& g)
    {
        const auto p = L.eqUnitPanel;

        juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 18, { 0, 8 }).drawForRectangle (g, p);
        if (eqUnit == 1)
        {
            // Pultec unit: deep blue-grey faceplate, vintage hardware feel
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff46586a), 0.0f, (float) p.getY(),
                                                     juce::Colour (0xff2c3a49), 0.0f, (float) p.getBottom(), false));
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff232328), 0.0f, (float) p.getY(),
                                                     juce::Colour (0xff101013), 0.0f, (float) p.getBottom(), false));
        }
        g.fillRoundedRectangle (p.toFloat(), 14.0f);
        g.setColour (juce::Colour (0xffd9bc7c).withAlpha (0.65f));
        g.drawRoundedRectangle (p.toFloat().reduced (0.5f), 14.0f, 1.0f);
        g.fillRect ((float) p.getX() + 14.0f, (float) p.getY() + 9.0f, (float) p.getWidth() - 28.0f, 1.0f);

        // corner screws
        for (auto pt : { juce::Point<float> ((float) p.getX() + 16.0f, (float) p.getY() + 16.0f),
                         juce::Point<float> ((float) p.getRight() - 16.0f, (float) p.getY() + 16.0f),
                         juce::Point<float> ((float) p.getX() + 16.0f, (float) p.getBottom() - 16.0f),
                         juce::Point<float> ((float) p.getRight() - 16.0f, (float) p.getBottom() - 16.0f) })
            rivet (g, pt, 4.5f);

        if (eqUnit == 0) paintEqPara (g, p);
        else             paintEqPultec (g, p);
    }

    // tick ring + a few printed values around an EQ knob
    static void knobScale (juce::Graphics& g, juce::Point<int> c, float r, const juce::StringArray& vals)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        for (int t = 0; t <= 10; ++t)
        {
            const float a = juce::degreesToRadians (225.0f) + (float) t / 10.0f * juce::degreesToRadians (270.0f);
            const float sn = std::sin (a), cs = -std::cos (a);
            g.fillRect (c.x + sn * r - 0.5f, c.y + cs * r - 0.5f, 1.2f, 1.2f);
        }
        g.setFont (TLMLookAndFeel::makeFont (9.5f, true));
        g.setColour (juce::Colour (0xfff5eeda).withAlpha (0.9f));
        const int n = vals.size();
        for (int i = 0; i < n; ++i)
        {
            const float a = juce::degreesToRadians (225.0f) + (float) i / (float) (n - 1) * juce::degreesToRadians (270.0f);
            const float sn = std::sin (a), cs = -std::cos (a);
            const float rr = r + 13.0f;
            g.drawText (vals[i], juce::Rectangle<int> ((int) (c.x + sn * rr) - 22, (int) (c.y + cs * rr) - 8, 44, 16),
                        juce::Justification::centred, false);
        }
    }

    void paintEqPara (juce::Graphics& g, juce::Rectangle<int> p)
    {
        g.setColour (juce::Colour (0xffd9bc7c));
        g.setFont (F::makeScript (30.0f));
        g.drawText ("TLM", juce::Rectangle<int> (p.getX() + 34, p.getY() + 20, 120, 40), juce::Justification::centredLeft, false);
        g.setFont (F::makeFont (11.0f, true, 0.30f));
        g.drawText ("EQUALIZER", juce::Rectangle<int> (p.getX() + 36, p.getY() + 58, 160, 16), juce::Justification::centredLeft, false);

        g.setColour (eqParaOn ? juce::Colour (0xff7ee787) : juce::Colour (0xff274d2d));
        g.fillEllipse ((float) p.getRight() - 52.0f, (float) p.getY() + 30.0f, 11.0f, 11.0f);

        static const char* bandNames[4] = { "LO", "LO MID", "HI MID", "HI" };
        static const juce::StringArray freqVals[4] = {
            { "20", "50", "100", "200" }, { "100", "300", "600", "1k" },
            { "500", "1.5k", "3k", "5k" }, { "2k", "6k", "12k", "20k" } };
        static const juce::StringArray gainVals = { "-12", "-6", "0", "+6", "+12" };

        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.setFont (F::makeFont (10.0f, true, 0.24f));
        g.drawText ("FREQUENCY", juce::Rectangle<int> (400 - 60, 252, 120, 14), juce::Justification::centred, false);

        for (int i = 0; i < 4; ++i)
        {
            knobScale (g, AmpLayout::paraFreqCentre (i), 44.0f, freqVals[i]);
            knobScale (g, AmpLayout::paraGainCentre (i), 44.0f, gainVals);
            g.setColour (juce::Colour (0xfff5eeda));
            g.setFont (F::makeFont (13.0f, true, 0.18f));
            const auto gc = AmpLayout::paraGainCentre (i);
            g.drawText (bandNames[i], juce::Rectangle<int> (gc.x - 70, gc.y + 62, 140, 18), juce::Justification::centred, false);
        }

        knobScale (g, AmpLayout::paraHpCentre(), 32.0f, { "10", "100", "1k" });
        knobScale (g, AmpLayout::paraLpCentre(), 32.0f, { "1k", "6k", "20k" });
        g.setColour (juce::Colour (0xfff5eeda));
        g.setFont (F::makeFont (11.0f, true, 0.16f));
        g.drawText ("HIGH PASS", juce::Rectangle<int> (AmpLayout::paraHpCentre().x - 60, AmpLayout::paraHpCentre().y + 48, 120, 16), juce::Justification::centred, false);
        g.drawText ("LOW PASS", juce::Rectangle<int> (AmpLayout::paraLpCentre().x - 60, AmpLayout::paraLpCentre().y + 48, 120, 16), juce::Justification::centred, false);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.setFont (F::makeFont (9.5f, false));
        g.drawText ("GAIN", juce::Rectangle<int> (400 - 60, 520 + 88, 120, 14), juce::Justification::centred, false);
    }

    void paintEqPultec (juce::Graphics& g, juce::Rectangle<int> p)
    {
        g.setColour (juce::Colour (0xfff3d9a0));
        g.setFont (F::makeScript (30.0f));
        g.drawText ("TLM", juce::Rectangle<int> (p.getX() + 34, p.getY() + 20, 120, 40), juce::Justification::centredLeft, false);
        g.setFont (F::makeFont (10.5f, true, 0.26f));
        g.drawText ("SIGNATURE PROGRAM EQUALIZER", juce::Rectangle<int> (p.getX() + 36, p.getY() + 58, 320, 16), juce::Justification::centredLeft, false);

        // red jewel pilot lamp (lit while the unit is on)
        const juce::Point<float> lampC ((float) p.getRight() - 46.0f, (float) p.getY() + 40.0f);
        if (eqPultOn)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff4030).withAlpha (0.5f), lampC.x, lampC.y,
                                                     juce::Colour (0x00ff4030), lampC.x + 26.0f, lampC.y, true));
            g.fillEllipse (lampC.x - 26.0f, lampC.y - 26.0f, 52.0f, 52.0f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3dc9e), lampC.x - 9.0f, lampC.y - 9.0f,
                                                 juce::Colour (0xff7d5a22), lampC.x + 9.0f, lampC.y + 9.0f, false));
        g.fillEllipse (lampC.x - 9.0f, lampC.y - 9.0f, 18.0f, 18.0f);
        g.setColour (eqPultOn ? juce::Colour (0xffff4a36) : juce::Colour (0xff571a12));
        g.fillEllipse (lampC.x - 6.5f, lampC.y - 6.5f, 13.0f, 13.0f);

        static const char* topCaps[4] = { "BOOST", "ATTEN", "BOOST", "ATTEN" };
        for (int i = 0; i < 4; ++i)
        {
            knobScale (g, AmpLayout::pultKnobCentre (i), 44.0f, { "0", "5", "10" });
            g.setColour (juce::Colour (0xfff5eeda));
            g.setFont (F::makeFont (12.5f, true, 0.18f));
            const auto c = AmpLayout::pultKnobCentre (i);
            g.drawText (topCaps[i], juce::Rectangle<int> (c.x - 60, c.y + 56, 120, 16), juce::Justification::centred, false);
        }

        knobScale (g, AmpLayout::pultBandwidthCentre(), 40.0f, { "SHARP", "BROAD" });
        g.setColour (juce::Colour (0xfff5eeda));
        g.setFont (F::makeFont (11.0f, true, 0.16f));
        g.drawText ("BANDWIDTH", juce::Rectangle<int> (AmpLayout::pultBandwidthCentre().x - 60, AmpLayout::pultBandwidthCentre().y + 52, 120, 16), juce::Justification::centred, false);
        g.drawText ("LOW FREQUENCY", juce::Rectangle<int> (AmpLayout::pultLowFreqBox().getX(), AmpLayout::pultLowFreqBox().getY() - 24, 150, 16), juce::Justification::centred, false);
        g.drawText ("CPS", juce::Rectangle<int> (AmpLayout::pultLowFreqBox().getX(), AmpLayout::pultLowFreqBox().getBottom() + 6, 150, 14), juce::Justification::centred, false);
        g.drawText ("HIGH FREQUENCY", juce::Rectangle<int> (AmpLayout::pultHighFreqBox().getX(), AmpLayout::pultHighFreqBox().getY() - 24, 150, 16), juce::Justification::centred, false);
        g.drawText ("KCS", juce::Rectangle<int> (AmpLayout::pultHighFreqBox().getX(), AmpLayout::pultHighFreqBox().getBottom() + 6, 150, 14), juce::Justification::centred, false);
        g.drawText ("ATTEN SEL", juce::Rectangle<int> (AmpLayout::pultAttenSelBox().getX(), AmpLayout::pultAttenSelBox().getY() - 24, 120, 16), juce::Justification::centred, false);
        g.drawText ("KCS", juce::Rectangle<int> (AmpLayout::pultAttenSelBox().getX(), AmpLayout::pultAttenSelBox().getBottom() + 6, 120, 14), juce::Justification::centred, false);
    }


    // SETTINGS view: a simple About panel - flat plain text on a dark panel.
    // The version text here is a literal that must stay in sync with the
    // CMake project VERSION.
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

        g.setColour (juce::Colour (0xffd9bc7c));
        g.setFont (F::makeScript (40.0f));
        g.drawText ("TLM Signature", juce::Rectangle<int> (p.getX(), p.getY() + 26, p.getWidth(), 52), juce::Justification::centred, false);

        g.setColour (cream.withAlpha (0.85f));
        g.setFont (F::makeFont (15.0f, true));
        g.drawText ("TLM AMP  -  Version 0.17.1", juce::Rectangle<int> (p.getX(), p.getY() + 92, p.getWidth(), 22), juce::Justification::centred, false);

        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.fillRect (cx - 90, p.getY() + 138, 180, 1);

        g.setColour (cream.withAlpha (0.92f));
        g.setFont (F::makeFont (14.0f, false));
        g.drawText ("Developed by Thawng Ling", juce::Rectangle<int> (p.getX(), p.getY() + 158, p.getWidth(), 22), juce::Justification::centred, false);
        g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9")) + " 2026 Thawng Ling Music",
                    juce::Rectangle<int> (p.getX(), p.getY() + 188, p.getWidth(), 22), juce::Justification::centred, false);

        g.setColour (cream.withAlpha (0.60f));
        g.setFont (F::makeFont (10.5f, false));
        g.drawText ("Built with JUCE " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " NAM engine: NeuralAmpModelerCore (MIT)",
                    juce::Rectangle<int> (p.getX() + 20, p.getY() + 232, p.getWidth() - 40, 18), juce::Justification::centred, false);

        // Sam's line, small, with a tiny hand-drawn Myanmar flag (drawn in
        // code so it looks right in every font setup): yellow / green /
        // red stripes with a white star.
        {
            const juce::String made = "This plugin is made in Myanmar";
            const auto madeFont = F::makeFont (11.0f, false);
            const int tw = madeFont.getStringWidth (made);
            const int fy = p.getY() + 262;
            g.setColour (cream.withAlpha (0.80f));
            g.setFont (madeFont);
            g.drawText (made, juce::Rectangle<int> (p.getX(), fy, p.getWidth(), 16), juce::Justification::centred, false);

            const float fx = (float) cx - (float) tw * 0.5f - 34.0f;
            const float fw = 26.0f, fh = 15.0f;
            g.setColour (juce::Colour (0xfffecb00)); g.fillRect (fx, (float) fy + 1.0f, fw, fh / 3.0f);
            g.setColour (juce::Colour (0xff34b233)); g.fillRect (fx, (float) fy + 1.0f + fh / 3.0f, fw, fh / 3.0f);
            g.setColour (juce::Colour (0xffea2839)); g.fillRect (fx, (float) fy + 1.0f + 2.0f * fh / 3.0f, fw, fh / 3.0f);
            juce::Path star;
            star.addStar (juce::Point<float> (fx + fw * 0.5f, (float) fy + 1.0f + fh * 0.5f), 5, fh * 0.20f, fh * 0.42f, -juce::MathConstants<float>::halfPi);
            g.setColour (juce::Colours::white);
            g.fillPath (star);
        }

        // Sam's mascot, small, standing at the panel's lower-right side
        if (stickerImage.isValid())
        {
            const auto st = juce::Rectangle<int> (p.getRight() - 96, p.getBottom() - 138, 69, 120);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.40f), (float) st.getCentreX(), (float) st.getBottom(),
                                                     juce::Colours::transparentBlack, (float) st.getCentreX() + 34.0f, (float) st.getBottom(), true));
            g.fillEllipse ((float) st.getX() + 3.0f, (float) st.getBottom() - 5.0f, (float) st.getWidth() - 6.0f, 9.0f);
            g.setColour (juce::Colours::white);   // v0.16.3: image draws must not inherit the shadow gradient's alpha (CoreGraphics)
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

        // v0.9: no more lettering across the cloth - the branding lives on
        // the gold plate at the grille's lower-right (Asato style).
        paintGoldPlate (g);
    }

    // The TLM Signature plate: a gold-tinted brushed plate screwed onto the
    // grille, the brand script engraved on it, and Sam's mascot sticker ON
    // the plate at its right side (transparent PNG, no white border).
    void paintGoldPlate (juce::Graphics& g)
    {
        const auto pl = L.goldPlate.toFloat();

        juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 6, { 0, 3 }).drawForRectangle (g, L.goldPlate);

        // brushed gold body: vertical sheen bands over a warm gold gradient
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3d98b), 0.0f, pl.getY(),
                                                 juce::Colour (0xffc9962e), 0.0f, pl.getBottom(), false));
        g.fillRoundedRectangle (pl, 8.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (pl, 8.0f);
            g.reduceClipRegion (clip);
            juce::Random rng (31);
            for (int y = L.goldPlate.getY(); y < L.goldPlate.getBottom(); ++y)
            {
                g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colour (0xff8a5c00)).withAlpha (rng.nextFloat() * 0.08f));
                g.drawHorizontalLine (y, pl.getX(), pl.getRight());
            }
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), 0.0f, pl.getY(),
                                                     juce::Colours::transparentWhite, 0.0f, pl.getCentreY(), false));
            g.fillRect (pl);
        }
        g.setColour (juce::Colour (0xff7a5210));
        g.drawRoundedRectangle (pl, 8.0f, 1.4f);
        g.setColour (juce::Colour (0xff8a5c10).withAlpha (0.8f));      // engraved inner border
        g.drawRoundedRectangle (pl.reduced (4.0f), 6.0f, 0.9f);

        // gold screws at the corners
        for (auto p : { juce::Point<float> (pl.getX() + 10.0f, pl.getY() + 10.0f), juce::Point<float> (pl.getRight() - 10.0f, pl.getY() + 10.0f),
                        juce::Point<float> (pl.getX() + 10.0f, pl.getBottom() - 10.0f), juce::Point<float> (pl.getRight() - 10.0f, pl.getBottom() - 10.0f) })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffedb5), p.x - 3.0f, p.y - 3.0f,
                                                     juce::Colour (0xff8a5c10), p.x + 3.5f, p.y + 3.5f, false));
            g.fillEllipse (p.x - 4.5f, p.y - 4.5f, 9.0f, 9.0f);
            g.setColour (juce::Colour (0xff5a3c08));
            g.drawLine (p.x - 2.8f, p.y + 0.8f, p.x + 2.8f, p.y - 0.8f, 1.1f);
        }

        // engraved script, left of the sticker
        const auto textArea = juce::Rectangle<int> (L.goldPlate.getX() + 12, L.goldPlate.getY() + 8,
                                                    L.goldPlate.getWidth() - 92, L.goldPlate.getHeight() - 16);
        g.setFont (F::makeScript (27.0f));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("TLM Signature", textArea.translated (0, 1), juce::Justification::centredLeft, false);
        g.setColour (juce::Colour (0xff4a2f08));
        g.drawText ("TLM Signature", textArea, juce::Justification::centredLeft, false);

        // Sam's mascot on the plate, as large as the plate allows
        if (stickerImage.isValid())
        {
            const int sh = L.goldPlate.getHeight() - 10;
            const int sw = (int) ((float) sh * (float) stickerImage.getWidth() / (float) stickerImage.getHeight());
            g.drawImageWithin (stickerImage,
                               L.goldPlate.getRight() - sw - 8, L.goldPlate.getY() + 5, sw, sh,
                               juce::RectanglePlacement::centred, false);
        }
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

    // v0.15: a soft contact shadow - five nested pools read as one
    // blurred ellipse (Sam asked for a LITTLE shadow back under the
    // head and cab after the baked residue was stripped from the 2x
    // artworks).
    static void paintUnitShadow (juce::Graphics& g, float cx, float cy, float w, float h, float alpha)
    {
        for (int i = 5; i >= 1; --i)
        {
            const float t = (float) i / 5.0f;
            g.setColour (juce::Colour (0xff191209).withAlpha (alpha * 0.22f));
            g.fillEllipse (cx - w * 0.5f * t, cy - h * 0.5f * t, w * t, h * t);
        }
    }

    // v0.15: NO pedalboard (Sam) - the pedals stand on the room floor.
    // The backdrop paints each pedal's soft floor shadow and the patch
    // cables linking the side jacks, behind the pedal components.
    void paintPedalFloor (juce::Graphics& g)
    {
        for (int i = 0; i < AmpLayout::numPedals; ++i)
            paintUnitShadow (g, (float) (AmpLayout::pedalX (i) + AmpLayout::pedalW / 2),
                             (float) (AmpLayout::pedalY + AmpLayout::pedalH + 6), 172.0f, 17.0f, 0.30f);
        paintPatchCables (g);
    }

    // v0.17.1 FXS view floor: title, chain caption, unit shadows and
    // patch cables between the three FXS units (same language as the
    // pedal floor; the units themselves are editor components).
    void paintFxsFloor (juce::Graphics& g)
    {
        g.setColour (juce::Colour (0xff43301d));
        g.setFont (TLMLookAndFeel::makeFont (40.0f, true, 0.10f));
        g.drawText ("FXS", juce::Rectangle<int> (0, 118, AmpLayout::W, 52),
                    juce::Justification::centred, false);
        g.setColour (juce::Colour (0xff6e5a3c));
        g.setFont (TLMLookAndFeel::makeFont (15.0f, true, 0.06f));
        g.drawText ("after EQ   -   ENV FILTER  >  OCTAVER  >  DOUBLER",
                    juce::Rectangle<int> (0, 178, AmpLayout::W, 24),
                    juce::Justification::centred, false);

        for (int i = 0; i < AmpLayout::numFxs; ++i)
            paintUnitShadow (g, (float) (AmpLayout::fxsX (i) + AmpLayout::fxsW / 2),
                             (float) (AmpLayout::fxsY + AmpLayout::fxsH + 6), 228.0f, 19.0f, 0.30f);

        const float jackY = (float) AmpLayout::fxsY + AmpLayout::fxsH * 0.30f;
        for (int i = 0; i < AmpLayout::numFxs - 1; ++i)
        {
            const float outX = (float) (AmpLayout::fxsX (i)     + AmpLayout::fxsW);
            const float inX  = (float) (AmpLayout::fxsX (i + 1));
            for (auto r : { juce::Rectangle<float> (outX - 2.0f,  jackY - 7.0f, 12.0f, 14.0f),
                            juce::Rectangle<float> (inX - 10.0f, jackY - 7.0f, 12.0f, 14.0f) })
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8c46e), r.getX(), r.getY(),
                                                         juce::Colour (0xff8c6a28), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (juce::Colour (0xff140e06).withAlpha (0.5f));
                g.drawRoundedRectangle (r, 3.0f, 0.8f);
            }
            juce::Path cable;
            cable.startNewSubPath (outX + 8.0f, jackY);
            cable.cubicTo (outX + 16.0f, jackY + 58.0f, inX - 16.0f, jackY + 58.0f, inX - 8.0f, jackY);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.strokePath (cable, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                          juce::AffineTransform::translation (1.5f, 2.5f));
            g.setColour (juce::Colour (0xff26242a));
            g.strokePath (cable, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.strokePath (cable, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                          juce::AffineTransform::translation (-1.0f, -1.2f));
        }
    }

    // Patch cables between the pedals' SIDE jacks (v0.15): gold plug
    // barrels protruding from the body edges, one dark cable sagging
    // between each pair. Drawn in the backdrop, behind the pedals, so
    // they can never cover a control or intercept a mouse event.
    void paintPatchCables (juce::Graphics& g)
    {
        const float jackY = (float) AmpLayout::pedalY + AmpLayout::pedalH * 0.30f;   // side jacks at 30% of the pedal height

        for (int i = 0; i < AmpLayout::numPedals - 1; ++i)
        {
            const float outX = (float) (AmpLayout::pedalX (i)     + AmpLayout::pedalJackOut);
            const float inX  = (float) (AmpLayout::pedalX (i + 1) + AmpLayout::pedalJackIn);

            for (auto r : { juce::Rectangle<float> (outX - 2.0f,  jackY - 7.0f, 12.0f, 14.0f),
                            juce::Rectangle<float> (inX - 10.0f,  jackY - 7.0f, 12.0f, 14.0f) })
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8c46e), r.getX(), r.getY(),
                                                         juce::Colour (0xff8c6a28), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (juce::Colour (0xff140e06).withAlpha (0.5f));
                g.drawRoundedRectangle (r, 3.0f, 0.8f);
            }

            juce::Path cable;
            cable.startNewSubPath (outX + 8.0f, jackY);
            cable.cubicTo (outX + 12.0f, jackY + 52.0f, inX - 12.0f, jackY + 52.0f, inX - 8.0f, jackY);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.strokePath (cable, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                          juce::AffineTransform::translation (1.5f, 2.5f));
            g.setColour (juce::Colour (0xff26242a));
            g.strokePath (cable, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.strokePath (cable, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                          juce::AffineTransform::translation (-1.0f, -1.2f));
        }
    }

    AmpLayout L;
    int skinIndex = 1;
    AmpSkin skin = AmpSkin::forVoice (1);

    // Embedded artwork + which view the scene shows
    // (0 amp, 1 pedals, 2 settings, 3 EQ)
    juce::Image stickerImage;
    juce::Image stackImages[3];   // v0.16.2: one rendered head-on-cab stack artwork per voice
    float uiScale = 1.0f;       // v0.10: editor resize scale (design space is 1280x880)
    int viewMode = 0;           // 0 amp, 1 pedals, 2 settings, 3 EQ, 4 cab, 5 FXS
    int eqUnit = 0;             // v0.13 EQ view: 0 = parametric, 1 = Pultec
    bool eqParaOn = false, eqPultOn = false;
};
