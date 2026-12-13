// Preset family identity: one accent colour, one sigil and one embellishment
// motif per family. Colour here means "family" and is used only in the preset
// browser and the preset bar, never on controls.
#pragma once
#include "Sigils.h"

namespace kzui {

struct FamilyStyle { const char* name; juce::uint32 colour; const char* sigil; };

inline const FamilyStyle& familyStyle(const juce::String& family) {
    static const FamilyStyle styles[] = {
        { "Undertow",  0xff8a6cf0, "fam_undertow" },   // amethyst
        { "Spire",     0xfff2e6cc, "fam_spire" },      // ivory
        { "Filament",  0xffe9a556, "fam_filament" },   // amber
        { "Hollow",    0xffb08254, "fam_hollow" },     // walnut
        { "Sprite",    0xff62d28e, "fam_sprite" },     // jade
        { "Atelier",   0xffd08d6e, "fam_atelier" },    // rosewood
        { "Corona",    0xffc4ccd8, "fam_corona" },     // silver
        { "Signal",    0xffe8d488, "fam_signal" },     // pale brass
        { "Gold",      0xffe0b354, "gold" },           // core colours for the core families
        { "Lapis",     0xff6f9bff, "lapis" },
        { "Carnelian", 0xffe0694a, "carnelian" },
        { "Bloom",     0xffe891b2, "fam_bloom" },      // rose
        { "Mycel",     0xff97b45e, "fam_mycel" },      // moss
        { "Ether",     0xffc6b8ff, "fam_ether" },      // lavender
        { "Tide",      0xff5a92b4, "fam_tide" },       // deep sea
        { "Relic",     0xffa3927a, "fam_relic" },      // weathered stone
        { "Lattice",   0xffd2df5c, "fam_lattice" },    // chartreuse
        { "Pulse",     0xffe64c72, "fam_pulse" },      // crimson
    };
    for (auto& s : styles) if (family == s.name) return s;
    static const FamilyStyle none { "", 0xffb5a78c, "macro" };
    return none;
}

inline juce::Colour familyColour(const juce::String& family) { return juce::Colour(familyStyle(family).colour); }

// The embellishment drawn inside a preset tile or a family row. strength 0..1
// scales its opacity; every family is drawn at the same strength, each in its own form.
inline void drawFamilyMotif(juce::Graphics& g, const juce::String& family, juce::Rectangle<float> r, float strength) {
    const auto c = familyColour(family);
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    const float a = 0.16f + 0.3f * strength;
    juce::Random rnd((juce::int64)family.hashCode());
    auto stroke = [&](const juce::Path& p, float alpha, float width) { g.setColour(c.withAlpha(alpha)); g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
    auto wave = [&](float cy, float amp, float cycles, float phase) {
        juce::Path p;
        for (int i = 0; i <= 64; ++i) {
            const float t = i / 64.f;
            const float yy = cy + amp * std::sin(juce::MathConstants<float>::twoPi * (t * cycles + phase));
            if (i == 0) p.startNewSubPath(x + t * w, yy); else p.lineTo(x + t * w, yy);
        }
        return p;
    };
    if (family == "Undertow") {
        // deep floor glow and slow low waves: the bass family carries its weight at the bottom
        juce::ColourGradient gr(c.withAlpha(0.f), x, y + h * 0.45f, c.withAlpha(a * 1.1f), x, y + h, false);
        g.setGradientFill(gr); g.fillRect(r.withTrimmedTop(h * 0.45f));
        stroke(wave(y + h * 0.80f, h * 0.07f, 1.0f, 0.1f), a * 1.8f, 2.2f);
        stroke(wave(y + h * 0.90f, h * 0.05f, 1.5f, 0.4f), a * 1.2f, 1.4f);
        g.setColour(c.withAlpha(a * 2.2f)); g.fillRect(x, y + h - 3.f, w, 3.f);
    } else if (family == "Spire") {
        juce::Path p;
        for (int i = 0; i < 5; ++i) { const float px = x + w * (0.62f + i * 0.08f), top = y + h * (0.12f + std::abs(i - 2) * 0.12f); p.startNewSubPath(px, y + h); p.lineTo(px, top); }
        stroke(p, a * 1.4f, 1.4f);
        juce::Path tip; tip.addTriangle(x + w * 0.78f, y + h * 0.04f, x + w * 0.75f, y + h * 0.14f, x + w * 0.81f, y + h * 0.14f);
        g.setColour(c.withAlpha(a * 2.f)); g.fillPath(tip);
    } else if (family == "Filament") {
        for (int i = 0; i < 4; ++i) {
            const float sy = y + h * (0.62f + i * 0.09f);
            juce::Path p; p.startNewSubPath(x, sy); p.lineTo(x + w * (0.35f + i * 0.08f), sy - (i == 1 ? h * 0.08f : 0)); p.lineTo(x + w, sy);
            stroke(p, a * (i == 1 ? 1.9f : 1.f), i == 1 ? 1.4f : 0.9f);
        }
    } else if (family == "Hollow") {
        const auto ctr = juce::Point<float>(x + w * 0.85f, y + h * 0.85f);
        for (int i = 1; i <= 4; ++i) { juce::Path p; p.addCentredArc(ctr.x, ctr.y, h * 0.16f * i, h * 0.16f * i, 0, -juce::MathConstants<float>::halfPi, 0, true); stroke(p, a * (2.f - i * 0.35f), 1.3f); }
    } else if (family == "Sprite") {
        juce::Path p; float px = x + w * 0.05f, hh = h * 0.42f;
        p.startNewSubPath(px, y + h * 0.95f);
        for (int i = 0; i < 4; ++i) { const float span = w * (0.32f - i * 0.06f); p.quadraticTo(px + span * 0.5f, y + h * 0.95f - hh * 2.f, px + span, y + h * 0.95f); px += span; hh *= 0.6f; }
        stroke(p, a * 1.3f, 1.2f);
        g.setColour(c.withAlpha(a * 2.4f)); g.fillEllipse(px - 3.f, y + h * 0.95f - 6.f, 6.f, 6.f);
    } else if (family == "Atelier") {
        for (int k = 1; k <= 8; ++k) { const float bh = h * 0.42f / k; g.setColour(c.withAlpha(a * (1.6f - k * 0.1f))); g.fillRect(x + w * 0.62f + (k - 1) * w * 0.045f, y + h - bh - 2.f, w * 0.025f, bh); }
    } else if (family == "Corona") {
        const auto ctr = juce::Point<float>(x + w * 0.86f, y + h * 0.82f);
        juce::Path p;
        for (int i = 0; i < 14; ++i) { const float ang = juce::MathConstants<float>::pi * (1.f + i / 13.f * 0.5f); const float r0 = h * 0.16f, r1 = h * (0.34f + (i % 3) * 0.08f);
            p.startNewSubPath(ctr.x + std::cos(ang) * r0, ctr.y + std::sin(ang) * r0); p.lineTo(ctr.x + std::cos(ang) * r1, ctr.y + std::sin(ang) * r1); }
        stroke(p, a * 1.3f, 1.f);
        g.setColour(c.withAlpha(a * 1.8f)); g.drawEllipse(ctr.x - h * 0.12f, ctr.y - h * 0.12f, h * 0.24f, h * 0.24f, 1.4f);
    } else if (family == "Signal") {
        const auto ctr = juce::Point<float>(x + w * 0.84f, y + h * 0.78f);
        for (int i = 1; i <= 4; ++i) { juce::Path p; p.addCentredArc(ctr.x, ctr.y, h * 0.09f * i, h * 0.09f * i, 0, -1.1f, 1.1f, true); stroke(p, a * (1.9f - i * 0.3f), 1.2f); }
        g.setColour(c.withAlpha(a * 2.2f)); g.fillEllipse(ctr.x - 3.f, ctr.y - 3.f, 6.f, 6.f);
    } else if (family == "Gold") {
        // FM sidebands around a carrier
        for (int k = -5; k <= 5; ++k) { const float bh = h * 0.36f * std::exp(-0.28f * std::abs(k)); g.setColour(c.withAlpha(a * (k == 0 ? 2.2f : 1.2f)));
            g.fillRect(x + w * 0.5f + k * w * 0.07f - 1.2f, y + h - bh - 2.f, 2.4f, bh); }
    } else if (family == "Lapis") {
        juce::Path p; p.startNewSubPath(x, y + h * 0.7f); p.lineTo(x + w * 0.5f, y + h * 0.7f);
        p.cubicTo(x + w * 0.62f, y + h * 0.7f, x + w * 0.64f, y + h * 0.48f, x + w * 0.7f, y + h * 0.5f);
        p.cubicTo(x + w * 0.76f, y + h * 0.52f, x + w * 0.8f, y + h * 0.95f, x + w, y + h * 0.98f);
        stroke(p, a * 1.8f, 1.6f);
    } else if (family == "Carnelian") {
        for (int i = 0; i < 26; ++i) { const float px = x + w * (0.45f + 0.55f * rnd.nextFloat()), py = y + h * (0.55f + 0.42f * rnd.nextFloat()), s = 1.f + 2.2f * rnd.nextFloat();
            g.setColour(c.withAlpha(a * (0.8f + rnd.nextFloat()))); g.fillEllipse(px - s, py - s, s * 2, s * 2); }
    } else if (family == "Bloom") {
        const auto ctr = juce::Point<float>(x + w * 0.84f, y + h * 0.86f);
        for (int i = 0; i < 5; ++i) { juce::Path p; p.addEllipse(-h * 0.07f, -h * 0.26f, h * 0.14f, h * 0.26f);
            p.applyTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi * (0.1f + i * 0.2f)).translated(ctr)); stroke(p, a * 1.4f, 1.1f); }
    } else if (family == "Mycel") {
        juce::Path p;
        std::function<void(float, float, float, float, int)> branch = [&](float px, float py, float ang, float len, int depth) {
            const float ex = px + std::cos(ang) * len, ey = py + std::sin(ang) * len;
            p.startNewSubPath(px, py); p.lineTo(ex, ey);
            if (depth > 0) { branch(ex, ey, ang - 0.5f - rnd.nextFloat() * 0.3f, len * 0.68f, depth - 1); branch(ex, ey, ang + 0.4f + rnd.nextFloat() * 0.3f, len * 0.62f, depth - 1); }
        };
        branch(x + w * 0.95f, y + h, -2.2f, h * 0.24f, 4);
        stroke(p, a * 1.3f, 0.9f);
    } else if (family == "Ether") {
        juce::ColourGradient gr(c.withAlpha(a * 0.9f), x + w * 0.8f, y + h * 0.75f, c.withAlpha(0.f), x + w * 0.35f, y + h * 0.2f, true);
        g.setGradientFill(gr); g.fillRect(r);
        for (int i = 0; i < 7; ++i) { const float px = x + w * (0.4f + 0.58f * rnd.nextFloat()), py = y + h * (0.5f + 0.45f * rnd.nextFloat()), s = 0.8f + 1.4f * rnd.nextFloat();
            g.setColour(c.withAlpha(a * 2.4f)); g.fillEllipse(px - s, py - s, s * 2, s * 2); }
    } else if (family == "Tide") {
        for (int i = 0; i < 3; ++i) stroke(wave(y + h * (0.68f + i * 0.11f), h * 0.04f, 0.8f + i * 0.2f, i * 0.3f), a * (1.7f - i * 0.35f), 1.3f);
    } else if (family == "Relic") {
        juce::Path p; p.startNewSubPath(x + w * 0.72f, y + h * 0.45f); p.lineTo(x + w * 0.78f, y + h * 0.62f); p.lineTo(x + w * 0.7f, y + h * 0.75f); p.lineTo(x + w * 0.8f, y + h);
        p.startNewSubPath(x + w * 0.78f, y + h * 0.62f); p.lineTo(x + w * 0.92f, y + h * 0.68f);
        stroke(p, a * 1.8f, 1.2f);
        for (int i = 0; i < 9; ++i) { const float px = x + w * (0.5f + 0.48f * rnd.nextFloat()), py = y + h * (0.6f + 0.38f * rnd.nextFloat());
            g.setColour(c.withAlpha(a * 0.9f)); g.fillRect(px, py, 3.f, 1.f); }
    } else if (family == "Lattice") {
        // rule 30 from one cell
        const int cols = 15, rows = 6; const float cs = juce::jmin(w * 0.5f / cols, h * 0.45f / rows);
        uint32_t cells = 1u << 7;
        for (int rr = 0; rr < rows; ++rr) {
            for (int k = 0; k < cols; ++k) if ((cells >> k) & 1u) { g.setColour(c.withAlpha(a * 1.6f)); g.fillRect(x + w - (cols - k) * cs - 2.f, y + h - (rows - rr) * cs - 2.f, cs - 1.f, cs - 1.f); }
            uint32_t next = 0;
            for (int k = 0; k < cols; ++k) { const int l = k > 0 ? (cells >> (k - 1)) & 1u : 0, m = (cells >> k) & 1u, rt = k < cols - 1 ? (cells >> (k + 1)) & 1u : 0;
                if ((30 >> (l << 2 | m << 1 | rt)) & 1) next |= 1u << k; }
            cells = next;
        }
    } else if (family == "Pulse") {
        const float bw = w * 0.07f;
        for (int i = 0; i < 6; ++i) { const float bh = h * (i % 2 == 0 ? 0.3f : 0.18f); g.setColour(c.withAlpha(a * (i % 2 == 0 ? 1.9f : 1.1f)));
            g.fillRect(x + w * 0.5f + i * bw * 1.4f, y + h - bh - 2.f, bw, bh); }
    }
}

} // namespace kzui
