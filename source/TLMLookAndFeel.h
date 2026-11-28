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

        if (s.getProperties()["knob"].toString() == "pedal")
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

    // Vintage "Plexi" style knob: black fluted skirt, stepped dome, brushed gold cap, inlaid pointer line.
    static void drawAmpKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;
        const auto ell = [&g] (juce::Point<float> p, float rad) { g.fillEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f); };
        const auto ring = [&g] (juce::Point<float> p, float rad, float w) { g.drawEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f, w); };

        drawContactShadow (g, c, r, 0.68f);

        // skirt (bakelite): lit sphere-ish gradient
        g.setGradientFill (ColourGradient (Colour (0xff6a6157), c.x - r * 0.55f, c.y - r * 0.7f,
                                           Colour (0xff050403), c.x + r * 0.8f, c.y + r * 0.95f, true));
        ell (c, r);
        drawKnurl (g, c, r * 0.80f, r * 0.985f, 36, 0.62f, 0.20f);

        // outer lip highlight / shadow
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawEllipse (c.x - r + 0.5f, c.y - r + 0.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        ring (c, r, 1.0f);

        // stepped dome
        const float r2 = r * 0.78f;
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        ell (c, r2 + 0.8f);
        g.setGradientFill (ColourGradient (Colour (0xff5c544a), c.x - r2 * 0.45f, c.y - r2 * 0.55f,
                                           Colour (0xff0b0a08), c.x + r2 * 0.7f, c.y + r2 * 0.85f, true));
        ell (c, r2);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        ring (c, r2 - 0.5f, 1.0f);

        // brushed gold cap
        const float cr = r * 0.54f;
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        ell (c, cr + 1.0f);
        g.setGradientFill (ColourGradient (Colour (0xfffbeab0), c.x - cr * 0.5f, c.y - cr * 0.65f,
                                           Colour (0xff7a5a22), c.x + cr * 0.7f, c.y + cr * 0.85f, true));
        ell (c, cr);
        for (int i = 1; i <= 7; ++i)                                       // concentric brushing
        {
            g.setColour ((i % 2 ? juce::Colours::black : juce::Colours::white).withAlpha (0.10f));
            ring (c, cr * (float) i / 7.6f, 0.8f);
        }
        g.setColour (Colour (0xff3b2a10));
        ring (c, cr, 1.1f);

        // specular glints
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r * 0.90f, r * 0.90f, 0.0f, juce::degreesToRadians (-105.0f), juce::degreesToRadians (-25.0f), true);
            g.setColour (juce::Colours::white.withAlpha (0.30f));
            g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            g.setGradientFill (ColourGradient (juce::Colours::white.withAlpha (0.55f), c.x - cr * 0.35f, c.y - cr * 0.45f,
                                               juce::Colours::transparentWhite, c.x - cr * 0.35f, c.y - cr * 0.45f + cr * 0.6f, true));
            g.fillEllipse (c.x - cr * 0.75f, c.y - cr * 0.85f, cr * 0.9f, cr * 0.6f);
        }

        // pointer: dark groove + cream inlay, running from the cap across the skirt
        juce::Path groove, inlay;
        groove.addRoundedRectangle (-r * 0.085f, -r * 0.985f, r * 0.17f, r * 0.70f, r * 0.05f);
        inlay.addRoundedRectangle (-r * 0.052f, -r * 0.955f, r * 0.104f, r * 0.64f, r * 0.04f);
        const auto tf = juce::AffineTransform::rotation (angle).translated (c.x, c.y);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillPath (groove, tf);
        g.setColour ((hot ? juce::Colours::white : Colour (0xfffff3d6)).withAlpha (0.97f));
        g.fillPath (inlay, tf);
    }

    // Black knurled stompbox knob on a thin chrome washer, with a white indicator
    // line - the classic metal-pedal control (v0.7 pedal restyle).
    static void drawPedalKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        using juce::Colour;
        using juce::ColourGradient;
        const auto ell = [&g] (juce::Point<float> p, float rad) { g.fillEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f); };

        drawContactShadow (g, c, r, 0.6f);

        // chrome washer under the knob
        g.setGradientFill (ColourGradient (Colour (0xfff7f7f9), c.x - r * 0.55f, c.y - r * 0.7f,
                                           Colour (0xff6c6c76), c.x + r * 0.8f, c.y + r * 0.95f, true));
        ell (c, r);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);

        // black knurled body
        const float kr = r * 0.86f;
        g.setGradientFill (ColourGradient (Colour (0xff54545e), c.x - kr * 0.5f, c.y - kr * 0.65f,
                                           Colour (0xff060607), c.x + kr * 0.7f, c.y + kr * 0.9f, true));
        ell (c, kr);
        drawKnurl (g, c, kr * 0.78f, kr * 0.985f, 44, 0.55f, 0.28f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

        // gently domed top face with a soft specular sheen
        const float tr = kr * 0.66f;
        g.setGradientFill (ColourGradient (Colour (0xff3d3d45), c.x - tr * 0.4f, c.y - tr * 0.55f,
                                           Colour (0xff0a0a0b), c.x + tr * 0.6f, c.y + tr * 0.8f, true));
        ell (c, tr);
        g.setGradientFill (ColourGradient (juce::Colours::white.withAlpha (0.38f), c.x - tr * 0.3f, c.y - tr * 0.42f,
                                           juce::Colours::transparentWhite, c.x - tr * 0.3f, c.y - tr * 0.42f + tr * 0.65f, true));
        g.fillEllipse (c.x - tr * 0.7f, c.y - tr * 0.85f, tr * 0.85f, tr * 0.6f);

        juce::Path line;
        line.addRoundedRectangle (-r * 0.05f, -kr * 0.96f, r * 0.10f, kr * 0.62f, r * 0.045f);
        g.setColour ((hot ? juce::Colours::white : Colour (0xfff4f4f6)).withAlpha (0.96f));
        g.fillPath (line, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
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
