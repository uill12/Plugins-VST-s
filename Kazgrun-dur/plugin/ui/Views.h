// Graphs and live views of the v3 interface. Every module keeps a graph:
// on the main page at least 120 x 56, in pop-ups at least 320 x 140 and
// editable there (envelope points, filter point, grain position).
#pragma once
#include "Controls.h"

namespace kzui {

inline float modDepth(KazgrunProcessor& p, const juce::String& id) {
    const int destIdx = destIndexOf(paramIndexOf(id));
    float depth = 0;
    for (int s = 0; s < kz::kNumSlots; ++s) {
        const juce::String b = "mm" + juce::String(s + 1);
        if ((int)rawParam(p, b + "_src") != 0 && (int)rawParam(p, b + "_dest") == destIdx) depth += rawParam(p, b + "_amt");
    }
    return depth;
}

// Gesture helper for graph handles.
struct Drag {
    KazgrunProcessor& p;
    juce::StringArray ids;
    void begin() { for (auto& id : ids) param(p, id).beginChangeGesture(); }
    void end() { for (auto& id : ids) param(p, id).endChangeGesture(); ids.clear(); }
    void set(const juce::String& id, float plain) { auto& rp = param(p, id); rp.setValueNotifyingHost(rp.convertTo0to1(plain)); }
};

// ---------------------------------------------------------------- XY orb
class XYOrb : public juce::Component {
public:
    explicit XYOrb(KazgrunProcessor& p) : proc(p) {}
    void setLevels(const float* l) { for (int i = 0; i < 3; ++i) level[i] = l[i]; }
    bool reduceMotion = false;

    // the glass sphere and the three core orbs; pop-ups must keep clear of them
    std::vector<juce::Rectangle<int>> protectedAreas() const {
        std::vector<juce::Rectangle<int>> v;
        v.push_back(juce::Rectangle<float>(centre.x - R - 8, centre.y - R - 8, (R + 8) * 2, (R + 8) * 2).toNearestInt() + getPosition());
        for (auto& c : corner) v.push_back(juce::Rectangle<float>(c.x - 30, c.y - 30, 60, 60).toNearestInt() + getPosition());
        return v;
    }

    void resized() override {
        const float w = (float)getWidth(), h = (float)getHeight();
        corner[0] = { w * 0.5f, 58.f };
        corner[1] = { 70.f, h - 66.f };
        corner[2] = { w - 70.f, h - 66.f };
        centre = { w * 0.5f, h * 0.52f };
        R = h * 0.29f;
        tri[0] = { centre.x, centre.y - R * 0.72f };
        tri[1] = { centre.x - R * 0.64f, centre.y + R * 0.42f };
        tri[2] = { centre.x + R * 0.64f, centre.y + R * 0.42f };
        auto bow = [&](juce::Point<float> a, juce::Point<float> b, float off) {
            const auto m = (a + b) * 0.5f;
            auto dir = m - centre; const float len = dir.getDistanceFromOrigin(); dir = dir / len;
            const auto ctrl = centre + dir * (R + off) * 1.45f;
            juce::Path p; p.startNewSubPath(a); p.quadraticTo(ctrl, b); return p;
        };
        // edge index: 0 g2l, 1 g2c, 2 l2g, 3 l2c, 4 c2g, 5 c2l
        paths[0] = bow(corner[0], corner[1], 6.f);   srcCore[0] = 0;
        paths[2] = bow(corner[1], corner[0], 34.f);  srcCore[2] = 1;
        paths[1] = bow(corner[0], corner[2], 6.f);   srcCore[1] = 0;
        paths[4] = bow(corner[2], corner[0], 34.f);  srcCore[4] = 2;
        paths[3] = bow(corner[1], corner[2], -14.f); srcCore[3] = 1;
        paths[5] = bow(corner[2], corner[1], 12.f);  srcCore[5] = 2;
        for (int e = 0; e < 6; ++e) badge[e] = paths[e].getPointAlongPath(paths[e].getLength() * 0.5f);
        lattice = juce::Image();
    }

