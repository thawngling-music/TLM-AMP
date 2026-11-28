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

        if (s.getProperties()["knob"].toString() == "teal")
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

    // v0.15 (Sam asked Muse to pick the knob design): a vintage CREAM
    // BARREL knob, like the knobs on a real tweed amp - straight ivory
    // sides lit by vertical streaks, a dark base ring, a gently domed
    // top face and a brown pointer line. Only the pointer turns; the
    // light stays fixed, so it reads as a real object at any angle.
    static void drawAmpKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;

        // contact shadow on the panel
        g.setGradientFill (ColourGradient (juce::Colours::black.withAlpha (0.26f), c.x, c.y + r * 0.78f,
                                           juce::Colours::transparentBlack, c.x + r * 0.95f, c.y + r * 0.78f, true));
        g.fillEllipse (c.x - r * 0.95f, c.y + r * 0.52f, r * 1.90f, r * 0.52f);

        // barrel wall: vertical light streaks on ivory
        const auto wall = juce::Rectangle<float> (c.x - r * 0.92f, c.y - r * 0.62f, r * 1.84f, r * 1.58f);
        juce::ColourGradient wg (Colour (0xffc4b594), wall.getX(), 0.0f, Colour (0xffbcab8a), wall.getRight(), 0.0f, false);
        wg.addColour (0.30, Colour (0xfff0e4c4));
        wg.addColour (0.55, Colour (0xffd6c6a2));
        wg.addColour (0.74, Colour (0xffe2d2ae));
        g.setGradientFill (wg);
        g.fillRoundedRectangle (wall, r * 0.16f);

        // dark base ring
        g.setColour (Colour (0xff4a3822));
        g.fillRoundedRectangle (juce::Rectangle<float> (c.x - r * 0.92f, c.y + r * 0.74f, r * 1.84f, r * 0.23f), r * 0.08f);

        // top face: gently domed ivory disc
        const auto fc = juce::Point<float> (c.x, c.y - r * 0.34f);
        g.setGradientFill (ColourGradient (Colour (0xfff6eac2), fc.x - r * 0.35f, fc.y - r * 0.25f,
                                           Colour (0xffceb98c), fc.x + r * 0.55f, fc.y + r * 0.40f, true));
        g.fillEllipse (fc.x - r * 0.92f, fc.y - r * 0.57f, r * 1.84f, r * 1.14f);
        g.setColour (juce::Colours::white.withAlpha (hot ? 0.30f : 0.22f));
        g.fillEllipse (fc.x - r * 0.55f, fc.y - r * 0.42f, r * 0.52f, r * 0.26f);

        // brown pointer on the top face + centre dot
        const float ex = fc.x + std::sin (angle) * r * 0.66f;
        const float ey = fc.y - std::cos (angle) * r * 0.41f;
        g.setColour (Colour (0xff5c3e1e));
        g.drawLine (fc.x, fc.y, ex, ey, juce::jmax (1.6f, r * 0.10f));
        g.fillEllipse (fc.x - r * 0.07f, fc.y - r * 0.07f, r * 0.14f, r * 0.14f);
    }

    // Black knurled stompbox knob on a thin chrome washer, with a white indicator
    // line - the classic metal-pedal control (v0.7 pedal restyle).
    // v0.14: the pedal knob sprite - Sam's photo knob (knob.png).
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

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        // v0.13: "plainText" buttons (the amp-head chooser) draw no pill at
        // all - just their text on the background (Sam: transparency).
        if ((int) b.getProperties().getWithDefault ("plainText", juce::var (0)) == 1)
            return;

        auto r = b.getLocalBounds().toFloat().reduced (0.5f);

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
