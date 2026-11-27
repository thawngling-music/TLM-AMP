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

    static void drawAmpKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        // shadow on the faceplate
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - r + 2.0f, c.y - r + 4.0f, r * 2.0f, r * 2.0f);

        // black skirt
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a423a), c.x - r * 0.6f, c.y - r * 0.8f,
                                                 juce::Colour (0xff070605), c.x + r * 0.7f, c.y + r * 0.9f, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        // fluting
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        for (int i = 0; i < 30; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 30.0f;
            const float sn = std::sin (a), cs = -std::cos (a);
            g.drawLine (c.x + sn * r * 0.78f, c.y + cs * r * 0.78f, c.x + sn * r * 0.98f, c.y + cs * r * 0.98f, 1.3f);
        }
        g.setColour (juce::Colour (0xff6a6055));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);

        // gold cap
        const float cr = r * 0.62f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6e2a6), c.x - cr * 0.5f, c.y - cr * 0.7f,
                                                 juce::Colour (0xff8f6a2a), c.x + cr * 0.6f, c.y + cr * 0.8f, false));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
        g.setColour (juce::Colour (0xff3b2a10));
        g.drawEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, 1.2f);

        // pointer line (runs across skirt and cap)
        juce::Path p;
        p.addRoundedRectangle (-r * 0.055f, -r * 0.97f, r * 0.11f, r * 0.62f, r * 0.04f);
        g.setColour ((hot ? juce::Colours::white : cream).withAlpha (0.96f));
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    static void drawPedalKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hot)
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (c.x - r + 1.5f, c.y - r + 3.0f, r * 2.0f, r * 2.0f);

        // knurled chrome body
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f4f6), c.x - r * 0.6f, c.y - r * 0.8f,
                                                 juce::Colour (0xff7e7e88), c.x + r * 0.7f, c.y + r * 0.9f, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        g.setColour (juce::Colours::black.withAlpha (0.22f));
        for (int i = 0; i < 40; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 40.0f;
            const float sn = std::sin (a), cs = -std::cos (a);
            g.drawLine (c.x + sn * r * 0.86f, c.y + cs * r * 0.86f, c.x + sn * r * 0.99f, c.y + cs * r * 0.99f, 1.0f);
        }

        // black top cap
        const float cr = r * 0.66f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a40), c.x, c.y - cr, juce::Colour (0xff0d0d10), c.x, c.y + cr, false));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
        g.setColour (juce::Colour (0xff55555d));
        g.drawEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, 1.0f);

        juce::Path p;
        p.addRoundedRectangle (-r * 0.06f, -r * 0.88f, r * 0.12f, r * 0.58f, r * 0.05f);
        g.setColour ((hot ? juce::Colours::white : juce::Colour (0xfff0f0f2)).withAlpha (0.95f));
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    //==========================================================================
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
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
        g.setFont (makeFont (11.0f, true, 0.08f));
        g.setColour (b.findColour (juce::TextButton::textColourOffId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, down ? 1 : 0), juce::Justification::centred, false);
    }

    //==========================================================================
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
        g.setColour (vfdBlack);
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (box.hasKeyboardFocus (true) ? amber : gold.darker (0.4f));
        g.drawRoundedRectangle (b, 4.0f, 1.0f);

        juce::Path arrow;
        const float ax = (float) w - 20.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax, ay - 2.5f, ax + 9.0f, ay - 2.5f, ax + 4.5f, ay + 3.0f);
        g.setColour (amber);
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::bold));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 32, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
};
