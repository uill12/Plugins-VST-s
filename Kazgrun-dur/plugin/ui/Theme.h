// Kazgrun-dur visual identity v4 ("computational universe", after A New Kind of
// Science; visibility first):
// palette with one meaning per colour, fonts, flat card plates, the gutter
// atmosphere (rays, roots, motes) and the knob / combo look-and-feel.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace kzui {

namespace col {
    // "Computational universe": gold, green, brown and silver, after the plates of
    // A New Kind of Science. One meaning per colour still holds: gold = values and
    // active state, green = modulation, brown = structure, silver = edges and light.
    const juce::Colour voidBg   { 0xff090b08 };
    const juce::Colour plate    { 0xf7151710 };   // card field, 97% opaque
    const juce::Colour plateLo  { 0xf70e100a };   // bottom of the card gradient
    const juce::Colour cardEdge { 0xff4a3c26 };
    const juce::Colour bronze   { 0xff8c6a42 };   // brown structure
    const juce::Colour border   { 0xff5c4a2f };
    const juce::Colour rim      { 0xffc29a48 };
    const juce::Colour value    { 0xffe8c35e };   // values and active state
    const juce::Colour pointer  { 0xfffff0bc };
    const juce::Colour ether    { 0xff93d68a };   // modulation only (green)
    const juce::Colour silver   { 0xffc9d0d6 };
    const juce::Colour gold     { 0xffe0b354 };   // Gold core (FM)
    const juce::Colour lapis    { 0xffb9c6d2 };   // Lapis core (subtractive), silver
    const juce::Colour carnelian{ 0xffc8804c };   // Carnelian core (granular), copper brown
    const juce::Colour text     { 0xfff0ecdf };
    const juce::Colour muted    { 0xffa9ad98 };
    const juce::Colour title    { 0xffd4d9d2 };   // card and pop-up titles (silver)
    const juce::Colour graphBg  { 0xff080a07 };
    const juce::Colour graphEdge{ 0xff253222 };
    const juce::Colour track    { 0xff1f2a1c };
    const juce::Colour field    { 0xff191b12 };   // segmented / dropdown field
    inline juce::Colour core(int i) { return i == 0 ? gold : i == 1 ? lapis : carnelian; }
}

// One generation of an elementary automaton on a word of `width` cells (wrapping).
inline uint64_t caStep(uint64_t c, int rule, int width) {
    const uint64_t m = width >= 64 ? ~0ull : ((1ull << width) - 1ull);
    c &= m;
    const uint64_t L = ((c << 1) | (c >> (width - 1))) & m, R = ((c >> 1) | (c << (width - 1))) & m;
    uint64_t n = 0;
    for (int p = 0; p < 8; ++p) if (rule & (1 << p)) n |= ((p & 4) ? L : ~L) & ((p & 2) ? c : ~c) & ((p & 1) ? R : ~R);
    return n & m;
}

// A raised or sunken field (segments, toggles, steppers, dropdowns): a top-lit
// gradient with a fine inner highlight, so controls read as pressed metal.
inline void fillField(juce::Graphics& g, juce::Rectangle<float> r, float radius) {
    g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 1.5f), radius);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0d0f09), r.getX(), r.getY(), juce::Colour(0xff1f2217), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, radius);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawLine(r.getX() + radius, r.getY() + 1.f, r.getRight() - radius, r.getY() + 1.f, 1.f);
    g.setColour(col::silver.withAlpha(0.10f));
    g.drawLine(r.getX() + radius, r.getBottom() - 0.5f, r.getRight() - radius, r.getBottom() - 0.5f, 1.f);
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

