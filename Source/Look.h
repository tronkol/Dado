#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

namespace dado
{
struct Skin
{
    juce::String name;
    juce::Colour bg, band, text, strong, body, mark, arc, fill, onFill, field, accent, hot, specIn, specOut, gr, curve;
};

inline juce::Colour hx (const char* s, float alpha = 1.0f) { return juce::Colour::fromString (juce::String ("ff") + s).withAlpha (alpha); }

inline const std::vector<Skin>& skins()
{
    static std::vector<Skin> s {
        { "MOON",  hx ("0b0b0c"), hx ("18181a"), hx ("e9e6df"), hx ("ffffff"), hx ("161618"), hx ("ffffff"), hx ("d8c8a6"), hx ("e9e6df"), hx ("0b0b0c"), hx ("ffffff", 0.07f), hx ("d8c8a6"), hx ("e07a5f"), hx ("55534f"), hx ("ffffff"), hx ("d8c8a6"), hx ("efe4cc") },
        { "SMOKE", hx ("2b2c30"), hx ("36383d"), hx ("c8c6c1"), hx ("f4f1ea"), hx ("1b1c1f"), hx ("f4f1ea"), hx ("d8c8a6"), hx ("d8c8a6"), hx ("1b1c1f"), hx ("1b1c1f", 0.6f), hx ("e6d3b0"), hx ("e07a5f"), hx ("63666d"), hx ("efece6"), hx ("d8c8a6"), hx ("efdcb8") },
        { "ABYSS", hx ("1d304b"), hx ("253c5c"), hx ("b5c8e2"), hx ("f2f7ff"), hx ("13223a"), hx ("f2f7ff"), hx ("8ed2ff"), hx ("8ed2ff"), hx ("13223a"), hx ("13223a", 0.6f), hx ("ffb68a"), hx ("ff6b7d"), hx ("5a7ca8"), hx ("e4eeff"), hx ("8ed2ff"), hx ("ffd6a6") },
        { "PAPER", hx ("ece6da"), hx ("ded6c6"), hx ("3a352e"), hx ("141210"), hx ("f7f3ea"), hx ("141210"), hx ("141210"), hx ("141210"), hx ("ece6da"), hx ("ffffff", 0.55f), hx ("c8553d"), hx ("d1342f"), hx ("b9b0a0"), hx ("141210"), hx ("2f6f9f"), hx ("c8553d") },
        { "RUST",  hx ("2a1f1a"), hx ("34261f"), hx ("d9c4b0"), hx ("f6ebe0"), hx ("1a1310"), hx ("f6ebe0"), hx ("d9824a"), hx ("d9824a"), hx ("1a1310"), hx ("1a1310", 0.6f), hx ("e8b04f"), hx ("e0503c"), hx ("6b4a3a"), hx ("f3e3d3"), hx ("d9824a"), hx ("f0b97a") } };
    return s;
}

constexpr float kSqN = 5.0f;

inline juce::Point<float> sqPoint (juce::Point<float> c, float rx, float ry, float t)
{
    const float co = std::cos (t), si = std::sin (t);
    const float x = (co < 0 ? -1.0f : 1.0f) * std::pow (std::abs (co), 2.0f / kSqN);
    const float y = (si < 0 ? -1.0f : 1.0f) * std::pow (std::abs (si), 2.0f / kSqN);
    return { c.x + x * rx, c.y + y * ry };
}

inline juce::Path squircle (juce::Rectangle<float> r)
{
    juce::Path p;
    const auto c = r.getCentre();
    const int N = 128;
    for (int i = 0; i < N; ++i)
    {
        const auto pt = sqPoint (c, r.getWidth() * 0.5f, r.getHeight() * 0.5f, 6.2831853f * (float) i / (float) N);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    p.closeSubPath();
    return p;
}

// point on a squircle of "radius" R at JUCE rotary angle a (0 = top, clockwise)
inline juce::Point<float> sqAngle (juce::Point<float> c, float R, float a)
{
    const float s = std::sin (a), co = std::cos (a);
    const float k = std::pow (std::pow (std::abs (s), kSqN) + std::pow (std::abs (co), kSqN), 1.0f / kSqN);
    const float r = R / juce::jmax (0.0001f, k);
    return { c.x + s * r, c.y - co * r };
}

inline juce::Path sqArc (juce::Point<float> c, float R, float a0, float a1)
{
    juce::Path p;
    if (a1 < a0) std::swap (a0, a1);
    const int N = juce::jmax (2, (int) ((a1 - a0) / 0.04f));
    for (int i = 0; i <= N; ++i)
    {
        const auto pt = sqAngle (c, R, a0 + (a1 - a0) * (float) i / (float) N);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    return p;
}

inline juce::Font uiFont (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h).withStyle (bold ? "Bold" : "Regular"));
}

class Look : public juce::LookAndFeel_V4
{
public:
    Skin sk = skins()[0];

