// Kazgrun-dur visual identity v3 ("bio-bronze", visibility first):
// palette with one meaning per colour, fonts, flat card plates, the gutter
// atmosphere (rays, roots, motes) and the knob / combo look-and-feel.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace kzui {

namespace col {
    const juce::Colour voidBg   { 0xff07080b };
    const juce::Colour plate    { 0xf715110b };   // card field, 97% opaque
    const juce::Colour cardEdge { 0xff4a3820 };
    const juce::Colour bronze   { 0xff8a6a3e };
    const juce::Colour border   { 0xff6b4f2a };
    const juce::Colour rim      { 0xffb8893f };
    const juce::Colour value    { 0xffe8be5e };   // values and active state
    const juce::Colour pointer  { 0xffffe7a8 };
    const juce::Colour ether    { 0xff8ff0e0 };   // modulation only
    const juce::Colour gold     { 0xffe0b354 };   // Gold core (FM)
    const juce::Colour lapis    { 0xff6f9bff };   // Lapis core (subtractive)
    const juce::Colour carnelian{ 0xffe0694a };   // Carnelian core (granular)
    const juce::Colour text     { 0xfff1e9d6 };
    const juce::Colour muted    { 0xffb5a78c };
    const juce::Colour graphBg  { 0xff0b0a08 };
    const juce::Colour graphEdge{ 0xff2e2416 };
    const juce::Colour track    { 0xff2e2416 };
    const juce::Colour field    { 0xff1d1710 };   // segmented / dropdown field
    inline juce::Colour core(int i) { return i == 0 ? gold : i == 1 ? lapis : carnelian; }
}

struct Fonts {
    juce::Typeface::Ptr display, body, mono;
    static Fonts& get() {
        static Fonts f;
        return f;
    }
    juce::Font title(float h) const { return juce::Font(juce::FontOptions(display).withHeight(h)).withExtraKerningFactor(0.14f); }
    juce::Font label(float h) const { return juce::Font(juce::FontOptions(body).withHeight(h)); }
    juce::Font value(float h) const { return juce::Font(juce::FontOptions(mono).withHeight(h)); }
private:
    Fonts() {
        display = juce::Typeface::createSystemTypefaceFor(BinaryData::CinzelSemiBold_ttf, BinaryData::CinzelSemiBold_ttfSize);
        body = juce::Typeface::createSystemTypefaceFor(BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize);
        mono = juce::Typeface::createSystemTypefaceFor(BinaryData::JetBrainsMonoMedium_ttf, BinaryData::JetBrainsMonoMedium_ttfSize);
    }
};

// Card outline: radii 18 / 4 / 18 / 4 (top-left, top-right, bottom-right, bottom-left).
inline juce::Path leafPath(juce::Rectangle<float> r, float big = 18.f, float small = 4.f) {
    juce::Path s;
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    s.startNewSubPath(x + big, y);
    s.lineTo(x + w - small, y);
    s.quadraticTo(x + w, y, x + w, y + small);
    s.lineTo(x + w, y + h - big);
    s.quadraticTo(x + w, y + h, x + w - big, y + h);
    s.lineTo(x + small, y + h);
    s.quadraticTo(x, y + h, x, y + h - small);
    s.lineTo(x, y + big);
    s.quadraticTo(x, y, x + big, y);
    s.closeSubPath();
    return s;
}

// Flat card field: no texture inside, a thin warm top line, bronze edge.
inline void drawCard(juce::Graphics& g, juce::Rectangle<float> r) {
    const auto p = leafPath(r);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillPath(leafPath(r.translated(0, 3.f)));
    g.setColour(col::plate);
    g.fillPath(p);
    g.setGradientFill(juce::ColourGradient(col::value.withAlpha(0.05f), r.getX(), r.getY(),
                                           col::value.withAlpha(0.f), r.getX(), r.getY() + 40.f, false));
    g.fillPath(p);
    g.setColour(col::cardEdge);
    g.strokePath(p, juce::PathStrokeType(1.f));
}

// Graph well: #0B0A08 with a #2E2416 border and a faint grid.
inline void drawGraphWell(juce::Graphics& g, juce::Rectangle<float> r, int gx = 4, int gy = 3) {
    g.setColour(col::graphBg); g.fillRoundedRectangle(r, 4.f);
    g.setColour(col::graphEdge.withAlpha(0.55f));
    for (int i = 1; i < gx; ++i) g.drawVerticalLine((int)(r.getX() + r.getWidth() * i / gx), r.getY() + 1, r.getBottom() - 1);
    for (int i = 1; i < gy; ++i) g.drawHorizontalLine((int)(r.getY() + r.getHeight() * i / gy), r.getX() + 1, r.getRight() - 1);
    g.setColour(col::graphEdge); g.drawRoundedRectangle(r.reduced(0.5f), 4.f, 1.f);
}