    // A New Kind of Science drawing: the mixing triangle is a Pascal-mod-2 (rule 90)
    // lattice tinted by the core mix at each cell; the disc shows the living
    // automaton as rings (newest outside); the cores are rule tablets; the edges
    // are chains of cells that light up from their source core.
    void paint(juce::Graphics& g) override {
        static const char* edgeIds[6] = { "edge_g2l", "edge_g2c", "edge_l2g", "edge_l2c", "edge_c2g", "edge_c2l" };
        g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
        g.drawText(juce::String::fromUTF8("Core mix \xc2\xb7 drag the cell"), 4, 0, 260, 16, juce::Justification::centredLeft);

        // edges: cells along each path
        for (int e = 0; e < 6; ++e) {
            const float amt = rawParam(proc, juce::String(edgeIds[e]) + "_amt");
            const auto& p = paths[e];
            const float len = p.getLength();
            const auto c = col::core(srcCore[e]);
            for (float d = 6.f; d < len - 6.f; d += 7.f) {
                const auto q = p.getPointAlongPath(d);
                const bool lit = d / len <= amt;
                const auto cell = juce::Rectangle<float>(q.x - 2.5f, q.y - 2.5f, 5.f, 5.f);
                if (lit) { g.setColour(c.withAlpha(0.25f)); g.fillRect(cell.expanded(2.f)); }
                g.setColour(lit ? c.brighter(0.2f) : col::graphEdge.brighter(0.15f)); g.fillRect(cell);
            }
        }
        for (int e = 0; e < 6; ++e) {   // mode badges: Feed / Mod / Ring sigils in the source core colour
            const int mode = (int)rawParam(proc, juce::String(edgeIds[e]) + "_mode");
            const auto b = badge[e];
            const auto c = col::core(srcCore[e]);
            const auto br = juce::Rectangle<float>(b.x - 11, b.y - 11, 22, 22);
            g.setColour(juce::Colours::black.withAlpha(0.5f)); g.fillRoundedRectangle(br.translated(0, 2), 4.f);
            g.setGradientFill(juce::ColourGradient(col::field.brighter(0.25f), b.x, b.y - 11, col::graphBg, b.x, b.y + 11, false));
            g.fillRoundedRectangle(br, 4.f);
            g.setColour(c); g.drawRoundedRectangle(br, 4.f, 1.2f);
            drawSigil(g, mode == 0 ? "feed" : mode == 1 ? "mod" : "ring", br.reduced(4.f), c, 1.6f);
        }

        float w[3]; weights(rawParam(proc, "mix_x"), rawParam(proc, "mix_y"), w);
        const juce::Colour tint = mixColour(w);
        const float energy = reduceMotion ? 0.3f : juce::jlimit(0.f, 1.f, level[0] * w[0] + level[1] * w[1] + level[2] * w[2]);

        // the disc: shadow, bevelled metal rim, dark well
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillEllipse(centre.x - R - 6, centre.y - R + 4, (R + 6) * 2, (R + 6) * 2);
        g.setGradientFill(juce::ColourGradient(col::silver.withAlpha(0.9f), centre.x - R, centre.y - R, col::bronze.darker(0.6f), centre.x + R, centre.y + R, false));
        g.fillEllipse(centre.x - R - 6, centre.y - R - 6, (R + 6) * 2, (R + 6) * 2);
        g.setGradientFill(juce::ColourGradient(col::bronze.darker(0.4f), centre.x - R, centre.y - R, col::value.withAlpha(0.8f), centre.x + R, centre.y + R, false));
        g.fillEllipse(centre.x - R - 3, centre.y - R - 3, (R + 3) * 2, (R + 3) * 2);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff11130c), centre.x, centre.y - R, juce::Colour(0xff050604), centre.x, centre.y + R, false));
        g.fillEllipse(centre.x - R, centre.y - R, R * 2, R * 2);

        // the automaton as rings: rule tone when it plays, otherwise Wolfram unit 1
        {
            const bool tone = rawParam(proc, "rt_gold") + rawParam(proc, "rt_lapis") + rawParam(proc, "rt_carn") > 0.001f;
            const int width = tone ? juce::jlimit(8, 32, proc.engine.toneWidth.load(std::memory_order_relaxed))
                                   : juce::jlimit(8, 64, (int)rawParam(proc, "ca1_width"));
            const float r0 = R * 0.30f, r1 = R * 0.97f, dr = (r1 - r0) / 16.f;
            const float da = juce::MathConstants<float>::twoPi / width;
            for (int ring = 0; ring < 16; ++ring) {
                const uint64_t bits = tone ? (uint64_t)proc.engine.toneRows[15 - ring].load(std::memory_order_relaxed)
                                           : proc.engine.wolframRows[0][15 - ring].load(std::memory_order_relaxed);
                const float rin = r0 + ring * dr, rout = rin + dr - 1.f;
                const float a = 0.08f + 0.026f * ring + 0.3f * energy;
                for (int k = 0; k < width; ++k) {
                    juce::Path seg;
                    seg.addPieSegment(centre.x - rout, centre.y - rout, rout * 2, rout * 2, k * da + 0.02f, (k + 1) * da - 0.02f, rin / rout);
                    const bool on = ((bits >> k) & 1ull) != 0;
                    g.setColour(on ? tint.withAlpha(juce::jmin(1.f, a)) : col::graphEdge.withAlpha(0.35f));
                    g.fillPath(seg);
                }
            }
            g.setGradientFill(juce::ColourGradient(tint.withAlpha(0.25f + 0.4f * energy), centre.x, centre.y, tint.withAlpha(0.f), centre.x + r0, centre.y, true));
            g.fillEllipse(centre.x - r0, centre.y - r0, r0 * 2, r0 * 2);
        }

        // the mixing lattice over the disc, cached
        if (lattice.isNull() || lattice.getWidth() != getWidth() || lattice.getHeight() != getHeight()) buildLattice();
        g.drawImageAt(lattice, 0, 0);

        const auto light = pointFor(w);
        for (int i = 0; i < 3; ++i) {
            g.setColour(col::core(i).withAlpha(0.25f + 0.6f * w[i]));
            const float dl = 1.f;
            g.drawLine(juce::Line<float>(light, tri[i]), dl);
            g.setColour(col::core(i).brighter(0.3f)); g.fillRect(tri[i].x - 3, tri[i].y - 3, 6.f, 6.f);
        }
        // the mix point: a lit cell
        g.setGradientFill(juce::ColourGradient(col::pointer.withAlpha(0.9f), light.x, light.y, tint.withAlpha(0.f), light.x + 26, light.y, true));
        g.fillEllipse(light.x - 26, light.y - 26, 52, 52);
        g.setColour(juce::Colours::black.withAlpha(0.6f)); g.fillRect(light.x - 7, light.y - 5, 14.f, 14.f);
        g.setColour(col::pointer); g.fillRect(light.x - 7, light.y - 7, 14.f, 14.f);
        g.setColour(col::value.darker(0.3f)); g.drawRect(light.x - 7, light.y - 7, 14.f, 14.f, 1.5f);

        static const char* names[3] = { "GOLD", "LAPIS", "CARNELIAN" };
        static const char* sig[3] = { "gold", "lapis", "carnelian" };
        static const int coreRule[3] = { 90, 150, 30 };
        for (int i = 0; i < 3; ++i) {
            drawRuleTablet(g, corner[i], 25.f, col::core(i), coreRule[i], reduceMotion ? 0.4f : level[i]);
            juce::Rectangle<float> t;
            if (i == 0) t = { corner[i].x + 40, corner[i].y - 30, 160, 18 };
            else if (i == 1) t = { corner[i].x + 40, corner[i].y - 56, 160, 18 };
            else t = { corner[i].x - 200, corner[i].y - 56, 160, 18 };
            const bool right = i == 2;
            const float tw = juce::GlyphArrangement::getStringWidth(Fonts::get().title(14.f), names[i]);
            const float sx = right ? t.getRight() - tw - 22 : t.getX();
            drawSigil(g, sig[i], { sx, t.getY() + 1, 16, 16 }, col::core(i));
            g.setColour(col::core(i)); g.setFont(Fonts::get().title(14.f));
            g.drawText(names[i], t.withTrimmedLeft(right ? 0.f : 22.f), right ? juce::Justification::centredRight : juce::Justification::centredLeft);
            g.setColour(col::text); g.setFont(Fonts::get().value(12.f));
            g.drawText(juce::String(juce::roundToInt(w[i] * 100)) + "%", t.translated(right ? 0.f : 22.f, 17), right ? juce::Justification::centredRight : juce::Justification::centredLeft);
        }
    }

    // A core node: a bevelled tablet in the core's metal showing its rule from one cell.
    static void drawRuleTablet(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour tint, int rule, float light) {
        const auto box = juce::Rectangle<float>(c.x - r, c.y - r, r * 2, r * 2);
        g.setColour(tint.withAlpha(0.10f + 0.3f * light)); g.fillRoundedRectangle(box.expanded(10.f), 14.f);
        g.setColour(juce::Colours::black.withAlpha(0.55f)); g.fillRoundedRectangle(box.translated(0, 3).expanded(2.f), 8.f);
        g.setGradientFill(juce::ColourGradient(tint.brighter(0.5f), box.getX(), box.getY(), tint.darker(0.9f), box.getRight(), box.getBottom(), false));
        g.fillRoundedRectangle(box.expanded(3.f), 8.f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff15170f), box.getX(), box.getY(), juce::Colour(0xff060705), box.getX(), box.getBottom(), false));
        g.fillRoundedRectangle(box, 6.f);
        const int W = 11, H = 6;
        const float cw = (r * 2 - 8) / W, ch = (r * 2 - 10) / H;
        uint32_t row = 1u << (W / 2); const uint32_t m = (1u << W) - 1u;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x)
                if ((row >> x) & 1u) {
                    g.setColour(tint.withAlpha(0.45f + 0.55f * light));
                    g.fillRect(box.getX() + 4 + x * cw + 0.5f, box.getY() + 5 + y * ch + 0.5f, cw - 1.f, ch - 1.f);
                }
            const uint32_t L = ((row << 1) | (row >> (W - 1))) & m, R2 = ((row >> 1) | (row << (W - 1))) & m; uint32_t n = 0;
            for (int p = 0; p < 8; ++p) if (rule & (1 << p)) n |= ((p & 4) ? L : ~L) & ((p & 2) ? row : ~row) & ((p & 1) ? R2 : ~R2);
            row = n & m;
        }
        g.setColour(juce::Colours::white.withAlpha(0.18f)); g.drawHorizontalLine((int)box.getY() - 2, box.getX() + 4, box.getRight() - 4);
    }