// Card: a cast plate with depth. Soft layered shadow, a top-lit field, a
// silver bevel on the upper edge, a gold-to-brown rim, and a faint strip of
// rule 90 cells behind the header (the only ornament inside a card).
inline void drawCard(juce::Graphics& g, juce::Rectangle<float> r) {
    const auto p = leafPath(r);
    for (int i = 4; i >= 1; --i) {
        g.setColour(juce::Colours::black.withAlpha(0.10f));
        g.fillPath(leafPath(r.expanded(i * 1.5f).translated(0, 2.f + i * 1.5f)));
    }
    g.setGradientFill(juce::ColourGradient(col::plate.brighter(0.08f), r.getX(), r.getY(), col::plateLo, r.getX(), r.getBottom(), false));
    g.fillPath(p);
    {
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(p);
        // header light and a strip of nested cells (Sierpinski) fading to the right
        g.setGradientFill(juce::ColourGradient(col::value.withAlpha(0.06f), r.getX(), r.getY(), col::value.withAlpha(0.f), r.getX(), r.getY() + 46.f, false));
        g.fillRect(r.withHeight(46.f));
        const float cs = 4.f; const int W = 48;
        uint64_t row = 1ull << (W / 2);
        for (int y = 0; y < 10; ++y) {
            for (int x = 0; x < W; ++x)
                if ((row >> x) & 1ull) {
                    const float fx = r.getRight() - 210.f + x * cs;
                    g.setColour(col::value.withAlpha(0.035f * (1.f - y / 12.f)));
                    g.fillRect(fx, r.getY() + 4.f + y * cs, cs - 1.f, cs - 1.f);
                }
            row = caStep(row, 90, W);
        }
        // inner shadow at the bottom edge
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.f), r.getX(), r.getBottom() - 18.f, juce::Colours::black.withAlpha(0.25f), r.getX(), r.getBottom(), false));
        g.fillRect(r.withTop(r.getBottom() - 18.f));
    }
    g.setGradientFill(juce::ColourGradient(col::rim.withAlpha(0.9f), r.getX(), r.getY(), col::bronze.darker(0.5f), r.getRight(), r.getBottom(), false));
    g.strokePath(p, juce::PathStrokeType(1.4f));
    // silver bevel just inside the top edge
    juce::Path top;
    top.startNewSubPath(r.getX() + 20.f, r.getY() + 1.6f); top.lineTo(r.getRight() - 6.f, r.getY() + 1.6f);
    g.setColour(col::silver.withAlpha(0.22f)); g.strokePath(top, juce::PathStrokeType(1.f));
}

// Graph well: sunk into the plate, with graph paper (fine and major lines) as in
// the book's plates, an inner shadow from the top and a silver lip below.
inline void drawGraphWell(juce::Graphics& g, juce::Rectangle<float> r, int gx = 4, int gy = 3) {
    g.setColour(col::graphBg); g.fillRoundedRectangle(r, 4.f);
    {
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(r.toNearestInt());
        g.setColour(col::graphEdge.withAlpha(0.22f));
        for (float x = r.getX() + 6.f; x < r.getRight(); x += 6.f) g.drawVerticalLine((int)x, r.getY(), r.getBottom());
        for (float y = r.getY() + 6.f; y < r.getBottom(); y += 6.f) g.drawHorizontalLine((int)y, r.getX(), r.getRight());
        g.setColour(col::graphEdge.withAlpha(0.7f));
        for (int i = 1; i < gx; ++i) g.drawVerticalLine((int)(r.getX() + r.getWidth() * i / gx), r.getY() + 1, r.getBottom() - 1);
        for (int i = 1; i < gy; ++i) g.drawHorizontalLine((int)(r.getY() + r.getHeight() * i / gy), r.getX() + 1, r.getRight() - 1);
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.55f), r.getX(), r.getY(), juce::Colours::black.withAlpha(0.f), r.getX(), r.getY() + 10.f, false));
        g.fillRect(r.withHeight(10.f));
    }
    g.setColour(juce::Colours::black.withAlpha(0.7f)); g.drawRoundedRectangle(r.reduced(0.5f), 4.f, 1.f);
    g.setColour(col::silver.withAlpha(0.12f));
    g.drawLine(r.getX() + 4.f, r.getBottom() + 0.5f, r.getRight() - 4.f, r.getBottom() + 0.5f, 1.f);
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