// 2 px line with a 12% fill below it.
inline void drawCurve(juce::Graphics& g, juce::Rectangle<float> r, const juce::Path& p, juce::Colour c, bool fill = true, float width = 2.f) {
    if (fill) {
        juce::Path f(p);
        const auto b = p.getBounds();
        f.lineTo(b.getRight(), r.getBottom() - 1); f.lineTo(b.getX(), r.getBottom() - 1); f.closeSubPath();
        g.setColour(c.withAlpha(0.12f)); g.fillPath(f);
    }
    g.setColour(c); g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// Atmosphere, drawn once: rays, roots and motes. Callers clip it to the gutters.
inline juce::Image makeBackground(int w, int h, bool motion) {
    juce::Image img(juce::Image::ARGB, w, h, true);
    juce::Graphics g(img);
    g.fillAll(col::voidBg);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1c140a), w * 0.5f, h * 0.3f,
                                           col::voidBg, w * 0.5f, h * 1.1f, true));
    g.fillAll();
    juce::Random rnd(1234);
    if (motion)
        for (int i = 0; i < 9; ++i) {
            juce::Path ray;
            const float cx = w * 0.5f + (rnd.nextFloat() - 0.5f) * 120.f;
            const float a = (rnd.nextFloat() - 0.5f) * 1.3f, spread = 0.03f + rnd.nextFloat() * 0.05f;
            const float len = h * 1.3f;
            ray.startNewSubPath(cx, -20.f);
            ray.lineTo(cx + std::sin(a - spread) * len, std::cos(a - spread) * len);
            ray.lineTo(cx + std::sin(a + spread) * len, std::cos(a + spread) * len);
            ray.closeSubPath();
            g.setGradientFill(juce::ColourGradient(col::gold.withAlpha(0.07f), cx, 0.f, col::gold.withAlpha(0.f), cx, h * 0.8f, false));
            g.fillPath(ray);
        }
    for (int i = 0; i < 70; ++i) {
        juce::Path v;
        float x = rnd.nextFloat() * w, y = rnd.nextFloat() * h;
        v.startNewSubPath(x, y);
        for (int s = 0; s < 4; ++s) {
            const float nx = x + (rnd.nextFloat() - 0.5f) * 220.f, ny = y + (rnd.nextFloat() - 0.3f) * 160.f;
            v.cubicTo(x + (rnd.nextFloat() - 0.5f) * 120.f, y + (rnd.nextFloat() - 0.5f) * 120.f,
                      nx + (rnd.nextFloat() - 0.5f) * 80.f, ny + (rnd.nextFloat() - 0.5f) * 80.f, nx, ny);
            x = nx; y = ny;
        }
        g.setColour(col::bronze.withAlpha(0.06f + rnd.nextFloat() * 0.08f));
        g.strokePath(v, juce::PathStrokeType(0.6f + rnd.nextFloat() * 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (motion)
        for (int i = 0; i < 160; ++i) {
            const float x = rnd.nextFloat() * w, y = rnd.nextFloat() * h, r = 0.6f + rnd.nextFloat() * 1.6f;
            g.setColour(col::gold.withAlpha(0.1f + rnd.nextFloat() * 0.3f));
            g.fillEllipse(x, y, r, r);
        }
    g.setColour(col::border.withAlpha(0.9f));
    g.drawRoundedRectangle(juce::Rectangle<float>(4.f, 4.f, w - 8.f, h - 8.f), 18.f, 1.2f);
    return img;
}

// Translucent glass orb in a bronze cage. light 0..1 drives the inner glow.
inline void drawGlassOrb(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour tint, float light, bool rim = true) {
    g.setGradientFill(juce::ColourGradient(tint.withAlpha(0.08f + 0.35f * light), c.x, c.y,
                                           tint.withAlpha(0.f), c.x + r * 1.8f, c.y, true));
    g.fillEllipse(c.x - r * 1.8f, c.y - r * 1.8f, r * 3.6f, r * 3.6f);
    g.setGradientFill(juce::ColourGradient(tint.withAlpha(0.12f + 0.38f * light), c.x, c.y + r * 0.2f,
                                           juce::Colour(0x10ffffff), c.x + r, c.y, true));
    g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    // rim light: glass edges catch more light than the middle
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentWhite, c.x, c.y,
                                           tint.brighter(0.6f).withAlpha(0.28f), c.x + r, c.y, true));
    g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    const float cr = r * (0.16f + 0.2f * light);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.5f + 0.45f * light), c.x, c.y,
                                           tint.withAlpha(0.f), c.x + cr * 2.2f, c.y, true));
    g.fillEllipse(c.x - cr * 2.2f, c.y - cr * 2.2f, cr * 4.4f, cr * 4.4f);
    g.setColour(col::bronze.withAlpha(0.45f));
    for (int i = 1; i <= 2; ++i) {
        const float k = 0.38f * i;
        g.drawEllipse(c.x - r * k, c.y - r, r * 2 * k, r * 2, 0.7f);
        g.drawEllipse(c.x - r, c.y - r * k, r * 2, r * 2 * k, 0.5f);
    }
    const float sp = juce::jmin(r * 0.14f, 7.f);
    g.setColour(juce::Colours::white.withAlpha(0.45f));
    g.fillEllipse(c.x - r * 0.55f, c.y - r * 0.6f, sp, sp);
    g.setColour(juce::Colours::white.withAlpha(0.1f));
    g.fillEllipse(c.x - r * 0.5f, c.y - r * 0.85f, r * 0.9f, r * 0.42f);
    if (rim) {
        juce::Path gear;
        const int teeth = juce::jmax(16, (int)(r * 0.9f));
        for (int i = 0; i <= teeth * 2; ++i) {
            const float a = juce::MathConstants<float>::twoPi * i / (teeth * 2);
            const float rr = r + ((i & 1) ? 2.f : 4.2f);
            const juce::Point<float> p(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr);
            if (i == 0) gear.startNewSubPath(p); else gear.lineTo(p);
        }
        gear.closeSubPath();
        g.setColour(col::bronze.withAlpha(0.85f));
        g.strokePath(gear, juce::PathStrokeType(1.f));
        g.setColour(col::value.withAlpha(0.35f));
        g.drawEllipse(c.x - r, c.y - r, r * 2, r * 2, 1.f);
    }
}