private:
    juce::Image lattice;
    // Pascal's triangle mod 2 (rule 90 from one cell) on the mixing triangle; each
    // cell is tinted by the core mix it stands for.
    void buildLattice() {
        lattice = juce::Image(juce::Image::ARGB, juce::jmax(1, getWidth()), juce::jmax(1, getHeight()), true);
        juce::Graphics g(lattice);
        const int N = 32;
        std::vector<int> rowv(1, 1);
        for (int i = 0; i < N; ++i) {
            for (int j = 0; j <= i; ++j) {
                // barycentric weights of the cell centre
                const float wg = 1.f - (i + 0.5f) / N, rest = 1.f - wg;
                const float t = i == 0 ? 0.5f : (float)j / (float)i;
                float ww[3] = { wg, rest * (1.f - t), rest * t };
                const auto pos = tri[0] * ww[0] + tri[1] * ww[1] + tri[2] * ww[2];
                const bool on = rowv[(size_t)j] & 1;
                const float s = (tri[1].x - tri[2].x) / N * 0.36f;
                g.setColour(mixColour(ww).withAlpha(on ? 0.42f : 0.08f));
                juce::Path tr; tr.addTriangle(pos.x, pos.y - s, pos.x - s, pos.y + s * 0.8f, pos.x + s, pos.y + s * 0.8f);
                g.fillPath(tr);
            }
            std::vector<int> nx(rowv.size() + 1, 0);
            for (size_t j = 0; j < nx.size(); ++j) nx[j] = ((j < rowv.size() ? rowv[j] : 0) + (j > 0 ? rowv[j - 1] : 0)) & 1;
            rowv = nx;
        }
        juce::Path edge; edge.addTriangle(tri[0], tri[1], tri[2]);
        g.setColour(col::silver.withAlpha(0.35f)); g.strokePath(edge, juce::PathStrokeType(1.f));
    }
public:

    void mouseDown(const juce::MouseEvent& e) override {
        dragEdge = -1; draggingLight = false;
        for (int k = 0; k < 6; ++k)
            if (e.position.getDistanceFrom(badge[k]) < 12.f) {   // click a badge: cycle Feed / Mod / Ring
                static const char* ids[6] = { "edge_g2l_mode", "edge_g2c_mode", "edge_l2g_mode", "edge_l2c_mode", "edge_c2g_mode", "edge_c2l_mode" };
                setParamPlain(proc, ids[k], (float)(((int)rawParam(proc, ids[k]) + 1) % 3));
                repaint(); return;
            }
        if (e.position.getDistanceFrom(centre) < R) {
            draggingLight = true;
            param(proc, "mix_x").beginChangeGesture(); param(proc, "mix_y").beginChangeGesture();
            moveLight(e.position); return;
        }
        float best = 12.f;
        for (int k = 0; k < 6; ++k) {
            juce::Point<float> np; paths[k].getNearestPoint(e.position, np);
            const float d = np.getDistanceFrom(e.position);
            if (d < best) { best = d; dragEdge = k; }
        }
        if (dragEdge >= 0) { param(proc, edgeAmtId(dragEdge)).beginChangeGesture(); moveEdge(e.position); }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (draggingLight) moveLight(e.position);
        else if (dragEdge >= 0) moveEdge(e.position);
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (draggingLight) { param(proc, "mix_x").endChangeGesture(); param(proc, "mix_y").endChangeGesture(); }
        if (dragEdge >= 0) param(proc, edgeAmtId(dragEdge)).endChangeGesture();
        draggingLight = false; dragEdge = -1;
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (e.position.getDistanceFrom(centre) < R) { setParamPlain(proc, "mix_x", 0.5f); setParamPlain(proc, "mix_y", 1.f / 3.f); repaint(); }
    }

    static void weights(float x, float y, float* w) {
        float wg = juce::jlimit(0.f, 1.f, y), wc = x - 0.5f * wg, wl = 1.f - wg - wc;
        wc = juce::jmax(0.f, wc); wl = juce::jmax(0.f, wl);
        const float s = wg + wc + wl; w[0] = wg / s; w[1] = wl / s; w[2] = wc / s;
    }
    static juce::Colour mixColour(const float* w) {
        return juce::Colour::fromFloatRGBA(
            col::gold.getFloatRed() * w[0] + col::lapis.getFloatRed() * w[1] + col::carnelian.getFloatRed() * w[2],
            col::gold.getFloatGreen() * w[0] + col::lapis.getFloatGreen() * w[1] + col::carnelian.getFloatGreen() * w[2],
            col::gold.getFloatBlue() * w[0] + col::lapis.getFloatBlue() * w[1] + col::carnelian.getFloatBlue() * w[2], 1.f);
    }

private:
    static juce::String edgeAmtId(int e) {
        static const char* ids[6] = { "edge_g2l_amt", "edge_g2c_amt", "edge_l2g_amt", "edge_l2c_amt", "edge_c2g_amt", "edge_c2l_amt" };
        return ids[e];
    }
    juce::Point<float> pointFor(const float* w) const { return tri[0] * w[0] + tri[1] * w[1] + tri[2] * w[2]; }
    void moveLight(juce::Point<float> p) {
        const auto a = tri[0], b = tri[1], c = tri[2];
        const float det = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
        float wg = ((b.y - c.y) * (p.x - c.x) + (c.x - b.x) * (p.y - c.y)) / det;
        float wl = ((c.y - a.y) * (p.x - c.x) + (a.x - c.x) * (p.y - c.y)) / det;
        wg = juce::jmax(0.f, wg); wl = juce::jmax(0.f, wl);
        float wc = juce::jmax(0.f, 1.f - wg - wl);
        const float s = wg + wl + wc; wg /= s; wl /= s; wc /= s;
        param(proc, "mix_x").setValueNotifyingHost(param(proc, "mix_x").convertTo0to1(wc + 0.5f * wg));
        param(proc, "mix_y").setValueNotifyingHost(param(proc, "mix_y").convertTo0to1(wg));
        repaint();
    }
    void moveEdge(juce::Point<float> p) {
        juce::Point<float> np;
        const float along = paths[dragEdge].getNearestPoint(p, np);
        auto& rp = param(proc, edgeAmtId(dragEdge));
        rp.setValueNotifyingHost(rp.convertTo0to1(juce::jlimit(0.f, 1.f, along / paths[dragEdge].getLength())));
        repaint();
    }

    KazgrunProcessor& proc;
    float level[3] {};
    juce::Point<float> corner[3], tri[3], centre, badge[6];
    juce::Path paths[6];
    int srcCore[6] {};
    float R = 100.f;
    bool draggingLight = false;
    int dragEdge = -1;
};

// ---------------------------------------------------------------- base for graph wells
class Graph : public juce::Component {
public:
    explicit Graph(KazgrunProcessor& p) : proc(p) {}
    bool editable = false;
protected:
    juce::Rectangle<float> inner() const { return getLocalBounds().toFloat().reduced(6.f, 7.f); }
    void well(juce::Graphics& g) { drawGraphWell(g, getLocalBounds().toFloat(), editable ? 8 : 4, editable ? 4 : 3); }
    void handle(juce::Graphics& g, juce::Point<float> p, bool hot = false) {
        g.setColour(col::graphBg); g.fillEllipse(p.x - 6, p.y - 6, 12, 12);
        g.setColour(hot ? col::pointer : col::value); g.drawEllipse(p.x - 6, p.y - 6, 12, 12, 1.8f);
        g.fillEllipse(p.x - 2.5f, p.y - 2.5f, 5, 5);
    }
    KazgrunProcessor& proc;
};