// Atmosphere, drawn once: graph paper, a rule 30 cascade falling from the top
// centre, rule 90 nests in the lower corners and rule 110 structures along the
// right edge, all faint, over a green-black vignette. Callers clip it to the gutters.
inline juce::Image makeBackground(int w, int h, bool motion) {
    juce::Image img(juce::Image::ARGB, w, h, true);
    juce::Graphics g(img);
    g.fillAll(col::voidBg);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff142112), w * 0.5f, h * 0.35f, col::voidBg, w * 0.5f, h * 1.15f, true));
    g.fillAll();
    // graph paper
    g.setColour(col::ether.withAlpha(0.025f));
    for (int x = 0; x < w; x += 10) g.drawVerticalLine(x, 0.f, (float)h);
    for (int y = 0; y < h; y += 10) g.drawHorizontalLine(y, 0.f, (float)w);
    g.setColour(col::ether.withAlpha(0.045f));
    for (int x = 0; x < w; x += 50) g.drawVerticalLine(x, 0.f, (float)h);
    for (int y = 0; y < h; y += 50) g.drawHorizontalLine(y, 0.f, (float)h > 0 ? (float)w : 0.f);
    auto field = [&](int rule, int cols, float cell, float x0, float y0, int rows, uint64_t seed, juce::Colour c, float alpha, bool fade) {
        std::vector<uint64_t> words((size_t)((cols + 63) / 64), 0);
        // run on a wide word set by stepping 64-cell blocks with wrap: use a plain vector of bools for any width
        std::vector<uint8_t> row((size_t)cols, 0), nx((size_t)cols, 0);
        if (seed == 0) row[(size_t)cols / 2] = 1;
        else { juce::Random rr((juce::int64)seed); for (auto& v : row) v = rr.nextBool() ? 1 : 0; }
        for (int y = 0; y < rows; ++y) {
            const float a = fade ? alpha * (1.f - (float)y / rows) : alpha;
            g.setColour(c.withAlpha(a));
            for (int x = 0; x < cols; ++x) if (row[(size_t)x]) g.fillRect(x0 + x * cell, y0 + y * cell, cell - 1.f, cell - 1.f);
            for (int x = 0; x < cols; ++x) {
                const int l = row[(size_t)((x + cols - 1) % cols)], m = row[(size_t)x], r = row[(size_t)((x + 1) % cols)];
                nx[(size_t)x] = (uint8_t)((rule >> (l * 4 + m * 2 + r)) & 1);
            }
            row.swap(nx);
        }
    };
    const float cell = 6.f;
    field(30, (int)(w / cell), cell, 0.f, 0.f, (int)(h / cell), 0, col::value, motion ? 0.055f : 0.04f, true);
    field(90, 64, 5.f, 0.f, h - 64 * 5.f + 10.f, 64, 0, col::ether, 0.05f, false);
    field(90, 64, 5.f, w - 64 * 5.f, h - 64 * 5.f + 10.f, 64, 0, col::ether, 0.05f, false);
    field(110, 40, 5.f, w - 40 * 5.f, 0.f, 120, 7, col::silver, 0.035f, true);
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
        g.setColour(col::value.withMultipliedAlpha(alpha * 0.18f));
        g.strokePath(val, juce::PathStrokeType(aw + 4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(col::value.withMultipliedAlpha(alpha));
        g.strokePath(val, juce::PathStrokeType(aw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // body: soft shadow, bevelled metal ring (silver top-left to brown), domed cap
    for (int i = 3; i >= 1; --i) {
        g.setColour(juce::Colours::black.withAlpha(0.16f * alpha));
        const float e = r + 1.f + i * 1.2f;
        g.fillEllipse(c.x - e, c.y - e + 2.f + i, e * 2, e * 2);
    }
    g.setGradientFill(juce::ColourGradient(col::silver.withMultipliedAlpha(alpha), c.x - r, c.y - r, juce::Colour(0xff2a2013).withMultipliedAlpha(alpha), c.x + r, c.y + r, false));
    g.fillEllipse(c.x - r - 1.5f, c.y - r - 1.5f, (r + 1.5f) * 2, (r + 1.5f) * 2);
    const float ri = r - 2.2f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff6e5530).withMultipliedAlpha(alpha), c.x - ri * 0.4f, c.y - ri * 0.55f,
                                           juce::Colour(0xff0f0d08), c.x + ri * 0.55f, c.y + ri * 0.85f, true));
    g.fillEllipse(c.x - ri, c.y - ri, ri * 2, ri * 2);
    // knurled grip: fine ticks around the cap
    g.setColour(juce::Colours::black.withAlpha(0.35f * alpha));
    for (int i = 0; i < 28; ++i) {
        const float a = juce::MathConstants<float>::twoPi * i / 28.f;
        g.drawLine(c.x + std::sin(a) * (ri - 2.5f), c.y - std::cos(a) * (ri - 2.5f), c.x + std::sin(a) * ri, c.y - std::cos(a) * ri, 0.8f);
    }
    // specular highlight
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.22f * alpha), c.x - ri * 0.35f, c.y - ri * 0.6f,
                                           juce::Colours::white.withAlpha(0.f), c.x - ri * 0.35f, c.y + ri * 0.1f, false));
    g.fillEllipse(c.x - ri * 0.75f, c.y - ri * 0.9f, ri * 1.5f, ri * 0.95f);
    g.setColour((hot ? col::value : col::rim.withAlpha(0.7f)).withMultipliedAlpha(alpha));
    g.drawEllipse(c.x - r - 1.5f, c.y - r - 1.5f, (r + 1.5f) * 2, (r + 1.5f) * 2, hot ? 1.6f : 0.8f);
    const juce::Point<float> p1(c.x + std::sin(av) * r * 0.22f, c.y - std::cos(av) * r * 0.22f);
    const juce::Point<float> p2(c.x + std::sin(av) * (ri - 1.5f), c.y - std::cos(av) * (ri - 1.5f));
    g.setColour(juce::Colours::black.withAlpha(0.6f * alpha));
    g.drawLine(juce::Line<float>(p1.translated(0.8f, 1.2f), p2.translated(0.8f, 1.2f)), r >= 18.f ? 3.f : 2.6f);
    g.setColour(col::pointer.withMultipliedAlpha(alpha));
    g.drawLine(juce::Line<float>(p1, p2), r >= 18.f ? 2.6f : 2.2f);
    g.fillEllipse(p2.x - 1.8f, p2.y - 1.8f, 3.6f, 3.6f);
}