    void setSkin (const Skin& s)
    {
        sk = s;
        setColour (juce::PopupMenu::backgroundColourId, sk.band);
        setColour (juce::PopupMenu::textColourId, sk.text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, sk.fill);
        setColour (juce::PopupMenu::highlightedTextColourId, sk.onFill);
        setColour (juce::PopupMenu::headerTextColourId, sk.strong);
        setColour (juce::ComboBox::textColourId, sk.strong);
        setColour (juce::ComboBox::backgroundColourId, sk.field);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::arrowColourId, sk.text);
        setColour (juce::TooltipWindow::backgroundColourId, sk.band);
        setColour (juce::TooltipWindow::textColourId, sk.strong);
        setColour (juce::TooltipWindow::outlineColourId, sk.text.withAlpha (0.3f));
        setColour (juce::TextButton::textColourOffId, sk.text);
        setColour (juce::TextButton::textColourOnId, sk.onFill);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const bool big = (bool) s.getProperties().getWithDefault ("big", false);
        const bool bip = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
        const float R = juce::jmin (w, h) * 0.5f - (big ? 3.0f : 2.0f);
        const float thick = big ? 4.0f : 2.5f;
        const float ang = a0 + pos * (a1 - a0);

        g.setColour (sk.text.withAlpha (0.22f));
        g.strokePath (sqArc (c, R, a0, a1), juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float from = bip ? (a0 + a1) * 0.5f : a0;
        if (std::abs (ang - from) > 0.01f)
        {
            g.setColour (s.isEnabled() ? sk.arc : sk.text.withAlpha (0.4f));
            g.strokePath (sqArc (c, R, from, ang), juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const float br = R - thick - (big ? 4.0f : 3.0f);
        g.setColour (sk.body);
        g.fillPath (squircle ({ c.x - br, c.y - br, br * 2, br * 2 }));
        g.setColour (sk.mark);
        const auto tip = sqAngle (c, br * 0.86f, ang);
        const auto inner = sqAngle (c, br * 0.25f, ang);
        g.drawLine ({ inner, tip }, big ? 2.6f : 2.0f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
        g.setColour (sk.field);
        g.fillRoundedRectangle (r, 4.0f);
        juce::Path a;
        const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
        a.startNewSubPath (ax - 4, ay - 2); a.lineTo (ax, ay + 2); a.lineTo (ax + 4, ay - 2);
        g.setColour (sk.text);
        g.strokePath (a, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (12.0f, true); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override
    {
        l.setBounds (6, 0, b.getWidth() - 22, b.getHeight());
        l.setFont (getComboBoxFont (b));
        l.setJustificationType (juce::Justification::centredLeft);
    }
    juce::Font getPopupMenuFont() override { return uiFont (13.0f); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool solo = (bool) b.getProperties().getWithDefault ("solo", false);
        if (b.getToggleState())
        {
            g.setColour (solo ? sk.accent : sk.fill);
            g.fillRoundedRectangle (r, 4.0f);
        }
        else
        {
            if (over || down) { g.setColour (sk.text.withAlpha (down ? 0.16f : 0.08f)); g.fillRoundedRectangle (r, 4.0f); }
            g.setColour (sk.text.withAlpha (0.35f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        }
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (uiFont (10.5f, true));
        g.setColour (b.getToggleState() ? sk.onFill : sk.strong);
        g.drawFittedText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, 1);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        g.fillAll (sk.band);
        g.setColour (sk.text.withAlpha (0.35f));
        g.drawRect (0, 0, w, h, 1);
        g.setColour (sk.strong);
        g.setFont (uiFont (12.0f));
        g.drawFittedText (text, juce::Rectangle<int> (0, 0, w, h).reduced (8, 4), juce::Justification::centredLeft, 4);
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        const int w = juce::jmin (320, 16 + (int) juce::GlyphArrangement::getStringWidth (uiFont (12.0f), text));
        const int lines = 1 + (int) (juce::GlyphArrangement::getStringWidth (uiFont (12.0f), text) / 300.0f);
        const int h = 10 + lines * 15;
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 16, w, h).constrainedWithin (parent);
    }
};
} // namespace dado