// ---------------------------------------------------------------- Gold: FM orbit and partials
class FmView : public Graph {
public:
    using Graph::Graph;
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        const float idx = rawParam(proc, "gold_index"), fb = rawParam(proc, "gold_feedback"), tilt = rawParam(proc, "gold_tilt");
        const int algo = (int)rawParam(proc, "gold_algo") - 1;
        const auto& a = kz::GoldCore::algo(juce::jlimit(0, 7, algo));
        // orbit: carrier at the centre, modulators on tilted rings
        const auto orbit = r.withWidth(r.getWidth() * 0.55f);
        const auto c = orbit.getCentre();
        const float rx = orbit.getWidth() * 0.46f, ry = orbit.getHeight() * 0.22f;
        for (int k = 0; k < 2; ++k) {
            juce::Path e; e.addEllipse(-rx, -ry * (1 + k * 0.6f), rx * 2, ry * 2 * (1 + k * 0.6f));
            e.applyTransform(juce::AffineTransform::rotation(k ? -0.45f : 0.35f).translated(c));
            g.setColour(col::gold.withAlpha(0.75f - 0.25f * k)); g.strokePath(e, juce::PathStrokeType(1.4f));
        }
        g.setColour(col::gold.withAlpha(0.25f)); g.fillEllipse(c.x - 9, c.y - 9, 18, 18);
        g.setColour(col::gold); g.fillEllipse(c.x - 5, c.y - 5, 10, 10);
        int mi = 0;
        for (int op = 0; op < 4; ++op) {
            if ((a.carMask >> op) & 1) continue;
            const float ang = 0.7f + mi * 2.1f;
            const juce::Point<float> p(c.x + std::cos(ang) * rx * 0.85f, c.y + std::sin(ang) * ry * 1.3f);
            g.setColour(col::pointer); g.fillEllipse(p.x - 3, p.y - 3, 6, 6);
            ++mi;
        }
        // partial spectrum: richer with index and feedback, darker with tilt
        const auto sp = r.withTrimmedLeft(r.getWidth() * 0.6f);
        const int n = 9; const float bw = sp.getWidth() / n;
        for (int k = 0; k < n; ++k) {
            const float h = k == 0 ? 1.f : std::pow(juce::jmax(0.02f, idx * 0.9f + fb * 0.3f), 0.5f + k * 0.45f) * (1.f - tilt * k / (n * 1.4f));
            const float hh = juce::jmax(2.f, h * sp.getHeight());
            g.setColour(col::gold.withAlpha(0.95f - k * 0.05f));
            g.fillRect(sp.getX() + k * bw + 1, sp.getBottom() - hh, juce::jmax(2.f, bw - 3), hh);
        }
    }
};

// ---------------------------------------------------------------- Lapis: oscillator waveforms
class WaveView : public Graph {
public:
    using Graph::Graph;
    static float shapeAt(float shape, float ph, float pw) {
        auto one = [&](int s) {
            switch (s) {
                case 0: return std::sin(ph * juce::MathConstants<float>::twoPi);
                case 1: return 1.f - 4.f * std::abs(ph - 0.5f);
                case 2: return 2.f * ph - 1.f;
                case 3: return ph < 0.5f ? 1.f : -1.f;
                default: return ph < pw ? 1.f : -1.f;
            }
        };
        const int a = juce::jlimit(0, 4, (int)shape), b = juce::jmin(4, a + 1);
        const float f = shape - a;
        return one(a) * (1 - f) + one(b) * f;
    }
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        for (int o = 1; o >= 0; --o) {
            const juce::String b = "lapis_osc" + juce::String(o + 1);
            const float shape = rawParam(proc, b + "_shape"), pw = rawParam(proc, b + "_pw");
            const float cycles = o == 0 ? 2.f : 2.f * std::pow(2.f, rawParam(proc, b + "_oct") + rawParam(proc, b + "_semi") / 12.f - rawParam(proc, "lapis_osc1_oct") - rawParam(proc, "lapis_osc1_semi") / 12.f);
            juce::Path p;
            for (int i = 0; i <= 200; ++i) {
                const float x = i / 200.f; float ph = x * juce::jlimit(0.5f, 8.f, cycles); ph -= std::floor(ph);
                const juce::Point<float> pt(r.getX() + x * r.getWidth(), r.getCentreY() - shapeAt(shape, ph, pw) * r.getHeight() * 0.44f);
                if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
            }
            g.setColour(o == 0 ? col::lapis : col::lapis.withAlpha(0.35f));
            g.strokePath(p, juce::PathStrokeType(o == 0 ? 2.f : 1.2f));
        }
    }
};

// ---------------------------------------------------------------- Carnelian: grain cloud over the source
class GrainView : public Graph {
public:
    using Graph::Graph;
    void update() {
        for (int i = 0; i < kz::Engine::kGrainView; ++i) {
            gx[i] = proc.engine.grainX[i].load(std::memory_order_relaxed);
            gy[i] = proc.engine.grainY[i].load(std::memory_order_relaxed);
            gp[i] = proc.engine.grainPan[i].load(std::memory_order_relaxed);
        }
    }
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        // source waveform (the selected table, drawn as a seeded envelope of bars)
        juce::Random rnd((juce::int64)rawParam(proc, "carn_table") * 77 + (int)rawParam(proc, "carn_source"));
        const int bars = (int)(r.getWidth() / 3);
        for (int i = 0; i < bars; ++i) {
            const float env = 0.25f + 0.75f * std::abs(std::sin(i * 0.07f + 0.5f)) * (0.5f + 0.5f * rnd.nextFloat());
            const float h = env * r.getHeight() * 0.45f;
            g.setColour(col::muted.withAlpha(0.22f));
            g.fillRect(r.getX() + i * 3.f, r.getCentreY() - h, 1.6f, h * 2);
        }
        const float pos = rawParam(proc, "carn_position"), spray = rawParam(proc, "carn_spray");
        const float px = r.getX() + pos * r.getWidth();
        g.setColour(col::carnelian.withAlpha(0.14f));
        g.fillRect(px - spray * r.getWidth() * 0.25f, r.getY(), spray * r.getWidth() * 0.5f, r.getHeight());
        const float md = modDepth(proc, "carn_position");
        if (md != 0.f) { g.setColour(col::ether.withAlpha(0.18f)); g.fillRect(juce::jmin(px, px + md * r.getWidth()), r.getBottom() - 4, std::abs(md) * r.getWidth(), 4.f); }
        g.setColour(col::carnelian); g.drawVerticalLine((int)px, r.getY(), r.getBottom());
        for (int i = 0; i < kz::Engine::kGrainView; ++i) {
            if (gx[i] < 0) continue;
            const float x = r.getX() + gx[i] * r.getWidth();
            const float y = r.getY() + gp[i] * r.getHeight();
            const float s = 2.5f + 4.5f * gy[i];
            g.setColour(col::carnelian.brighter(0.4f).withAlpha(0.3f + 0.7f * gy[i]));
            g.fillEllipse(x - s / 2, y - s / 2, s, s);
        }
        if (editable) handle(g, { px, r.getY() + 8 }, hot);
    }
    void mouseDown(const juce::MouseEvent& e) override { if (!editable) return; drag.ids = { "carn_position" }; drag.begin(); mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (drag.ids.isEmpty()) return;
        const auto r = inner();
        drag.set("carn_position", juce::jlimit(0.f, 1.f, (e.position.x - r.getX()) / r.getWidth())); hot = true; repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { if (!drag.ids.isEmpty()) drag.end(); hot = false; repaint(); }
private:
    float gx[kz::Engine::kGrainView] {}, gy[kz::Engine::kGrainView] {}, gp[kz::Engine::kGrainView] {};
    Drag drag { proc, {} };
    bool hot = false;
};

