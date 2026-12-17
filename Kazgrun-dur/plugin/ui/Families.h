// Preset category identity: one accent colour (gold, green, brown or silver
// family) and one characteristic rule per category. The rule is drawn as the
// category's glyph (a small evolution from one cell) and, larger and faint, as
// the motif inside its preset tiles. Colour here means "category" and is used only
// in the preset browser and the preset bar, never on controls.
#pragma once
#include "Sigils.h"

namespace kzui {

struct FamilyStyle { const char* name; juce::uint32 colour; int rule; uint64_t seed; };

inline const FamilyStyle& familyStyle(const juce::String& family) {
    static const FamilyStyle styles[] = {
        { "Bass",       0xffa8743f, 50,  0 },    // umber: steady alternation, weight at the bottom
        { "Lead",       0xffd3d9df, 90,  0 },    // silver: the Sierpinski spire
        { "Pluck",      0xffead690, 18,  0 },    // pale gold: sparse points
        { "Keys",       0xffe0b354, 150, 0 },    // gold: symmetric chords of cells
        { "Acoustic",   0xffb7a75e, 54,  0 },    // olive: woven
        { "Bell",       0xffa9b4be, 105, 0 },    // pewter: nested rings
        { "Pad",        0xff88b27b, 250, 0 },    // moss: a slow solid bloom
        { "Atmosphere", 0xff7cc2a8, 22,  0 },    // verdigris: lace
        { "Texture",    0xffc9794a, 30,  0 },    // copper: chaos
        { "Sequence",   0xffa8d05c, 110, 0 },    // leaf green: complex structures
        { "User",       0xffefe6d0, 184, 0x5A3C9E1Bull },   // ivory: traffic
    };
    for (auto& s : styles) if (family == s.name) return s;
    static const FamilyStyle none { "", 0xffaaa891, 90, 0 };
    return none;
}

inline juce::Colour familyColour(const juce::String& family) { return juce::Colour(familyStyle(family).colour); }

// Rows of the category's rule from one cell (or its seed), `cols` wide.
inline std::vector<uint64_t> familyRows(const FamilyStyle& st, int cols, int rows) {
    std::vector<uint64_t> out;
    const uint64_t m = cols >= 64 ? ~0ull : ((1ull << cols) - 1ull);
    uint64_t row = st.seed ? (st.seed & m) : (1ull << (cols / 2));
    for (int y = 0; y < rows; ++y) { out.push_back(row); row = caStep(row, st.rule, cols); if (!row) row = 1ull << (cols / 2); }
    return out;
}

// The category glyph: its rule's first rows in a small square.
inline void drawFamilyGlyph(juce::Graphics& g, const juce::String& family, juce::Rectangle<float> r, juce::Colour c) {
    const auto& st = familyStyle(family);
    const int W = 9, H = 5;
    const auto rows = familyRows(st, W, H);
    const float cw = r.getWidth() / W, ch = r.getHeight() / H;
    g.setColour(c);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if ((rows[(size_t)y] >> x) & 1ull) g.fillRect(r.getX() + x * cw, r.getY() + y * ch, juce::jmax(1.f, cw - 0.6f), juce::jmax(1.f, ch - 0.6f));
}

// The embellishment inside a preset tile or a category row: the category's rule
// grown across the area, brighter near the top. strength 0..1 scales its opacity.
inline void drawFamilyMotif(juce::Graphics& g, const juce::String& family, juce::Rectangle<float> r, float strength) {
    const auto& st = familyStyle(family);
    const auto c = familyColour(family);
    const float cell = 5.f;
    const int cols = juce::jlimit(8, 63, (int)(r.getWidth() / cell));
    const int rows = (int)(r.getHeight() / cell) + 1;
    const auto rr = familyRows(st, cols, rows);
    const float x0 = r.getX() + (r.getWidth() - cols * cell) * 0.5f;
    const bool fromBottom = family == "Bass";   // the bass family carries its weight at the bottom
    for (int y = 0; y < rows; ++y) {
        const float fade = 1.f - 0.75f * (float)y / rows;
        g.setColour(c.withAlpha((0.07f + 0.16f * strength) * fade));
        const float yy = fromBottom ? r.getBottom() - (y + 1) * cell : r.getY() + y * cell;
        for (int x = 0; x < cols; ++x)
            if ((rr[(size_t)y] >> x) & 1ull) g.fillRect(x0 + x * cell, yy, cell - 1.f, cell - 1.f);
    }
}

} // namespace kzui
