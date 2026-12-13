// Sigils of the v3 symbology on a 24 unit grid, drawn with a 1.5 px stroke
// (scaled with the icon), plus the generated preset sigil.
#pragma once
#include "Theme.h"

namespace kzui {

struct SigilShape {
    juce::Path stroke;   // main 1.5 stroke
    juce::Path thin;     // 0.8 stroke at 60%
    juce::Path fill;     // solid dots
    juce::Path fillDim;  // solid at 60%
    juce::String tag;    // small digit in the corner
};

inline SigilShape makeSigil(const juce::String& n) {
    SigilShape s;
    auto d = [](const char* svg) { return juce::Drawable::parseSVGPath(svg); };
    auto circle = [](juce::Path& p, float x, float y, float r) { p.addEllipse(x - r, y - r, r * 2, r * 2); };
    auto cells = [&](std::initializer_list<std::pair<float, float>> pts) {
        for (auto [x, y] : pts) {   // wedge cells, 4 units
            s.fill.addTriangle(x, y, x + 4, y, x + 2, y + 4);
        }
    };
    if (n == "gold") {
        circle(s.fill, 12, 12, 2.6f);
        juce::Path e; e.addEllipse(2, 8, 20, 8);
        s.stroke.addPath(e, juce::AffineTransform::rotation(0.5236f, 12, 12));
        s.stroke.addPath(e, juce::AffineTransform::rotation(-0.5236f, 12, 12));
    } else if (n == "lapis") {
        circle(s.stroke, 12, 12, 10); s.stroke.addPath(d("M3 9 H10 C13.5 9 14 17 21 17"));
    } else if (n == "carnelian") {
        circle(s.stroke, 12, 12, 10);
        for (auto [x, y] : { std::pair<float, float> { 8, 8 }, { 13, 6.5f }, { 16, 11 }, { 10, 12.5f }, { 14, 16 }, { 7.5f, 16 }, { 18, 15 } }) circle(s.fill, x, y, 1.3f);
    } else if (n == "merged") {
        circle(s.stroke, 12, 12.5f, 5.5f); s.thin.addPath(d("M12 3.5 L4.6 16.3 L19.4 16.3 Z"));
        circle(s.fill, 12, 3.5f, 2.4f); circle(s.fill, 4.6f, 16.3f, 2.4f); circle(s.fill, 19.4f, 16.3f, 2.4f);
    } else if (n == "feed") {
        circle(s.stroke, 16.5f, 12, 5.5f); s.stroke.addPath(d("M2 12 H12 M8.5 8.5 L12 12 L8.5 15.5"));
    } else if (n == "mod") {
        s.thin.addPath(d("M2 12 H22")); s.stroke.addPath(d("M2 12 C5 3 8 3 10 12 C12 21 15 21 17 12 C18.5 6 20.5 6 22 9"));
    } else if (n == "ring") {
        circle(s.stroke, 9, 12, 6); circle(s.stroke, 15, 12, 6);
    } else if (n == "filter") {
        s.stroke = d("M2 9 H12 C15 9 15.5 5 17 5 C18.5 5 19 14 22 20");
    } else if (n == "envelope" || n == "env1" || n == "env2") {
        s.stroke = d("M2 20 L6.5 4 L11 12 H17 L22 20");
        if (n != "envelope") s.tag = n.getLastCharacters(1);
    } else if (n == "amp") {
        s.stroke = d("M2 20 L5 4 L9 9 H18 L22 20"); s.thin = d("M2 22 H22");
    } else if (n == "lfo" || n == "lfo1") {
        s.stroke = d("M2 12 C5 2 9 2 12 12 C15 22 19 22 22 12");
    } else if (n == "lfo2") {
        s.stroke = d("M2 18 L7 6 L12 18 L17 6 L22 18");
    } else if (n == "lfo3") {
        s.stroke = d("M2 16 H6 V8 H11 V18 H15 V5 H19 V13 H22");
    } else if (n == "wolfram") {
        cells({ { 10, 2 }, { 6, 8 }, { 14, 8 }, { 2, 14 }, { 10, 14 }, { 18, 14 }, { 6, 20 }, { 18, 20 } });
    } else if (n == "wolf1") {
        cells({ { 2, 10 }, { 10, 10 }, { 14, 10 }, { 6, 4 }, { 14, 4 } }); s.tag = "1";
    } else if (n == "wolf2") {
        cells({ { 6, 10 }, { 14, 10 }, { 18, 10 }, { 2, 4 }, { 10, 4 } }); s.tag = "2";
    } else if (n == "arp") {
        s.stroke = d("M2 21 H7 V16 H12 V11 H17 V6 H22");
    } else if (n == "fx") {
        s.stroke = d("M12 12 C12 10.5 14 10.5 14 12 C14 14.5 10 14.5 10 12 C10 8 16 8 16.5 12 C17 17 8 17 7.5 12 C7 5 18 4.5 19.5 11 C21 19 6 21 4 13");
    } else if (n == "macro") {
        s.stroke = d("M12 2 L14 10 L22 12 L14 14 L12 22 L10 14 L2 12 L10 10 Z");
    } else if (n == "heart") {
        circle(s.stroke, 12, 12, 10); s.stroke.addPath(d("M12 6 L18 12 L12 18 L6 12 Z"));
    } else if (n == "matrix") {
        for (float x : { 5.f, 12.f, 19.f }) for (float y : { 5.f, 12.f, 19.f }) {
            if (x == 12.f && y == 12.f) circle(s.fill, x, y, 2.6f); else circle(s.fillDim, x, y, 1.6f);
        }
    } else if (n == "xy") {
        circle(s.stroke, 12, 12, 10); s.thin = d("M12 3 V21 M3 12 H21"); circle(s.fill, 14.5f, 9.5f, 2.4f);
    } else if (n == "velocity") {
        s.stroke = d("M4 21 V15 M9 21 V11 M14 21 V7 M19 21 V3");
    } else if (n == "key") {
        s.stroke = d("M3 4 H21 V20 H3 Z M8.5 4 V13 M15.5 4 V13");
    } else if (n == "wheel") {
        s.stroke.addRoundedRectangle(7, 2.5f, 10, 19, 3); s.stroke.addPath(d("M7 10 H17"));
    } else if (n == "pressure") {
        s.stroke = d("M12 2 V14 M7 9 L12 14 L17 9 M4 20 H20");
    } else if (n == "random") {
        s.stroke = d("M2 15 H6 V7 H10 V18 H14 V10 H18 V14 H22"); circle(s.fill, 20, 5, 1.6f);
    } else if (n == "expand") {
        s.stroke = d("M14 4 H20 V10 M20 4 L13 11 M10 20 H4 V14 M4 20 L11 13");
    } else if (n == "close") {
        s.stroke = d("M6 6 L18 18 M18 6 L6 18");
    } else if (n == "search") {
        circle(s.stroke, 10.5f, 10.5f, 6.5f); s.stroke.addPath(d("M15.5 15.5 L21 21"));
    } else if (n == "star") {
        s.stroke = d("M12 3 L14.6 9 L21 9.6 L16.2 13.9 L17.6 20.3 L12 17 L6.4 20.3 L7.8 13.9 L3 9.6 L9.4 9 Z");
    } else if (n == "gear") {
        circle(s.stroke, 12, 12, 3.5f); s.stroke.addPath(d("M12 2 V5 M12 19 V22 M2 12 H5 M19 12 H22 M4.9 4.9 L7 7 M17 17 L19.1 19.1 M4.9 19.1 L7 17 M17 7 L19.1 4.9"));
    } else if (n == "handle") {
        for (float x : { 9.f, 15.f }) for (float y : { 6.f, 12.f, 18.f }) circle(s.fill, x, y, 1.5f);
    } else if (n == "audio") {
        s.stroke = d("M3 9 H7 L12 5 V19 L7 15 H3 Z M16 9 C17.5 10.5 17.5 13.5 16 15 M19 6 C22 9 22 15 19 18");
    } else if (n == "body") {
        circle(s.thin, 12, 12, 10); s.stroke = d("M7 18 V9 M11 18 V5 M15 18 V11 M18.5 18 V14");
    // ---- preset family sigils
    } else if (n == "fam_undertow") {
        s.stroke = d("M2 13 C5 7 9 7 12 13 C15 19 19 19 22 13"); s.thin = d("M2 21.5 H22 M2 4 H22");
    } else if (n == "fam_spire") {
        s.stroke = d("M12 2 L16 22 H8 Z"); s.thin = d("M12 8 V22 M4 22 H20");
    } else if (n == "fam_filament") {
        s.thin = d("M2 5 H22 M2 19 H22"); s.stroke = d("M2 12 L9 7.5 L22 12"); circle(s.fill, 9, 7.5f, 1.6f);
    } else if (n == "fam_hollow") {
        circle(s.stroke, 12, 12, 9.5f); circle(s.thin, 12, 12, 5.5f); circle(s.fill, 12, 12, 1.8f);
    } else if (n == "fam_sprite") {
        s.stroke = d("M2 21 Q6 3 10 21 Q13 9 16 21 Q18 14 20 21"); circle(s.fill, 21, 16.5f, 1.8f);
    } else if (n == "fam_atelier") {
        s.stroke = d("M4 21 V3 M9 21 V10 M14 21 V14 M19 21 V16.5"); s.thin = d("M2 21.5 H22");
    } else if (n == "fam_corona") {
        circle(s.stroke, 12, 12, 5); s.thin = d("M12 2 V5 M12 19 V22 M2 12 H5 M19 12 H22 M4.9 4.9 L7.1 7.1 M16.9 16.9 L19.1 19.1 M4.9 19.1 L7.1 16.9 M16.9 7.1 L19.1 4.9");
    } else if (n == "fam_signal") {
        s.stroke = d("M6 17 C6 9 8 4.5 12 4.5 C16 4.5 18 9 18 17 Z M3.5 17 H20.5"); circle(s.fill, 12, 20.5f, 1.8f);
    } else if (n == "fam_bloom") {
        juce::Path petal; petal.addEllipse(9.5f, 3, 5, 9);
        for (int i = 0; i < 5; ++i) s.stroke.addPath(petal, juce::AffineTransform::rotation(i * 1.2566f, 12, 12));
        circle(s.fill, 12, 12, 1.8f);
    } else if (n == "fam_mycel") {
        s.stroke = d("M12 22 V13 L6 6 M12 13 L18 7 M12 17 L7 14 M12 17 L18 13");
        circle(s.fill, 6, 6, 1.6f); circle(s.fill, 18, 7, 1.6f); circle(s.fillDim, 7, 14, 1.3f); circle(s.fillDim, 18, 13, 1.3f);
    } else if (n == "fam_ether") {
        s.thin = d("M2 17 C6 14 9 20 13 17 S20 14 22 16 M3 21 C7 19 11 22 15 20 S20 19 22 20");
        s.fill = d("M12 2 L13.4 7.6 L19 9 L13.4 10.4 L12 16 L10.6 10.4 L5 9 L10.6 7.6 Z");
    } else if (n == "fam_tide") {
        s.stroke = d("M2 9 C6 5 10 13 14 9 S20 5 22 8 M2 16 C6 12 10 20 14 16 S20 12 22 15");
    } else if (n == "fam_relic") {
        s.thin = d("M4 3 H20 V21 H4 Z"); s.stroke = d("M10 3 L12.5 9 L9 13 L13 21 M12.5 9 L17 11");
    } else if (n == "fam_lattice") {
        cells({ { 10, 2 }, { 6, 8 }, { 10, 8 }, { 14, 8 }, { 2, 14 }, { 6, 14 }, { 14, 14 }, { 18, 20 }, { 2, 20 }, { 10, 20 } });
    } else if (n == "fam_pulse") {
        s.stroke = d("M2 19 V7 H6 V19 M10 19 V11 H14 V19 M18 19 V7 H22 V19"); s.thin = d("M1 19.5 H23");
    } else if (n == "left") {
        s.stroke = d("M15 5 L8 12 L15 19");
    } else if (n == "right") {
        s.stroke = d("M9 5 L16 12 L9 19");
    } else if (n == "down") {
        s.stroke = d("M6 9 L12 15 L18 9");
    }
    return s;
}

inline const SigilShape& sigilShape(const juce::String& n) {
    static std::map<juce::String, SigilShape> cache;
    auto it = cache.find(n);
    if (it == cache.end()) it = cache.emplace(n, makeSigil(n)).first;
    return it->second;
}

inline void drawSigil(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Colour c, float strokeWidth = 1.5f) {
    const auto& s = sigilShape(name);
    const float k = juce::jmin(r.getWidth(), r.getHeight()) / 24.f;
    const auto t = juce::AffineTransform::scale(k).translated(r.getCentreX() - 12 * k, r.getCentreY() - 12 * k);
    const juce::PathStrokeType st(strokeWidth * juce::jmax(0.75f, k), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour(c);
    if (!s.stroke.isEmpty()) { juce::Path p(s.stroke); p.applyTransform(t); g.strokePath(p, st); }
    if (!s.fill.isEmpty()) { juce::Path p(s.fill); p.applyTransform(t); g.fillPath(p); }
    if (!s.tag.isEmpty()) {
        g.setFont(Fonts::get().value(7.5f * k));
        g.drawText(s.tag, juce::Rectangle<float>(16 * k, 0, 8 * k, 9 * k) + juce::Point<float>(r.getCentreX() - 12 * k, r.getCentreY() - 12 * k), juce::Justification::centred);
    }
    g.setColour(c.withMultipliedAlpha(0.6f));
    if (!s.thin.isEmpty()) { juce::Path p(s.thin); p.applyTransform(t); g.strokePath(p, juce::PathStrokeType(0.8f * juce::jmax(0.75f, k))); }
    if (!s.fillDim.isEmpty()) { juce::Path p(s.fillDim); p.applyTransform(t); g.fillPath(p); }
}

// Inputs of a preset sigil: core weights, the six edge amounts and grain density.
struct SigilData {
    float w[3] { 1.f / 3, 1.f / 3, 1.f / 3 };   // gold, lapis, carnelian
    float edge[6] {};                            // g2l, g2c, l2g, l2c, c2g, c2l
    float density = 0.3f;
    int seed = 1;
};

// Generated preset sigil on a 64 unit box: triangle G(32,9) L(11,47) C(53,47).
inline void drawPresetSigil(juce::Graphics& g, juce::Rectangle<float> box, const SigilData& d) {
    const float k = juce::jmin(box.getWidth(), box.getHeight()) / 64.f;
    const auto o = box.getCentre() - juce::Point<float>(32 * k, 32 * k);
    const juce::Point<float> V[3] = { o + juce::Point<float>(32, 9) * k, o + juce::Point<float>(11, 47) * k, o + juce::Point<float>(53, 47) * k };
    juce::Path tri; tri.addTriangle(V[0], V[1], V[2]);
    g.setColour(col::border); g.strokePath(tri, juce::PathStrokeType(juce::jmax(0.6f, k)));
    static const int ea[6] = { 0, 0, 1, 1, 2, 2 }, eb[6] = { 1, 2, 0, 2, 0, 1 };
    for (int e = 0; e < 6; ++e) {
        if (d.edge[e] < 0.01f) continue;
        g.setColour(col::core(ea[e]).withAlpha(0.35f + d.edge[e] * 0.6f));
        g.drawLine(juce::Line<float>(V[ea[e]], V[eb[e]]), (1.f + d.edge[e] * 2.5f) * k);
    }
    const auto P = V[0] * d.w[0] + V[1] * d.w[1] + V[2] * d.w[2];
    juce::Random rnd(d.seed);
    const juce::Colour pc[3] = { col::carnelian, col::value, col::ether };
    for (int i = 0; i < (int)(d.density * 40); ++i) {
        auto gauss = [&] { return (rnd.nextFloat() + rnd.nextFloat() + rnd.nextFloat() - 1.5f) * 2.f * 7.f; };
        const float x = P.x + gauss() * k, y = P.y + gauss() * k;
        const float r = (i % 3 == 0 ? 0.7f : i % 3 == 1 ? 1.f : 1.4f) * k;
        g.setColour(pc[rnd.nextInt(3)].withAlpha(0.7f));
        g.fillEllipse(x - r, y - r, r * 2, r * 2);
    }
    for (int i = 0; i < 3; ++i) {
        const float r = (2.5f + d.w[i] * 6.f) * k;
        g.setColour(col::core(i).withAlpha(0.9f));
        g.fillEllipse(V[i].x - r, V[i].y - r, r * 2, r * 2);
    }
    const float r = 3.2f * k;
    g.setColour(juce::Colour(0xfffffaf0)); g.fillEllipse(P.x - r, P.y - r, r * 2, r * 2);
    g.setColour(col::value); g.drawEllipse(P.x - r, P.y - r, r * 2, r * 2, juce::jmax(0.6f, k));
}

} // namespace kzui