// ---------------------------------------------------------------- Voice filter response with cutoff / resonance point
class FilterView : public Graph {
public:
    using Graph::Graph;
    static float xOf(float hz) { return std::log(hz / 20.f) / std::log(1000.f); }
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        const float fc = rawParam(proc, "vf_cutoff"), res = rawParam(proc, "vf_res");
        const int type = (int)rawParam(proc, "vf_type"); const bool steep = (int)rawParam(proc, "vf_slope") == 1;
        const float k = 2.f - 1.96f * res;
        // modulation range band
        const float md = modDepth(proc, "vf_cutoff") + rawParam(proc, "vf_env_amt") * 0.5f;
        const float cx = r.getX() + xOf(fc) * r.getWidth();
        if (std::abs(md) > 0.01f) {
            const float w = md * r.getWidth() * 0.35f;
            g.setColour(col::ether.withAlpha(0.12f)); g.fillRect(juce::jmin(cx, cx + w), r.getY(), std::abs(w), r.getHeight());
        }
        juce::Path p;
        for (int i = 0; i <= 160; ++i) {
            const float f = 20.f * std::pow(1000.f, i / 160.f);
            const float w = f / fc, w2 = w * w;
            const float den = std::sqrt((1 - w2) * (1 - w2) + (k * w) * (k * w));
            float m;
            switch (type) { case 0: m = 1 / den; break; case 1: m = k * w / den; break; case 2: m = w2 / den; break; default: m = std::abs(1 - w2) / den; }
            if (steep) {
                const float b = std::sqrt((1 - w2) * (1 - w2) + 2.f * w2);
                m *= type == 0 ? 1 / b : type == 2 ? w2 / b : type == 3 ? m : 1.f;
            }
            const float db = juce::jlimit(-36.f, 18.f, 20.f * std::log10(juce::jmax(1e-4f, m)));
            const juce::Point<float> pt(r.getX() + i / 160.f * r.getWidth(), r.getY() + (18.f - db) / 54.f * r.getHeight());
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        drawCurve(g, r, p, col::value);
        // body resonator: its modes for a C3 note, as ticks rising from the floor
        const int body = (int)rawParam(proc, "body_type");
        if (body > 0 && rawParam(proc, "body_mix") > 0.001f) {
            static const char* names[7] = { "", "Wood", "String", "Tube", "Glass", "Metal", "Box" };
            const auto& m = kz::bodyModel(body);
            const float kt = rawParam(proc, "body_keytrack"), tune = rawParam(proc, "body_tune");
            const float f0 = kz::noteToHz(60.f - 12.f * kt + tune), mix = rawParam(proc, "body_mix");
            for (int k = 0; k < 8; ++k) {
                const float f = f0 * m.ratio[k];
                if (f < 20.f || f > 20000.f) continue;
                const float bx = r.getX() + xOf(f) * r.getWidth();
                const float bh = r.getHeight() * 0.45f * m.amp[k] * (0.4f + 0.6f * mix);
                g.setColour(col::value.withAlpha(0.5f)); g.fillRect(bx - 0.75f, r.getBottom() - bh, 1.5f, bh);
                g.fillEllipse(bx - 2.f, r.getBottom() - bh - 2.f, 4.f, 4.f);
            }
            g.setColour(col::muted); g.setFont(Fonts::get().value(10.f));
            g.drawText(juce::String("Body ") + names[body], r.reduced(6, 4), juce::Justification::topLeft);
        }
        g.setColour(col::ether.withAlpha(0.8f)); g.drawVerticalLine((int)cx, r.getY(), r.getBottom());
        handle(g, point(), hot);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (!editable && e.position.getDistanceFrom(point()) > 14.f) return;
        drag.ids = { "vf_cutoff", "vf_res" }; drag.begin(); mouseDrag(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (drag.ids.isEmpty()) return;
        const auto r = inner();
        const float x = juce::jlimit(0.f, 1.f, (e.position.x - r.getX()) / r.getWidth());
        drag.set("vf_cutoff", 20.f * std::pow(1000.f, x));
        if (editable) drag.set("vf_res", juce::jlimit(0.f, 1.f, 1.f - (e.position.y - r.getY()) / r.getHeight()));
        hot = true; repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { if (!drag.ids.isEmpty()) drag.end(); hot = false; repaint(); }
private:
    juce::Point<float> point() const {
        const auto r = inner();
        return { r.getX() + xOf(rawParam(proc, "vf_cutoff")) * r.getWidth(), r.getY() + (1.f - rawParam(proc, "vf_res")) * r.getHeight() };
    }
    Drag drag { proc, {} };
    bool hot = false;
};

// ---------------------------------------------------------------- Envelope (editable in the pop-up)
class EnvView : public Graph {
public:
    EnvView(KazgrunProcessor& p, int which) : Graph(p) { setWhich(which); }
    void setWhich(int w) { which = w; repaint(); }
    bool showGhost = false;
    static juce::String prefixOf(int w) { return w == 0 ? "env_amp" : w == 1 ? "env1" : "env2"; }

    struct Pts { juce::Point<float> p[6]; };
    Pts points(int w) const {
        const auto r = inner();
        const juce::String pre = prefixOf(w);
        auto frac = [&](const juce::String& id) {
            auto& rp = param(proc, id);
            return std::sqrt(juce::jlimit(0.f, 1.f, rawParam(proc, id) / rp.getNormalisableRange().end));
        };
        const float W = r.getWidth();
        const float dl = w == 0 ? 0.f : frac(pre + "_delay") * W * 0.12f;
        const float a = frac(pre + "_a") * W * 0.22f, d = frac(pre + "_d") * W * 0.22f, hold = W * 0.14f, rl = frac(pre + "_r") * W * 0.28f;
        const float s = rawParam(proc, pre + "_s");
        auto Y = [&](float v) { return r.getBottom() - v * r.getHeight(); };
        Pts p;
        float x = r.getX();
        p.p[0] = { x, Y(0) }; x += dl;
        p.p[1] = { x, Y(0) }; x += a;
        p.p[2] = { x, Y(1) }; x += d;
        p.p[3] = { x, Y(s) }; x += hold;
        p.p[4] = { x, Y(s) }; x += rl;
        p.p[5] = { x, Y(0) };
        return p;
    }
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        if (showGhost) {
            const auto q = points(which == 0 ? 1 : 0);
            juce::Path gp; gp.startNewSubPath(q.p[0]); for (int i = 1; i < 6; ++i) gp.lineTo(q.p[i]);
            juce::Path dashed; const float dd[] = { 3.f, 3.f };
            juce::PathStrokeType(1.f).createDashedStroke(dashed, gp, dd, 2);
            g.setColour(col::muted.withAlpha(0.6f)); g.fillPath(dashed);
        }
        const auto q = points(which);
        juce::Path p; p.startNewSubPath(q.p[0]); for (int i = 1; i < 6; ++i) p.lineTo(q.p[i]);
        drawCurve(g, r, p, col::value);
        if (editable) {
            for (int i : { 2, 3, 5 }) handle(g, q.p[i], i == dragPt);
            g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
            const char* lab[4] = { "A", "D", "S", "R" };
            const float xs[4] = { (q.p[1].x + q.p[2].x) / 2, (q.p[2].x + q.p[3].x) / 2, (q.p[3].x + q.p[4].x) / 2, (q.p[4].x + q.p[5].x) / 2 };
            for (int i = 0; i < 4; ++i) g.drawText(lab[i], juce::Rectangle<float>(xs[i] - 10, r.getBottom() - 16, 20, 14), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (!editable) return;
        const auto q = points(which);
        dragPt = -1; float best = 16.f;
        for (int i : { 2, 3, 5 }) { const float d = e.position.getDistanceFrom(q.p[i]); if (d < best) { best = d; dragPt = i; } }
        if (dragPt < 0) return;
        const juce::String pre = prefixOf(which);
        drag.ids = dragPt == 2 ? juce::StringArray { pre + "_a" } : dragPt == 3 ? juce::StringArray { pre + "_d", pre + "_s" } : juce::StringArray { pre + "_r" };
        drag.begin();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragPt < 0) return;
        const auto r = inner(); const auto q = points(which);
        const juce::String pre = prefixOf(which);
        auto setTime = [&](const juce::String& id, float fromX, float share) {
            const float f = juce::jlimit(0.f, 1.f, (e.position.x - fromX) / (r.getWidth() * share));
            drag.set(id, f * f * param(proc, id).getNormalisableRange().end);
        };
        if (dragPt == 2) setTime(pre + "_a", q.p[1].x, 0.22f);
        if (dragPt == 3) { setTime(pre + "_d", q.p[2].x, 0.22f); drag.set(pre + "_s", juce::jlimit(0.f, 1.f, (r.getBottom() - e.position.y) / r.getHeight())); }
        if (dragPt == 5) setTime(pre + "_r", q.p[4].x, 0.28f);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { if (dragPt >= 0) drag.end(); dragPt = -1; repaint(); }
private:
    int which = 0, dragPt = -1;
    Drag drag { proc, {} };
};

// ---------------------------------------------------------------- LFO shape
class LfoView : public Graph {
public:
    LfoView(KazgrunProcessor& p, int which) : Graph(p), lfo(which) {}
    void setWhich(int w) { lfo = w; repaint(); }
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        const juce::String pre = "lfo" + juce::String(lfo + 1);
        const int shape = (int)rawParam(proc, pre + "_shape");
        const float phase = rawParam(proc, pre + "_phase"), fade = rawParam(proc, pre + "_fade");
        juce::Path p; juce::Random rnd(7);
        float held = 0, prev = 0, next = rnd.nextFloat() * 2 - 1;
        for (int i = 0; i <= 200; ++i) {
            const float x = i / 200.f; float ph = x * 2.f + phase; const float cyc = std::floor(ph); ph -= cyc;
            if (i > 0 && std::floor(((i - 1) / 200.f) * 2.f + phase) != cyc) { held = rnd.nextFloat() * 2 - 1; prev = next; next = rnd.nextFloat() * 2 - 1; }
            float v;
            switch (shape) {
                case 0: v = std::sin(ph * juce::MathConstants<float>::twoPi); break;
                case 1: v = 1.f - 4.f * std::abs(ph - 0.5f); break;
                case 2: v = 2.f * ph - 1.f; break;
                case 3: v = ph < 0.5f ? 1.f : -1.f; break;
                case 4: v = held; break;
                default: { const float s = ph * ph * (3 - 2 * ph); v = prev + (next - prev) * s; }
            }
            v *= juce::jmin(1.f, fade <= 0.f ? 1.f : x * 4.f / juce::jmin(4.f, fade));
            const juce::Point<float> pt(r.getX() + x * r.getWidth(), r.getCentreY() - v * r.getHeight() * 0.44f);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        drawCurve(g, r, p, col::value, false);
    }
private:
    int lfo;
};

// ---------------------------------------------------------------- Arp step lane with repeats
class ArpView : public Graph {
public:
    using Graph::Graph;
    // The last eight steps as the arp's rule lane shaped them: height = accent,
    // width = gate, stacked ticks = ratchets, dot = pitch step.
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        const int step = proc.engine.arpStepView.load(std::memory_order_relaxed);
        const int reps = (int)rawParam(proc, "arp_ratchet"), src = (int)rawParam(proc, "arp_ratchet_src");
        const float gate = rawParam(proc, "arp_gate");
        const float acc = rawParam(proc, "arp_r_accent"), gateAmt = rawParam(proc, "arp_r_gate");
        const int pitch = (int)rawParam(proc, "arp_r_pitch"), mode = (int)rawParam(proc, "arp_mode");
        const bool on = rawParam(proc, "arp_on") > 0.5f;
        const float bw = r.getWidth() / 8.f;
        for (int i = 0; i < 8; ++i) {
            const uint32_t row = proc.engine.laneRows[0][7 - i].load(std::memory_order_relaxed);
            const int cc = (int)rawParam(proc, "arp_rule_cell");
            auto bit = [row, cc](int c) { return ((row >> ((cc + c + 16) % 16)) & 1u) != 0; };
            const bool live = bit(0), accent = bit(1), pitchBit = bit(-1), longGate = bit(2);
            const float lvl = row == 0 ? (i * 37 % 7) / 7.f * 0.5f + 0.5f : (accent ? 1.f : 1.f - 0.6f * acc);
            const float h = r.getHeight() * 0.72f * (0.3f + 0.7f * lvl);
            const float gw = juce::jlimit(0.15f, 1.f, gate * (row == 0 ? 1.f : longGate ? 1.f + gateAmt : 1.f - 0.75f * gateAmt));
            const auto b = juce::Rectangle<float>(r.getX() + i * bw + 2, r.getBottom() - h, juce::jmax(3.f, (bw - 4) * gw), h);
            const bool cur = i == 7 && step >= 0;
            g.setColour(cur ? col::pointer : col::value.withAlpha(on ? 0.85f : 0.35f)); g.fillRect(b);
            const bool ratchet = src == 0 || (src == 1 && live) || (src == 2 && !live) || (src == 3 && (i * 5 % 3) == 0);
            const int rr = row == 0 ? ((i % 3 == 0) ? reps : 1) : (ratchet ? reps : 1);
            for (int k = 1; k < rr && k < 6; ++k) { g.setColour(col::value.withAlpha(0.8f)); g.fillRect(b.getX(), b.getY() - 4.f * k - 2, b.getWidth(), 2.f); }
            if (pitch != 0 && pitchBit) { g.setColour(col::ether); g.fillEllipse(b.getCentreX() - 2.5f, r.getY() + 2.f, 5.f, 5.f); }
        }
        const bool usesRule = mode == 5 || src == 1 || src == 2 || acc > 0 || gateAmt > 0 || pitch != 0
                              || rawParam(proc, "arp_r_pan") > 0 || rawParam(proc, "arp_r_echo") > 0 || rawParam(proc, "arp_r_cutoff") != 0;
        if (usesRule) {
            g.setColour(col::muted); g.setFont(Fonts::get().value(10.f));
            g.drawText("Rule " + juce::String((int)rawParam(proc, "arp_rule")), r.reduced(5, 3), juce::Justification::topRight);
        }
    }
};

// ---------------------------------------------------------------- note repeats
// One bar per hit: height is the fading velocity, a lifted dot marks the pitch
// step, and hits the sequence (Wolfram or random) leaves out are drawn hollow.
class RepeatView : public Graph {
public:
    using Graph::Graph;
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        const int count = juce::jlimit(1, 16, (int)rawParam(proc, "rpt_count"));
        const float fade = rawParam(proc, "rpt_decay"), gate = rawParam(proc, "rpt_gate");
        const int pitch = (int)rawParam(proc, "rpt_pitch"), seq = (int)rawParam(proc, "rpt_seq");
        const bool on = rawParam(proc, "rpt_on") > 0.5f;
        const uint32_t mask = seq == 0 ? 0xffffffffu : proc.engine.repeatPattern.load(std::memory_order_relaxed);
        const float bw = r.getWidth() / (float)juce::jmax(4, count);
        for (int k = 0; k < count; ++k) {
            const float lvl = std::pow(1.f - fade * 0.85f, (float)k);
            const float h = r.getHeight() * 0.7f * lvl;
            const auto b = juce::Rectangle<float>(r.getX() + k * bw + 1.5f, r.getBottom() - h, juce::jmax(2.f, bw * gate - 3.f), h);
            const bool plays = ((mask >> k) & 1u) || k == count - 1;
            const auto c = (k == 0 ? col::pointer : col::value).withAlpha(on ? 0.9f : 0.35f);
            if (plays) { g.setColour(c); g.fillRect(b); }
            else { g.setColour(c.withAlpha(0.5f)); g.drawRect(b, 1.f); }
            if (pitch != 0) {
                const float py = r.getCentreY() - juce::jlimit(-1.f, 1.f, k * pitch / 24.f) * r.getHeight() * 0.4f - r.getHeight() * 0.2f;
                g.setColour(col::value.withAlpha(plays ? 0.9f : 0.3f)); g.fillEllipse(b.getCentreX() - 2.f, py - 2.f, 4.f, 4.f);
            }
        }
        if (seq == 1 || seq == 2) {
            g.setColour(col::muted); g.setFont(Fonts::get().value(10.f));
            const int rule = (int)rawParam(proc, "rpt_rule");
            g.drawText((seq == 2 ? "Rule " + juce::String(rule) + " inverse" : "Rule " + juce::String(rule)), r.reduced(5, 3), juce::Justification::topRight);
        } else if (seq == 3) {
            g.setColour(col::muted); g.setFont(Fonts::get().value(10.f));
            g.drawText("Random", r.reduced(5, 3), juce::Justification::topRight);
        }
    }
};

// ---------------------------------------------------------------- rule lanes
// A short description of well-known elementary rules, so the number means something.
inline juce::String ruleName(int rule) {
    switch (rule & 255) {
        case 0: return "silence"; case 4: return "still"; case 18: return "sparse triangles"; case 22: return "nested";
        case 26: return "lace"; case 30: return "chaos"; case 45: return "turbulence"; case 54: return "gliders";
        case 57: return "weave"; case 60: return "left fractal"; case 62: return "stripes"; case 73: return "cells";
        case 90: return "Sierpinski"; case 102: return "right fractal"; case 105: return "mirror fractal";
        case 106: return "drift"; case 110: return "universal"; case 122: return "shards"; case 126: return "nested lace";
        case 129: return "inverse lace"; case 146: return "sparse fractal"; case 150: return "XOR fractal";
        case 154: return "braid"; case 169: return "rain"; case 184: return "traffic"; case 225: return "dense chaos";
        default: return {};
    }
}

// The rule's eight neighbourhoods (111 ... 000) with the cell each one makes; click to flip.
class RuleGlyph : public juce::Component, public juce::SettableTooltipClient {
public:
    RuleGlyph(KazgrunProcessor& p, const juce::String& id)
        : prm(param(p, id)), att(prm, [this](float v) { setRule(juce::roundToInt(v)); }, nullptr) {
        setSize(8 * kCell * 3 + 9 * 5, 28);
        setTooltip("Click a pattern to flip the cell it makes");
        att.sendInitialUpdate();
    }
    static constexpr int kCell = 6;
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, 7.f);
        g.setColour(col::border); g.drawRoundedRectangle(r, 7.f, 1.f);
        const float pw = kCell * 3.f, gap = (r.getWidth() - 8 * pw) / 9.f, y0 = r.getCentreY() - kCell - 1.5f;
        for (int i = 0; i < 8; ++i) {
            const int pattern = 7 - i;
            const float x = r.getX() + gap + i * (pw + gap);
            for (int c = 0; c < 3; ++c) {
                const bool on = (pattern >> (2 - c)) & 1;
                const auto b = juce::Rectangle<float>(x + c * kCell, y0, kCell - 1.f, kCell - 1.f);
                if (on) { g.setColour(col::text.withAlpha(0.8f)); g.fillRect(b); }
                else { g.setColour(col::muted.withAlpha(0.5f)); g.drawRect(b, 1.f); }
            }
            const bool out = (rule >> pattern) & 1;
            const auto o = juce::Rectangle<float>(x + kCell, y0 + kCell + 3.f, kCell - 1.f, kCell - 1.f);
            if (out) { g.setColour(col::value); g.fillRect(o); }
            else { g.setColour(col::value.withAlpha(0.45f)); g.drawRect(o, 1.f); }
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const float w = (float)getWidth() / 8.f;
        const int i = juce::jlimit(0, 7, (int)(e.x / w));
        att.setValueAsCompleteGesture((float)(rule ^ (1 << (7 - i))));
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        att.setValueAsCompleteGesture((float)((rule + (w.deltaY > 0 ? 1 : 255)) & 255));
    }
private:
    void setRule(int r) {
        rule = r & 255;
        const auto n = ruleName(rule);
        setName("Rule " + juce::String(rule) + (n.isNotEmpty() ? juce::String::fromUTF8(" \xc2\xb7 ") + n : juce::String()));
        repaint();
        if (auto* parent = getParentComponent()) parent->repaint(getBounds().translated(0, -20).withHeight(20).withWidth(getWidth() + 40));
    }
    juce::RangedAudioParameter& prm;
    juce::ParameterAttachment att;
    int rule = 30;
};