class LookAndFeel : public juce::LookAndFeel_V4 {
public:
    LookAndFeel() {
        setColour(juce::ComboBox::backgroundColourId, col::field);
        setColour(juce::ComboBox::outlineColourId, col::border);
        setColour(juce::ComboBox::textColourId, col::text);
        setColour(juce::ComboBox::arrowColourId, col::value);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xf8101209));
        setColour(juce::PopupMenu::textColourId, col::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, col::value.withAlpha(0.25f));
        setColour(juce::PopupMenu::highlightedTextColourId, col::text);
        setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xf0101209));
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
        fillField(g, r, 6.f);
        g.setColour(box.isMouseOver(true) ? col::rim : col::border); g.drawRoundedRectangle(r, 6.f, 1.f);
        juce::Path a; const float cx = w - 14.f, cy = h * 0.5f;
        a.startNewSubPath(cx - 4, cy - 2); a.lineTo(cx, cy + 2); a.lineTo(cx + 4, cy - 2);
        g.setColour(col::value); g.strokePath(a, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void positionComboBoxText(juce::ComboBox& box, juce::Label& l) override { l.setBounds(4, 0, box.getWidth() - 26, box.getHeight()); l.setFont(getComboBoxFont(box)); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return Fonts::get().label(12.f); }
    juce::Font getPopupMenuFont() override { return Fonts::get().label(13.f); }
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override {
        const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, 6.f);
        if (down) { g.setColour(col::value.withAlpha(0.2f)); g.fillRoundedRectangle(r, 6.f); }
        g.setColour(over ? col::value : col::rim.withAlpha(0.7f)); g.drawRoundedRectangle(r, 6.f, 1.f);
    }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return Fonts::get().label(12.5f); }
    juce::Rectangle<int> getTooltipBounds(const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override {
        const int w = (int)juce::GlyphArrangement::getStringWidth(Fonts::get().label(12.f), tip) + 20, h = 24;
        return juce::Rectangle<int>(pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 14,
                                    pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 8, w, h).constrainedWithin(parent);
    }
    void drawTooltip(juce::Graphics& g, const juce::String& text, int w, int h) override {
        g.setColour(juce::Colour(0xf0101209)); g.fillRoundedRectangle(0, 0, (float)w, (float)h, 5.f);
        g.setColour(col::border); g.drawRoundedRectangle(0.5f, 0.5f, w - 1.f, h - 1.f, 5.f, 1.f);
        g.setColour(col::text); g.setFont(Fonts::get().label(12.f));
        g.drawText(text, 0, 0, w, h, juce::Justification::centred);
    }
};

} // namespace kzui