// Organic bronze claws holding an orb.
inline void drawClaws(juce::Graphics& g, juce::Point<float> c, float r) {
    g.setColour(col::bronze.withAlpha(0.85f));
    for (int s = -1; s <= 1; s += 2) {
        juce::Path p;
        p.startNewSubPath(c.x + s * r * 0.2f, c.y + r * 1.22f);
        p.cubicTo(c.x + s * r * 0.9f, c.y + r * 1.2f, c.x + s * r * 1.25f, c.y + r * 0.6f, c.x + s * r * 1.08f, c.y + r * 0.05f);
        p.cubicTo(c.x + s * r * 1.0f, c.y - r * 0.15f, c.x + s * r * 1.18f, c.y - r * 0.3f, c.x + s * r * 1.2f, c.y - r * 0.12f);
        g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// The v3 knob. r = body radius (20 on the main page, 16 in pop-ups).
// v = normalised value; bipolar fills from the centre.
inline void drawKnob(juce::Graphics& g, juce::Point<float> c, float r, float v, bool bipolar, bool hot, bool off) {
    const float a0 = -0.75f * juce::MathConstants<float>::pi, a1 = 0.75f * juce::MathConstants<float>::pi;
    const float ar = r + 5.f, aw = r >= 18.f ? 3.5f : 3.f;
    const float av = a0 + v * (a1 - a0);
    const float alpha = off ? 0.4f : 1.f;
    juce::Path track; track.addCentredArc(c.x, c.y, ar, ar, 0, a0, a1, true);
    g.setColour(col::track.withMultipliedAlpha(alpha));
    g.strokePath(track, juce::PathStrokeType(aw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float from = bipolar ? 0.f : a0;
    if (std::abs(av - from) > 0.01f) {
        juce::Path val; val.addCentredArc(c.x, c.y, ar, ar, 0, juce::jmin(from, av), juce::jmax(from, av), true);
        g.setColour(col::value.withMultipliedAlpha(alpha));
        g.strokePath(val, juce::PathStrokeType(aw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour(juce::Colours::black.withAlpha(0.6f * alpha));
    g.fillEllipse(c.x + 1.5f - (r + 1), c.y + 2.5f - (r + 1), (r + 1) * 2, (r + 1) * 2);
    {
        juce::Path dash; dash.addEllipse(c.x - r - 1.2f, c.y - r - 1.2f, (r + 1.2f) * 2, (r + 1.2f) * 2);
        juce::Path dashed; const float d[] = { 1.6f, 1.6f };
        juce::PathStrokeType(2.4f).createDashedStroke(dashed, dash, d, 2);
        g.setColour(col::border.withMultipliedAlpha(alpha)); g.fillPath(dashed);
    }
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff7a5a2c).withMultipliedAlpha(alpha), c.x - r * 0.35f, c.y - r * 0.45f,
                                           juce::Colour(0xff120c06), c.x + r * 0.5f, c.y + r * 0.8f, true));
    g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    g.setColour((hot ? col::value : col::rim).withMultipliedAlpha(alpha));
    g.drawEllipse(c.x - r, c.y - r, r * 2, r * 2, hot ? 1.8f : 1.2f);
    const juce::Point<float> p1(c.x + std::sin(av) * r * 0.2f, c.y - std::cos(av) * r * 0.2f);
    const juce::Point<float> p2(c.x + std::sin(av) * (r - 2), c.y - std::cos(av) * (r - 2));
    g.setColour(col::pointer.withMultipliedAlpha(alpha));
    g.drawLine(juce::Line<float>(p1, p2), r >= 18.f ? 2.6f : 2.2f);
}

class LookAndFeel : public juce::LookAndFeel_V4 {
public:
    LookAndFeel() {
        setColour(juce::ComboBox::backgroundColourId, col::field);
        setColour(juce::ComboBox::outlineColourId, col::border);
        setColour(juce::ComboBox::textColourId, col::text);
        setColour(juce::ComboBox::arrowColourId, col::value);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xf8120e08));
        setColour(juce::PopupMenu::textColourId, col::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, col::value.withAlpha(0.25f));
        setColour(juce::PopupMenu::highlightedTextColourId, col::text);
        setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xf0120e08));
        setColour(juce::TooltipWindow::textColourId, col::text);
        setColour(juce::TooltipWindow::outlineColourId, col::border);
        setColour(juce::TextEditor::backgroundColourId, col::field);
        setColour(juce::TextEditor::textColourId, col::text);
        setColour(juce::TextEditor::outlineColourId, col::border);
        setColour(juce::TextEditor::focusedOutlineColourId, col::value);
        setColour(juce::CaretComponent::caretColourId, col::value);
        // device selector (standalone Audio & MIDI pop-up)
        setColour(juce::Label::textColourId, col::text);
        setColour(juce::ListBox::backgroundColourId, col::graphBg);
        setColour(juce::ListBox::outlineColourId, col::border);
        setColour(juce::ListBox::textColourId, col::text);
        setColour(juce::ToggleButton::textColourId, col::text);
        setColour(juce::ToggleButton::tickColourId, col::value);
        setColour(juce::ToggleButton::tickDisabledColourId, col::border);
        setColour(juce::TextButton::buttonColourId, col::field);
        setColour(juce::TextButton::textColourOffId, col::text);
        setColour(juce::ScrollBar::thumbColourId, col::bronze);
    }
    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override {
        const auto r = juce::Rectangle<float>(0, 0, (float)w, (float)h).reduced(0.5f);
        g.setColour(col::field); g.fillRoundedRectangle(r, 6.f);
        g.setColour(box.isMouseOver(true) ? col::rim : col::border); g.drawRoundedRectangle(r, 6.f, 1.f);
        juce::Path a; const float cx = w - 14.f, cy = h * 0.5f;
        a.startNewSubPath(cx - 4, cy - 2); a.lineTo(cx, cy + 2); a.lineTo(cx + 4, cy - 2);
        g.setColour(col::value); g.strokePath(a, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void positionComboBoxText(juce::ComboBox& box, juce::Label& l) override { l.setBounds(4, 0, box.getWidth() - 26, box.getHeight()); l.setFont(getComboBoxFont(box)); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return Fonts::get().label(12.f); }
    juce::Font getPopupMenuFont() override { return Fonts::get().label(13.f); }
    juce::Rectangle<int> getTooltipBounds(const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override {
        const int w = (int)juce::GlyphArrangement::getStringWidth(Fonts::get().label(12.f), tip) + 20, h = 24;
        return juce::Rectangle<int>(pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 14,
                                    pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 8, w, h).constrainedWithin(parent);
    }
    void drawTooltip(juce::Graphics& g, const juce::String& text, int w, int h) override {
        g.setColour(juce::Colour(0xf0120e08)); g.fillRoundedRectangle(0, 0, (float)w, (float)h, 5.f);
        g.setColour(col::border); g.drawRoundedRectangle(0.5f, 0.5f, w - 1.f, h - 1.f, 5.f, 1.f);
        g.setColour(col::text); g.setFont(Fonts::get().label(12.f));
        g.drawText(text, 0, 0, w, h, juce::Justification::centred);
    }
};

} // namespace kzui
