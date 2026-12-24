#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Vintage look: black tolex, brushed gold faceplate, fluted black amp knobs, chrome pedal knobs,
// amber "VFD" displays and brass buttons.
class TLMLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static inline const juce::Colour ink      { 0xff2a1d0c };   // engraved lettering on the faceplate
    static inline const juce::Colour cream    { 0xfff2e3b8 };
    static inline const juce::Colour gold     { 0xffd9bc7c };
    static inline const juce::Colour amber    { 0xffffb347 };   // VFD glow
    static inline const juce::Colour vfdBlack { 0xff0b0906 };

    TLMLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, vfdBlack);
        setColour (juce::ComboBox::outlineColourId, gold.darker (0.4f));
        setColour (juce::ComboBox::textColourId, amber);
        setColour (juce::ComboBox::arrowColourId, amber);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff17120d));
        setColour (juce::PopupMenu::textColourId, amber.withAlpha (0.85f));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, amber.withAlpha (0.18f));
        setColour (juce::PopupMenu::highlightedTextColourId, amber);
        setColour (juce::TextButton::textColourOffId, ink);
        setColour (juce::TextButton::textColourOnId, ink);
        setColour (juce::Label::backgroundColourId, vfdBlack);
        setColour (juce::Label::textColourId, amber);
        setColour (juce::Label::outlineColourId, gold.darker (0.4f));
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1b1510));
        setColour (juce::AlertWindow::textColourId, cream);
        setColour (juce::AlertWindow::outlineColourId, gold.darker (0.3f));
        setColour (juce::TextEditor::backgroundColourId, vfdBlack);
        setColour (juce::TextEditor::textColourId, amber);
        setColour (juce::TextEditor::outlineColourId, gold.darker (0.4f));
        setColour (juce::TextEditor::focusedOutlineColourId, amber);
    }

    static juce::Font makeFont (float size, bool bold = false, float kerning = 0.0f)
    {
        juce::Font f (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
        return kerning > 0.0f ? f.withExtraKerningFactor (kerning) : f;
    }

    static juce::Font makeSerif (float size, bool italic = false, bool bold = false)
    {
        int style = juce::Font::plain;
        if (italic) style |= juce::Font::italic;
        if (bold)   style |= juce::Font::bold;
        return juce::Font (juce::FontOptions ("Georgia", size, style));
    }

    // First installed script-style face (macOS ships Snell Roundhand / Apple Chancery), else italic serif.
    static juce::Font makeScript (float size)
    {
        static const juce::String family = []
        {
            const auto all = juce::Font::findAllTypefaceNames();
            for (auto* candidate : { "Snell Roundhand", "Apple Chancery", "Brush Script MT", "Zapfino" })
                if (all.contains (candidate))
                    return juce::String (candidate);
            return juce::String();
        }();

        if (family.isEmpty())
            return makeSerif (size, true, true);

        return juce::Font (juce::FontOptions (family, size, juce::Font::bold));
    }

    //==========================================================================
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool hot = s.isMouseOverOrDragging();

        if (s.getProperties()["knob"].toString() == "clean")
            drawCleanKnob (g, c, r, angle, hot);
        else if (s.getProperties()["knob"].toString() == "fxsblack")
            drawFxsBlackKnob (g, (float) x, (float) y, (float) w, (float) h, angle, hot);
        else if (s.getProperties()["knob"].toString() == "teal")
            drawTealKnob (g, (float) x, (float) y, (float) w, (float) h, angle, hot);
        else if (s.getProperties()["knob"].toString() == "mic")
            drawMicKnob (g, c, r, angle, hot);
        else if (s.getProperties()["knob"].toString() == "pedal")
            drawPedalKnob (g, c, r, angle, hot);
        else
            drawAmpKnob (g, c, r, angle, hot);
    }

    // Light comes from the top-left; angles are radians clockwise from 12 o'clock (JUCE convention).
    static constexpr float lightAngle = -0.78539816f * 1.0f;

    // Fine ridges around a rim, lit from the top-left so they read as real knurling.
    static void drawKnurl (juce::Graphics& g, juce::Point<float> c, float r0, float r1, int count, float darkAlpha, float lightAlpha)
    {
        const float step = juce::MathConstants<float>::twoPi / (float) count;
        for (int i = 0; i < count; ++i)
        {
            const float a = (float) i * step;
            const float lit = 0.5f + 0.5f * std::cos (a - lightAngle);          // 1 = facing the light
            const float sn = std::sin (a), cs = -std::cos (a);
            const float sn2 = std::sin (a + step * 0.5f), cs2 = -std::cos (a + step * 0.5f);
            g.setColour (juce::Colours::black.withAlpha (darkAlpha * (1.15f - lit * 0.6f)));
            g.drawLine (c.x + sn * r0, c.y + cs * r0, c.x + sn * r1, c.y + cs * r1, 1.1f);
            g.setColour (juce::Colours::white.withAlpha (lightAlpha * lit));
            g.drawLine (c.x + sn2 * r0, c.y + cs2 * r0, c.x + sn2 * r1, c.y + cs2 * r1, 1.0f);
        }
    }

    static void drawContactShadow (juce::Graphics& g, juce::Point<float> c, float r, float strength)
    {
        juce::ColourGradient sh (juce::Colours::black.withAlpha (strength), c.x + r * 0.08f, c.y + r * 0.22f,
                                 juce::Colours::transparentBlack, c.x + r * 0.08f, c.y + r * 1.45f, true);
        sh.addColour (0.62, juce::Colours::black.withAlpha (strength * 0.55f));
        g.setGradientFill (sh);
        g.fillEllipse (c.x - r * 1.45f + r * 0.08f, c.y - r * 1.45f + r * 0.22f, r * 2.9f, r * 2.9f);
    }

    // v0.16.2: Fender-style cream knob for the silverface strip - an ivory
    // skirted knob with a dark printed pointer, matching the calm clean
    // look Sam approved. (The tick ring + 0/10 numerals are printed on the
    // panel by the backdrop, like a real Fender panel.) This replaces the
    // v0.15 black+gold Plexi knob, which read "high gain" next to the new
    // cream head.
    static void drawAmpKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;
        const auto ell = [&g] (juce::Point<float> p, float rad) { g.fillEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f); };

        drawContactShadow (g, c, r, 0.45f);

        // skirt: a warm grey-brown edge ring under the cream face
        g.setGradientFill (ColourGradient (Colour (0xff8a8074), c.x - r * 0.5f, c.y - r * 0.6f,
                                           Colour (0xff4c463e), c.x + r * 0.7f, c.y + r * 0.8f, true));
        ell (c, r);

        // cream face, lit from the top-left
        const float fr = r * 0.86f;
        g.setGradientFill (ColourGradient (Colour (0xfffefaf0), c.x - fr * 0.45f, c.y - fr * 0.55f,
                                           Colour (0xffd9d0bc), c.x + fr * 0.6f, c.y + fr * 0.75f, true));
        ell (c, fr);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillEllipse (c.x - fr * 0.55f, c.y - fr * 0.72f, fr * 0.7f, fr * 0.42f);

        // pointer: a dark printed line from the centre out to the rim
        const float ex = c.x + std::sin (angle) * fr * 0.92f;
        const float ey = c.y - std::cos (angle) * fr * 0.92f;
        g.setColour (Colour (0xff3a342c));
        g.drawLine (c.x, c.y, ex, ey, juce::jmax (2.0f, r * 0.13f));

        if (hot)
        {
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.2f);
        }
    }

    // v0.17.9 (Sam's reference): clean white/cream round knob, thin
    // gold rim, dark pointer line - medium, minimal, TLM identity.
    // Used on the corner INPUT/OUTPUT knobs and the GATE knob, each
    // with a value readout under it in the editor.
    static void drawCleanKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        drawContactShadow (g, c, r, 0.35f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffffff), c.x - r * 0.5f, c.y - r * 0.6f,
                                                 juce::Colour (0xffe9e0cc), c.x + r * 0.6f, c.y + r * 0.8f, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xffc9a24d));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, juce::jmax (1.2f, r * 0.07f));
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.fillEllipse (c.x - r * 0.55f, c.y - r * 0.72f, r * 0.72f, r * 0.42f);
        const float ex = c.x + std::sin (angle) * r * 0.78f;
        const float ey = c.y - std::cos (angle) * r * 0.78f;
        g.setColour (juce::Colour (0xff2e2a24));
        g.drawLine (c.x, c.y, ex, ey, juce::jmax (2.0f, r * 0.11f));
        g.fillEllipse (c.x - r * 0.09f, c.y - r * 0.09f, r * 0.18f, r * 0.18f);
        if (hot)
        {
            g.setColour (juce::Colour (0xffc9a24d).withAlpha (0.55f));
            g.drawEllipse (c.x - r * 1.12f, c.y - r * 1.12f, r * 2.24f, r * 2.24f, 1.4f);
        }
    }

    // v0.15 pedal knob: a knurled TEAL knob in the Mateus Asato pedal
    // language Sam chose - tick ring and shading stay fixed, only the
    // white pointer turns. Drawn in the slider's box (64 design px:
    // tick ring in the margin, the knob in the middle).
    static void drawTealKnob (juce::Graphics& g, float x, float y, float w, float h, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;
        const auto c = juce::Point<float> (x + w * 0.5f, y + h * 0.5f);
        const float box = juce::jmin (w, h);

        // tick ring on the enclosure (11 ticks, gap at the bottom)
        g.setColour (Colour (0xff60543f));
        for (int i = 0; i < 11; ++i)
        {
            const float a = juce::degreesToRadians (-135.0f + (float) i * 27.0f);
            const float sn = std::sin (a), cs = -std::cos (a);
            g.drawLine (c.x + sn * box * 0.415f, c.y + cs * box * 0.415f,
                        c.x + sn * box * 0.475f, c.y + cs * box * 0.475f, juce::jmax (1.0f, box * 0.022f));
        }

        // contact shadow
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillEllipse (c.x - box * 0.33f, c.y + box * 0.20f, box * 0.66f, box * 0.20f);

        // knurled rim + teal face
        const float kr = box * 0.355f;
        g.setGradientFill (ColourGradient (Colour (0xff5f9c8e), c.x - kr * 0.5f, c.y - kr * 0.6f,
                                           Colour (0xff1f4a42), c.x + kr * 0.6f, c.y + kr * 0.7f, true));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        drawKnurl (g, c, kr * 0.84f, kr * 0.99f, 40, 0.50f, 0.16f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillEllipse (c.x - kr * 0.52f, c.y - kr * 0.68f, kr * 0.62f, kr * 0.40f);

        // white pointer
        const float ex = c.x + std::sin (angle) * kr * 0.62f;
        const float ey = c.y - std::cos (angle) * kr * 0.62f;
        g.setColour ((hot ? juce::Colours::white : Colour (0xfff0f6f2)).withAlpha (0.97f));
        g.drawLine (c.x, c.y, ex, ey, juce::jmax (1.8f, box * 0.045f));
    }

    // v0.17.9 FXS pedals (Sam's colourful-pedal reference): black
    // knob, white tick ring + white pointer, on a coloured body.
    static void drawFxsBlackKnob (juce::Graphics& g, float x, float y, float w, float h, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;
        const auto c = juce::Point<float> (x + w * 0.5f, y + h * 0.5f);
        const float box = juce::jmin (w, h);
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        for (int i = 0; i < 11; ++i)
        {
            const float a = juce::degreesToRadians (-135.0f + (float) i * 27.0f);
            const float sn = std::sin (a), cs = -std::cos (a);
            g.drawLine (c.x + sn * box * 0.425f, c.y + cs * box * 0.425f,
                        c.x + sn * box * 0.485f, c.y + cs * box * 0.485f,
                        juce::jmax (1.2f, box * 0.026f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillEllipse (c.x - box * 0.34f, c.y + box * 0.20f, box * 0.68f, box * 0.20f);
        const float kr = box * 0.36f;
        g.setGradientFill (ColourGradient (Colour (0xff4a4a52), c.x - kr * 0.5f, c.y - kr * 0.6f,
                                           Colour (0xff0c0c0f), c.x + kr * 0.6f, c.y + kr * 0.7f, true));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        drawKnurl (g, c, kr * 0.84f, kr * 0.99f, 40, 0.55f, 0.20f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillEllipse (c.x - kr * 0.52f, c.y - kr * 0.68f, kr * 0.62f, kr * 0.40f);
        const float ex = c.x + std::sin (angle) * kr * 0.66f;
        const float ey = c.y - std::cos (angle) * kr * 0.66f;
        g.setColour (juce::Colours::white.withAlpha (hot ? 1.0f : 0.96f));
        g.drawLine (c.x, c.y, ex, ey, juce::jmax (2.0f, box * 0.05f));
    }

    // v0.15 CAB mic knob: a chunky black knurled studio knob (the tick
    // ring around it is painted by the backdrop, which owns the CAB
    // view's captions and rings).
    static void drawMicKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;
        drawContactShadow (g, c, r, 0.5f);
        const float kr = r * 0.94f;
        g.setGradientFill (ColourGradient (Colour (0xff585860), c.x - kr * 0.5f, c.y - kr * 0.6f,
                                           Colour (0xff101013), c.x + kr * 0.6f, c.y + kr * 0.75f, true));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        drawKnurl (g, c, kr * 0.85f, kr * 0.995f, 40, 0.55f, 0.18f);
        g.setColour (juce::Colours::white.withAlpha (0.13f));
        g.fillEllipse (c.x - kr * 0.50f, c.y - kr * 0.66f, kr * 0.58f, kr * 0.36f);
        const float ex = c.x + std::sin (angle) * kr * 0.60f;
        const float ey = c.y - std::cos (angle) * kr * 0.60f;
        g.setColour ((hot ? juce::Colours::white : Colour (0xfff5f5f8)).withAlpha (0.97f));
        g.drawLine (c.x, c.y, ex, ey, juce::jmax (1.8f, r * 0.11f));
    }

    static void drawPedalKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;

        // v0.14 (Sam's reference photo): a tall glossy black BARREL knob -
        // straight cylinder sides lit by two vertical specular streaks, a
        // flat top face, and the white indicator line on the top.
        drawContactShadow (g, c, r, 0.55f);

        const float kr = r * 0.92f;
        const auto body = juce::Rectangle<float> (c.x - kr, c.y - kr * 0.96f, kr * 2.0f, kr * 1.92f);

        // cylinder side: horizontal light bands make the roundness
        juce::ColourGradient side (Colour (0xff0a0a0c), body.getX(), 0.0f,
                                   Colour (0xff060607), body.getRight(), 0.0f, false);
        side.addColour (0.18, Colour (0xff26262b));
        side.addColour (0.30, Colour (0xff70707a));   // main specular streak
        side.addColour (0.40, Colour (0xff2b2b30));
        side.addColour (0.58, Colour (0xff17171a));
        side.addColour (0.70, Colour (0xff5a5a61));   // second, dimmer streak
        side.addColour (0.82, Colour (0xff1b1b1f));
        g.setGradientFill (side);
        g.fillRoundedRectangle (body, kr * 0.22f);

        // rounded base shading
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - kr, c.y + kr * 0.96f - kr * 0.30f, kr * 2.0f, kr * 0.30f);

        // faint knurl ticks along the base band
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int i = 0; i < 28; ++i)
        {
            const float x = body.getX() + (float) i / 27.0f * body.getWidth();
            g.fillRect (x, c.y + kr * 0.62f, 1.0f, kr * 0.30f);
        }

        // top face
        const float th = kr * 0.50f, tc = c.y - kr * 0.96f + th;
        g.setGradientFill (ColourGradient (Colour (0xff43444a), c.x - kr * 0.4f, tc - th,
                                           Colour (0xff121214), c.x + kr * 0.5f, tc + th, true));
        g.fillEllipse (c.x - kr, tc - th, kr * 2.0f, th * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.drawEllipse (c.x - kr, tc - th, kr * 2.0f, th * 2.0f, 1.0f);

        // white indicator line on the top face
        juce::Path ind;
        ind.startNewSubPath (c.x, tc);
        ind.lineTo (c.x + std::sin (angle) * kr * 0.82f, tc - std::cos (angle) * th * 0.82f);
        g.setColour ((hot ? juce::Colours::white : Colour (0xfff4f4f6)).withAlpha (0.97f));
        g.strokePath (ind, juce::PathStrokeType (juce::jmax (2.0f, r * 0.11f),
                                                 juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    //==========================================================================
    // v0.8: buttons carrying the integer property "flatBar" = 1 (set by the editor
    // on the top-bar buttons) draw as flat translucent pills over the background
    // photo - no metal gradient, no embossing. Everything else keeps the gold look.
    static bool isFlatBarButton (juce::Button& b)
    {
        return (int) b.getProperties().getWithDefault ("flatBar", juce::var (0)) == 1;
    }

    // v0.16.2: line icons for the view switcher (property "viewIcon":
    // 0 = pedal, 1 = amp, 2 = cab, 3 = eq, 4 = fxs since v0.17.1),
    // drawn centred in the button.
    static void drawViewIcon (juce::Graphics& g, int icon, juce::Rectangle<float> bounds, juce::Colour col)
    {
        const auto c = bounds.getCentre();
        g.setColour (col);
        if (icon == 0)   // pedal: a stompbox with two knobs + a footswitch
        {
            g.drawRoundedRectangle (c.x - 9.0f, c.y - 13.0f, 18.0f, 26.0f, 4.0f, 2.0f);
            g.drawEllipse (c.x - 6.5f, c.y - 10.5f, 4.5f, 4.5f, 1.6f);
            g.drawEllipse (c.x + 2.0f,  c.y - 10.5f, 4.5f, 4.5f, 1.6f);
            g.drawEllipse (c.x - 4.0f, c.y + 3.0f,  8.0f, 8.0f, 1.6f);
        }
        else if (icon == 1)   // amp: a head with a knob row + grille lines
        {
            g.drawRoundedRectangle (c.x - 14.0f, c.y - 11.0f, 28.0f, 22.0f, 3.0f, 2.0f);
            g.drawLine (c.x - 14.0f, c.y - 2.0f, c.x + 14.0f, c.y - 2.0f, 1.6f);
            for (float dx : { -8.0f, 0.0f, 8.0f })
                g.fillEllipse (c.x + dx - 2.0f, c.y - 8.5f, 4.0f, 4.0f);
            for (float gx = -10.0f; gx <= 10.0f; gx += 5.0f)
                g.drawLine (c.x + gx, c.y + 3.0f, c.x + gx, c.y + 8.0f, 1.2f);
        }
        else if (icon == 2)   // cab: a speaker box
        {
            g.drawRoundedRectangle (c.x - 12.0f, c.y - 13.0f, 24.0f, 26.0f, 3.0f, 2.0f);
            g.drawEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f, 1.8f);
            g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.4f);
        }
        else if (icon == 3)   // eq: three faders
        {
            for (int i = 0; i < 3; ++i)
            {
                const float fx = c.x + (float) (i - 1) * 9.0f;
                g.drawLine (fx, c.y - 12.0f, fx, c.y + 12.0f, 1.8f);
                const float hy = c.y + (i == 0 ? -4.0f : i == 1 ? 5.0f : -7.0f);
                g.fillRoundedRectangle (fx - 4.0f, hy - 3.0f, 8.0f, 6.0f, 2.0f);
            }
        }
        else   // fxs: a sparkle over a wave (v0.17.1)
        {
            juce::Path wave;
            wave.startNewSubPath (c.x - 13.0f, c.y + 8.0f);
            wave.cubicTo (c.x - 6.0f, c.y + 1.0f, c.x - 2.0f, c.y + 15.0f, c.x + 3.0f, c.y + 8.0f);
            wave.cubicTo (c.x + 7.0f, c.y + 3.0f, c.x + 10.0f, c.y + 12.0f, c.x + 13.0f, c.y + 8.0f);
            g.strokePath (wave, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            // four-point sparkle
            juce::Path star;
            const float sx = c.x - 6.0f, sy = c.y - 7.0f, r1 = 7.0f, r2 = 2.2f;
            star.startNewSubPath (sx, sy - r1);
            star.lineTo (sx + r2, sy - r2); star.lineTo (sx + r1, sy);
            star.lineTo (sx + r2, sy + r2); star.lineTo (sx, sy + r1);
            star.lineTo (sx - r2, sy + r2); star.lineTo (sx - r1, sy);
            star.lineTo (sx - r2, sy - r2); star.closeSubPath();
            g.fillPath (star);
            g.fillEllipse (c.x + 7.0f, c.y - 11.0f, 3.4f, 3.4f);
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        // v0.13: "plainText" buttons (the amp-head chooser) draw no pill at
        // all - just their text on the background (Sam: transparency).
        if ((int) b.getProperties().getWithDefault ("plainText", juce::var (0)) == 1)
            return;

        // v0.16.2: the view switcher under the amp stack - an outline pill
        // with a line icon; the selected view fills gold (Sam's preview).
        if ((int) b.getProperties().getWithDefault ("viewPill", juce::var (0)) == 1)
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            if (b.getToggleState())
            {
                g.setColour (juce::Colour (0xffa87c1e));
                g.fillRoundedRectangle (r, 10.0f);
            }
            else
            {
                g.setColour (juce::Colour (0xff43301d).withAlpha (0.55f));
                g.drawRoundedRectangle (r, 10.0f, 1.2f);
            }
            return;
        }

        auto r = b.getLocalBounds().toFloat().reduced (0.5f);

        // v0.17.13 (Sam): "plainButton" - simple dark grey pill, grey
        // border, no gold gradient (tuner card controls). Toggle on
        // is a lighter grey fill with a white border, nothing coloured.
        if ((int) b.getProperties().getWithDefault ("plainButton", juce::var (0)) == 1)
        {
            const bool on = b.getToggleState();
            g.setColour (juce::Colour (on ? 0xff4a4a52 : (down || highlighted ? 0xff33333a : 0xff26262b)));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (on ? juce::Colours::white : juce::Colour (0xff8a8a92));
            g.drawRoundedRectangle (r, 6.0f, on ? 1.4f : 1.0f);
            return;
        }

        if (isFlatBarButton (b))
        {
            const bool on = b.isEnabled();
            float fillAlpha = down ? 0.58f : (highlighted ? 0.50f : 0.38f);
            if (b.getToggleState()) fillAlpha = 0.62f;
            if (! on) fillAlpha *= 0.55f;

            g.setColour (juce::Colours::black.withAlpha (fillAlpha));
            g.fillRoundedRectangle (r, 8.0f);
            if (b.getToggleState())
            {
                // v0.9: the selected view pill gets a gold rim on the black fill
                g.setColour (juce::Colour (0xffd9bc7c).withAlpha (on ? 0.95f : 0.4f));
                g.drawRoundedRectangle (r, 8.0f, 1.6f);
                return;
            }
            g.setColour (juce::Colours::white.withAlpha (on ? 0.38f : 0.18f));
            g.drawRoundedRectangle (r, 8.0f, 1.0f);
            return;
        }
        const bool on = b.isEnabled();
        auto top = juce::Colour (0xffe6c883), bot = juce::Colour (0xff9a7430);
        if (b.getToggleState()) { top = juce::Colour (0xffffd98a); bot = juce::Colour (0xffe08e1c); }   // lit toggle buttons (TUNER, STEREO)
        if (! on)       { top = top.withMultipliedSaturation (0.3f).darker (0.4f); bot = bot.withMultipliedSaturation (0.3f).darker (0.4f); }
        if (down)       std::swap (top, bot);
        else if (highlighted) { top = top.brighter (0.15f); bot = bot.brighter (0.1f); }

        g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colour (0xff3b2a10));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return makeFont (11.0f, true, 0.08f); }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down) override
    {
        // v0.16.2: view-switcher buttons draw their line icon, not text
        if ((int) b.getProperties().getWithDefault ("viewIcon", juce::var (-1)) >= 0)
        {
            const int icon = (int) b.getProperties().getWithDefault ("viewIcon", juce::var (-1));
            drawViewIcon (g, icon, b.getLocalBounds().toFloat(),
                          b.getToggleState() ? juce::Colour (0xfffff8e8) : juce::Colour (0xff43301d));
            return;
        }

        if ((int) b.getProperties().getWithDefault ("plainButton", juce::var (0)) == 1)
        {
            g.setFont (makeFont (11.0f, true));
            g.setColour ((b.getToggleState() ? juce::Colours::white
                                              : juce::Colour (0xffd8d8dc))
                             .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
            g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, down ? 1 : 0),
                        juce::Justification::centred, false);
            return;
        }

        if (isFlatBarButton (b))   // plain simple font, one flat colour, no shadow/emboss
        {
            g.setFont (makeFont (11.0f, true));
            // v0.9: a toggled flat button (the selected view pill) uses its "on" colour (gold)
            const auto col = b.getToggleState() ? b.findColour (juce::TextButton::textColourOnId)
                                                : b.findColour (juce::TextButton::textColourOffId);
            g.setColour (col.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
            g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, down ? 1 : 0), juce::Justification::centred, false);
            return;
        }

        g.setFont (makeFont (11.0f, true, 0.08f));
        g.setColour (b.findColour (juce::TextButton::textColourOffId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, down ? 1 : 0), juce::Justification::centred, false);
    }

    //==========================================================================
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
        // v0.8: honour the box's own background colour (the editor gives the preset
        // box a translucent black so it floats over the background photo)
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (b, 6.0f, 1.0f);

        juce::Path arrow;
        const float ax = (float) w - 20.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax, ay - 2.5f, ax + 9.0f, ay - 2.5f, ax + 4.5f, ay + 3.0f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return makeFont (12.0f, true);   // v0.8: plain simple font (was monospace)
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 32, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
};