// The lane's last 16 generations (newest at the bottom) with the cells that drive
// each target marked: hit, accent, pitch, gate, echo.
class LaneView : public Graph {
public:
    LaneView(KazgrunProcessor& p, int l) : Graph(p), lane(l) {}
    void paint(juce::Graphics& g) override {
        drawGraphWell(g, getLocalBounds().toFloat(), 1, 1);
        const auto r = getLocalBounds().toFloat().reduced(5.f);
        const float cw = r.getWidth() / 16.f, ch = r.getHeight() / 16.f;
        const int cc = (int)rawParam(proc, lane == 0 ? "arp_rule_cell" : "rpt_rule_cell");
        static const int offs[5] = { 0, 1, -1, 2, 3 };   // hit, accent, pitch, gate, echo
        for (int k = 0; k < 5; ++k) {
            g.setColour((k == 0 ? col::value : col::ether).withAlpha(k == 0 ? 0.16f : 0.08f));
            g.fillRect(r.getX() + ((cc + offs[k] + 16) % 16) * cw, r.getY(), cw, r.getHeight());
        }
        for (int row = 0; row < 16; ++row) {
            const uint32_t bits = proc.engine.laneRows[lane][15 - row].load(std::memory_order_relaxed);
            for (int c = 0; c < 16; ++c) {
                if (!((bits >> c) & 1u)) continue;
                const bool tapCol = c == cc;
                g.setColour((tapCol ? col::value : col::text).withAlpha(row == 15 ? 1.f : 0.35f + 0.04f * row));
                g.fillRect(r.getX() + c * cw + 0.5f, r.getY() + row * ch + 0.5f, cw - 1.f, ch - 1.f);
            }
        }
    }
private:
    int lane;
};

// A graph with the rule lane beside it.
class WithLane : public juce::Component {
public:
    WithLane(juce::Component& main, juce::Component& lane) : a(main), b(lane) { addAndMakeVisible(a); addAndMakeVisible(b); }
    void resized() override { auto r = getLocalBounds(); b.setBounds(r.removeFromRight(r.getHeight() + 10)); r.removeFromRight(10); a.setBounds(r); }
private:
    juce::Component &a, &b;
};

// ---------------------------------------------------------------- Rule tone
// The newest voice's rule tone: its last rows (newest at the bottom) beside the
// cycle of sound the current row makes.
class RuleToneView : public Graph {
public:
    using Graph::Graph;
    bool showWave = true;
    void paint(juce::Graphics& g) override {
        drawGraphWell(g, getLocalBounds().toFloat(), 1, 1);
        auto r = getLocalBounds().toFloat().reduced(5.f);
        const int width = juce::jlimit(8, 32, proc.engine.toneWidth.load(std::memory_order_relaxed));
        auto grid = showWave ? r.removeFromLeft(juce::jmin(r.getWidth() * 0.5f, r.getHeight() * 1.6f)) : r;
        const float cw = grid.getWidth() / width, ch = grid.getHeight() / 16.f;
        bool any = false;
        for (int row = 0; row < 16; ++row) {
            const uint32_t bits = proc.engine.toneRows[15 - row].load(std::memory_order_relaxed);
            any |= bits != 0;
            for (int c = 0; c < width; ++c) {
                if (!((bits >> c) & 1u)) continue;
                g.setColour(col::value.withAlpha(row == 15 ? 1.f : 0.25f + 0.045f * row));
                g.fillRect(grid.getX() + c * cw + 0.5f, grid.getY() + row * ch + 0.5f, juce::jmax(1.f, cw - 1.f), juce::jmax(1.f, ch - 1.f));
            }
        }
        if (!any) {   // nothing played yet: show the rule from a single cell
            const int rule = (int)rawParam(proc, "rt_rule");
            uint32_t c = 1u << (width / 2); const uint32_t m = width >= 32 ? 0xffffffffu : ((1u << width) - 1u);
            for (int row = 0; row < 16; ++row) {
                for (int k = 0; k < width; ++k) if ((c >> k) & 1u) { g.setColour(col::value.withAlpha(0.45f)); g.fillRect(grid.getX() + k * cw + 0.5f, grid.getY() + row * ch + 0.5f, juce::jmax(1.f, cw - 1.f), juce::jmax(1.f, ch - 1.f)); }
                const uint32_t L = ((c << 1) | (c >> (width - 1))) & m, R = ((c >> 1) | (c << (width - 1))) & m; uint32_t n = 0;
                for (int p = 0; p < 8; ++p) if (rule & (1 << p)) n |= ((p & 4) ? L : ~L) & ((p & 2) ? c : ~c) & ((p & 1) ? R : ~R);
                c = n & m; if (!c) c = 1u << (width / 2);
            }
        }
        if (!showWave) return;
        r.removeFromLeft(10.f);
        g.setColour(col::graphEdge); g.drawHorizontalLine((int)r.getCentreY(), r.getX(), r.getRight());
        juce::Path p;
        for (int i = 0; i <= 64; ++i) {
            const float v = proc.engine.toneWave[i % 64].load(std::memory_order_relaxed);
            const float x = r.getX() + r.getWidth() * i / 64.f, y = r.getCentreY() - v * r.getHeight() * 0.45f;
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        g.setColour(col::value); g.strokePath(p, juce::PathStrokeType(1.6f));
        g.setColour(col::muted); g.setFont(Fonts::get().value(10.f));
        const int rule = (int)rawParam(proc, "rt_rule");
        g.drawText("Rule " + juce::String(rule) + "  " + kz::ruleClassName(kz::ruleClass(rule)), r.reduced(2, 1), juce::Justification::topRight);
    }
};

// ---------------------------------------------------------------- Wolfram tablet
class WolframTablet : public Graph {
public:
    WolframTablet(KazgrunProcessor& p, int u) : Graph(p), unit(u) {}
    void setRows(const uint64_t* r) { for (int i = 0; i < 16; ++i) rows[i] = r[i]; }
    void paint(juce::Graphics& g) override {
        drawGraphWell(g, getLocalBounds().toFloat(), 1, 1);
        const auto r = getLocalBounds().toFloat().reduced(5.f);
        const int width = juce::jlimit(8, 64, (int)rawParam(proc, unit == 0 ? "ca1_width" : "ca2_width"));
        const float cw = r.getWidth() / width, ch = r.getHeight() / 16.f;
        for (int row = 0; row < 16; ++row) {
            const uint64_t bits = rows[15 - row];
            for (int c = 0; c < width; ++c) {
                if (!((bits >> c) & 1ull)) continue;
                const float x = r.getX() + c * cw, y = r.getY() + row * ch;
                juce::Path t; t.addTriangle(x, y, x + cw * 0.9f, y, x + cw * 0.45f, y + ch * 0.9f);
                g.setColour(col::value.withAlpha(0.3f + 0.045f * row));
                g.fillPath(t);
            }
        }
    }
private:
    int unit;
    uint64_t rows[16] {};
};

// ---------------------------------------------------------------- small effect graphs
class FxGraph : public Graph {
public:
    FxGraph(KazgrunProcessor& p, int t) : Graph(p), type(t) {}
    void paint(juce::Graphics& g) override {
        well(g);
        const auto r = inner();
        juce::Path p;
        auto X = [&](float x) { return r.getX() + x * r.getWidth(); };
        auto Y = [&](float y) { return r.getBottom() - y * r.getHeight(); };
        const int N = 80;
        switch (type) {
            case 0: {   // forge: drive transfer curve
                const float d = 1.f + 8.f * rawParam(proc, "forge_drive");
                for (int i = 0; i <= N; ++i) { const float x = i / (float)N * 2 - 1; const float y = std::tanh(x * d) / std::tanh(d);
                    if (i == 0) p.startNewSubPath(X(i / (float)N), Y(0.5f + 0.45f * y)); else p.lineTo(X(i / (float)N), Y(0.5f + 0.45f * y)); }
                break;
            }
            case 1: {   // choir: detuned voices
                const float depth = rawParam(proc, "choir_depth");
                for (int v = 0; v < 2; ++v)
                    for (int i = 0; i <= N; ++i) { const float x = i / (float)N; const float y = 0.5f + 0.42f * std::sin((x * (3.f + v * depth * 1.5f) + v * 0.2f) * juce::MathConstants<float>::twoPi);
                        if (i == 0) p.startNewSubPath(X(x), Y(y)); else p.lineTo(X(x), Y(y)); }
                drawCurve(g, r, p, col::value, false, 1.6f); return;
            }
            case 2: {   // echo: decaying taps
                const float fb = rawParam(proc, "echo_fb");
                float a = 1.f;
                for (int k = 0; k < 7; ++k) { g.setColour(col::value.withAlpha(0.9f)); g.fillRect(X(k / 7.f) + 1, Y(a * 0.92f), r.getWidth() / 7.f - 4, a * 0.92f * r.getHeight()); a *= juce::jmax(0.15f, fb); }
                return;
            }
            case 3: {   // hall: decay curve
                const float dec = rawParam(proc, "hall_decay");
                for (int i = 0; i <= N; ++i) { const float x = i / (float)N; const float y = std::exp(-x * 6.f / juce::jmax(0.3f, dec * 0.5f));
                    if (i == 0) p.startNewSubPath(X(x), Y(y * 0.92f)); else p.lineTo(X(x), Y(y * 0.92f)); }
                break;
            }
            case 4: {   // tilt: spectral slope
                const float t = rawParam(proc, "tilt_tilt");
                p.startNewSubPath(X(0), Y(0.5f - t * 0.4f)); p.lineTo(X(1), Y(0.5f + t * 0.4f));
                break;
            }
            default: {  // seal: limiter transfer with ceiling
                const float ceil = juce::Decibels::decibelsToGain(rawParam(proc, "seal_ceiling"));
                p.startNewSubPath(X(0), Y(0)); p.lineTo(X(0.75f * ceil), Y(0.75f * ceil)); p.lineTo(X(1), Y(0.78f * ceil));
                g.setColour(col::carnelian.withAlpha(0.8f));
                const float dd[] = { 3.f, 3.f }; juce::Path line, dashed; line.startNewSubPath(X(0), Y(0.75f * ceil)); line.lineTo(X(1), Y(0.75f * ceil));
                juce::PathStrokeType(1.f).createDashedStroke(dashed, line, dd, 2); g.fillPath(dashed);
            }
        }
        drawCurve(g, r, p, col::value, type == 3);
    }
private:
    int type;
};

// ---------------------------------------------------------------- output meter
class Meter : public juce::Component {
public:
    void setLevel(float v) { level = v; }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat();
        const int n = 6; const float bw = r.getWidth() / n;
        const float db = 20.f * std::log10(juce::jmax(1e-5f, level));
        for (int i = 0; i < n; ++i) {
            const float th = -48.f + i * 9.f;
            const float h = r.getHeight() * (0.3f + 0.7f * i / (n - 1));
            g.setColour(db > th ? (i == n - 1 ? col::carnelian : col::value) : col::track);
            g.fillRoundedRectangle(r.getX() + i * bw + 1, r.getBottom() - h, bw - 2, h, 1.f);
        }
    }
private:
    float level = 0;
};

} // namespace kzui
