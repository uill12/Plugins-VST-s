#include "PluginEditor.h"
#if KZ_STANDALONE_HOLDER
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace kzui;

namespace {
constexpr int kW = 1600, kH = 1000;
constexpr float kMainR = 20.f, kPopR = 16.f;
const juce::String dot = juce::String::fromUTF8(" \xc2\xb7 ");

// Short caption from a parameter name: "LFO 1 sync" -> "Sync", "Grain table" -> "Table".
juce::String caption(const juce::String& id) {
    juce::String n;
    for (int i = 0; i < kz::NUM_PARAMS; ++i) if (id == kz::paramInfo(i).id) n = kz::paramInfo(i).name;
    for (auto* pre : { "Rule tone ", "LFO 1 ", "LFO 2 ", "LFO 3 ", "Wolfram 1 ", "Wolfram 2 ", "Gold ", "Lapis ", "Grain ", "Arp ", "Filter ", "Echo ", "Choir ", "Carnelian " })
        if (n.startsWith(pre)) n = n.substring((int)std::strlen(pre));
    return n.substring(0, 1).toUpperCase() + n.substring(1);
}

// Wolfram class of a preset, short form.
juce::String classShort(int c) { static const char* n[5] = { "", "I uniform", "II periodic", "III chaotic", "IV complex" }; return n[juce::jlimit(1, 4, c)]; }

// Core weights from the live parameters.
void liveWeights(KazgrunProcessor& p, float* w) { XYOrb::weights(rawParam(p, "mix_x"), rawParam(p, "mix_y"), w); }

float defaultOf(KazgrunProcessor& p, const char* id) { auto& rp = param(p, id); return rp.convertFrom0to1(rp.getDefaultValue()); }

const char* kEdgeIds[6] = { "edge_g2l_amt", "edge_g2c_amt", "edge_l2g_amt", "edge_l2c_amt", "edge_c2g_amt", "edge_c2l_amt" };

SigilData sigilForPreset(KazgrunProcessor& p, int index) {
    if (index >= (int)KazgrunProcessor::presets().size()) {   // user preset: a sigil from its name
        SigilData d; const auto h = (juce::uint32)p.presetInfo(index).name.hashCode();
        d.w[0] = 0.2f + (h & 7) / 10.f; d.w[1] = 0.2f + ((h >> 3) & 7) / 10.f; d.w[2] = 0.2f + ((h >> 6) & 7) / 10.f;
        const float s = d.w[0] + d.w[1] + d.w[2]; for (auto& w : d.w) w /= s;
        for (int e = 0; e < 6; ++e) d.edge[e] = ((h >> (9 + e)) & 1) ? 0.5f : 0.f;
        d.density = 0.4f; d.seed = (int)(h & 0xffff);
        return d;
    }
    const auto& pr = KazgrunProcessor::presets()[(size_t)index];
    auto value = [&](const char* id) {
        for (auto& [k, v] : pr.values) if (juce::String(k) == id) return v;
        return defaultOf(p, id);
    };
    SigilData d;
    XYOrb::weights(value("mix_x"), value("mix_y"), d.w);
    for (int e = 0; e < 6; ++e) d.edge[e] = value(kEdgeIds[e]);
    d.density = juce::jlimit(0.f, 1.f, value("carn_density") / param(p, "carn_density").getNormalisableRange().end * 1.5f);
    d.seed = index * 31 + 7;
    return d;
}

SigilData sigilLive(KazgrunProcessor& p) {
    SigilData d;
    liveWeights(p, d.w);
    for (int e = 0; e < 6; ++e) d.edge[e] = rawParam(p, kEdgeIds[e]);
    d.density = juce::jlimit(0.f, 1.f, rawParam(p, "carn_density") / param(p, "carn_density").getNormalisableRange().end * 1.5f);
    d.seed = p.currentPreset * 31 + 7;
    return d;
}

// A local (UI state) toggle pill.
class LocalToggle : public juce::Component {
public:
    LocalToggle(juce::String t, bool initial) : text(std::move(t)), on(initial) {}
    std::function<void(bool)> onChange;
    int preferredWidth() const { return (int)juce::GlyphArrangement::getStringWidth(Fonts::get().label(12.f), text) + 40; }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, r.getHeight() * 0.5f);
        g.setColour(on ? col::value.withAlpha(0.8f) : col::border); g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.f);
        const auto led = juce::Rectangle<float>(r.getX() + 9, r.getCentreY() - 6, 12, 12);
        g.setColour(on ? col::value : col::track); g.fillEllipse(led);
        g.setColour(col::text); g.setFont(Fonts::get().label(12.f));
        g.drawText(text, r.withTrimmedLeft(26).withTrimmedRight(8), juce::Justification::centred, false);
    }
    void mouseDown(const juce::MouseEvent&) override { on = !on; repaint(); if (onChange) onChange(on); }
    bool on;
private:
    juce::String text;
};

// Small checkbox row used by the preset browser filters.
struct Check { juce::String text; bool on = false; juce::Rectangle<float> area; };
void drawCheck(juce::Graphics& g, Check& c, juce::Rectangle<float> r) {
    c.area = r;
    const auto box = juce::Rectangle<float>(r.getX(), r.getCentreY() - 7, 14, 14);
    g.setColour(c.on ? col::value : col::field); g.fillRoundedRectangle(box, 3.f);
    g.setColour(c.on ? col::value : col::border); g.drawRoundedRectangle(box, 3.f, 1.f);
    if (c.on) {
        juce::Path t; t.startNewSubPath(box.getX() + 3, box.getCentreY()); t.lineTo(box.getX() + 6, box.getBottom() - 4); t.lineTo(box.getRight() - 3, box.getY() + 4);
        g.setColour(juce::Colour(0xff1a1209)); g.strokePath(t, juce::PathStrokeType(1.8f));
    }
    g.setColour(col::text); g.setFont(Fonts::get().label(12.f));
    g.drawText(c.text, r.withTrimmedLeft(22), juce::Justification::centredLeft);
}
} // namespace

namespace kzui {

// The standalone app's device manager, or nullptr inside a DAW.
inline juce::AudioDeviceManager* standaloneDevices() {
   #if KZ_STANDALONE_HOLDER
    if (juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_Standalone)
        if (auto* h = juce::StandalonePluginHolder::getInstance()) return &h->deviceManager;
   #endif
    return nullptr;
}

// Audio & MIDI body: driver type (Windows Audio, ASIO...), output device, rate,
// buffer and the MIDI controllers to listen to.
class DeviceBody : public juce::Component {
public:
    explicit DeviceBody(juce::AudioDeviceManager& dm) : sel(dm, 0, 0, 2, 2, true, false, true, false) {
        sel.setItemHeight(28);
        addAndMakeVisible(sel);
    }
    static constexpr int W = 540, H = 470;
    void resized() override { sel.setBounds(getLocalBounds()); }
private:
    juce::AudioDeviceSelectorComponent sel;
};

// ================================================================ Card
Card::Card(juce::String t, juce::String s, juce::Colour c, bool expandable) : title(std::move(t)), sigil(std::move(s)), colour(c) {
    if (expandable) {
        expand = std::make_unique<IconButton>("expand", "Open the full module");
        expand->onClick = [this] { if (onExpand) onExpand(); };
        addAndMakeVisible(*expand);
    }
}

void Card::showSet(int i) {
    visibleSet = juce::jlimit(0, (int)knobSets.size() - 1, i);
    for (size_t k = 0; k < knobSets.size(); ++k)
        for (auto* c : knobSets[k]) c->setVisible((int)k == visibleSet);
    resized();
}

void Card::paint(juce::Graphics& g) {
    drawCard(g, getLocalBounds().toFloat().reduced(0.5f));
    float x = 18.f;
    if (dragHandle) { drawSigil(g, "handle", { 12.f, 16.f, 20.f, 20.f }, col::bronze); x = 40.f; }
    else { drawSigil(g, sigil, { x, 16.f, 20.f, 20.f }, colour); x += 30.f; }
    g.setColour(juce::Colours::black.withAlpha(0.6f)); g.setFont(Fonts::get().title(13.f));
    g.drawText(title, juce::Rectangle<float>(x, 15.f, 300.f, 24.f), juce::Justification::centredLeft, false);
    g.setColour(col::title);
    g.drawText(title, juce::Rectangle<float>(x, 14.f, 300.f, 24.f), juce::Justification::centredLeft, false);
    g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
    for (auto& set : knobSets)
        for (auto* c : set)
            if (c->isVisible() && dynamic_cast<Knob*>(c) == nullptr && c->getName().isNotEmpty())
                g.drawText(c->getName(), c->getX(), c->getY() - 17, c->getWidth(), 14, juce::Justification::centredLeft, false);
    if (painter) painter(g);
}

void Card::resized() {
    int right = getWidth() - 14;
    if (expand) { expand->setBounds(right - 32, 10, 32, 32); right -= 40; }
    for (auto* h : header) {
        int w = h->getWidth() > 0 ? h->getWidth() : 80;
        if (auto* s = dynamic_cast<Segment*>(h)) w = s->preferredWidth();
        if (auto* t = dynamic_cast<Toggle*>(h)) w = t->preferredWidth();
        if (!h->isVisible()) { h->setBounds(right - w, 12, w, 28); continue; }
        h->setBounds(right - w, 12, w, 28);
        right -= w + 8;
    }
    if (layout) { layout(getLocalBounds()); return; }
    const int top = 54, bottom = getHeight() - 10;
    int x = 16;
    if (graph) { graph->setBounds(16, top + 2, graphWidth, bottom - top - 8); x = 16 + graphWidth + 8; }
    for (auto& set : knobSets) {
        if (set.empty()) continue;
        const int n = (int)set.size();
        const int cw = (getWidth() - x - 12) / juce::jmax(n, 3);
        for (int i = 0; i < n; ++i) {
            auto* k = set[(size_t)i];
            if (dynamic_cast<Knob*>(k) != nullptr) k->setBounds(x + i * cw, top, cw, Knob::cellHeight(kMainR));
            else k->setBounds(x + i * cw + 4, top + 22, cw - 8, 28);   // a dropdown or toggle in a knob slot
        }
    }
}

// ================================================================ Popup
Popup::Popup(KazgrunProcessor& p, juce::String k, juce::String t, juce::String s) : key(std::move(k)), proc(p), title(std::move(t)), sigil(std::move(s)) {
    close = std::make_unique<IconButton>("close", "Close");
    close->onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible(*close);
}

int Popup::itemWidth(juce::Component* c) {
    if (dynamic_cast<Knob*>(c)) return 56;
    if (auto* s = dynamic_cast<Segment*>(c)) return s->preferredWidth();
    if (auto* t = dynamic_cast<Toggle*>(c)) return t->preferredWidth();
    if (auto* t = dynamic_cast<LocalToggle*>(c)) return t->preferredWidth();
    if (dynamic_cast<Stepper*>(c)) return Stepper::kWidth;
    if (dynamic_cast<Dropdown*>(c)) return 120;
    return juce::jmax(60, c->getWidth());
}

namespace { constexpr int kLabelCol = 100, kMiniW = 120, kLineH = 86; }

int Popup::layoutRows(bool apply) {
    rowTops.clear(); rowHeights.clear();
    int y = 0;
    const int w = getWidth() > 0 ? getWidth() : maxW;
    for (auto& r : rows) {
        const int limit = w - 16 - (r.mini ? kMiniW + 12 : 0);
        int x = kLabelCol, line = 0;
        for (auto* c : r.items) {
            const int iw = itemWidth(c);
            if (x + iw > limit && x > kLabelCol) { x = kLabelCol; ++line; }
            if (apply) {
                const int ly = y + line * kLineH;
                if (dynamic_cast<Knob*>(c)) c->setBounds(x, ly + 2, iw, Knob::cellHeight(kPopR));
                else c->setBounds(x, ly + 26, iw, 28);
            }
            x += iw + 6;
        }
        const int h = (line + 1) * kLineH + 6;
        if (apply && r.mini) r.mini->setBounds(w - 16 - kMiniW, y + 14, kMiniW, 56);
        rowTops.push_back(y); rowHeights.push_back(h);
        y += h;
    }
    return y;
}

void Popup::fit() {
    int w = maxW, h = 58;
    if (body) { w = bodyW + 32; h += bodyH + 12; }
    setSize(w, 100);
    if (graph) h += graphH + 14;
    h += layoutRows(false);
    setSize(w, h + 8);
}

void Popup::resized() {
    close->setBounds(getWidth() - 46, 12, 32, 32);
    int right = getWidth() - 54;
    for (auto* c : header) { const int w = itemWidth(c); c->setBounds(right - w, 14, w, 28); right -= w + 8; }
    int y = 58;
    if (body) { body->setBounds(16, y, getWidth() - 32, bodyH); y += bodyH + 12; }
    if (graph) { graph->setBounds(16, y, getWidth() - 32, graphH); y += graphH + 14; }
    rowsTop = y;
    layoutRows(true);
    for (auto& r : rows) {
        for (auto* c : r.items) c->setTopLeftPosition(c->getX(), c->getY() + y);
        if (r.mini) r.mini->setTopLeftPosition(r.mini->getX(), r.mini->getY() + y);
    }
}

void Popup::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    const auto shape = leafPath(r.reduced(0.5f));
    g.setColour(juce::Colours::black.withAlpha(0.5f)); g.fillPath(leafPath(r.reduced(0.5f).translated(0, 6)));
    {
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(shape);
        if (backdrop.isValid()) g.drawImage(backdrop, r);
        g.setGradientFill(juce::ColourGradient(col::plate.brighter(0.06f).withAlpha(0.9f), 0, 0, col::plateLo.withAlpha(0.9f), 0, r.getBottom(), false));
        g.fillPath(shape);
    }
    g.setGradientFill(juce::ColourGradient(col::rim, 0, 0, col::bronze.darker(0.5f), r.getRight(), r.getBottom(), false));
    g.strokePath(shape, juce::PathStrokeType(1.4f));
    drawSigil(g, "handle", { 14.f, 18.f, 20.f, 20.f }, col::bronze);
    drawSigil(g, sigil, { 40.f, 18.f, 20.f, 20.f }, col::value);
    g.setColour(col::title); g.setFont(Fonts::get().title(14.f));
    g.drawText(title, juce::Rectangle<float>(70.f, 16.f, 320.f, 24.f), juce::Justification::centredLeft, false);
    for (size_t i = 0; i < rows.size() && i < rowTops.size(); ++i) {
        const auto& row = rows[i];
        const int y = rowsTop + rowTops[i];
        if (i > 0) { g.setColour(col::cardEdge.withAlpha(0.7f)); g.drawHorizontalLine(y - 3, 16.f, getWidth() - 16.f); }
        if (row.sigil.isNotEmpty()) drawSigil(g, row.sigil, { 16.f, y + 30.f, 18.f, 18.f }, col::value);
        g.setColour(col::title); g.setFont(Fonts::get().title(12.f));
        g.drawText(row.label, juce::Rectangle<float>(40.f, y + 28.f, 62.f, 22.f), juce::Justification::centredLeft, false);
        // captions for controls that are not knobs
        g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
        for (auto* c : row.items)
            if (dynamic_cast<Knob*>(c) == nullptr && c->getName().isNotEmpty())
                g.drawText(c->getName(), c->getX(), c->getY() - 17, c->getWidth() + 30, 14, juce::Justification::centredLeft, false);
    }
}

void Popup::mouseDown(const juce::MouseEvent& e) {
    draggingHeader = e.y < 52;
    if (draggingHeader) { dragger.startDraggingComponent(this, e); toFront(false); }
}
void Popup::mouseDrag(const juce::MouseEvent& e) { if (draggingHeader) dragger.dragComponent(this, e, nullptr); }
void Popup::mouseUp(const juce::MouseEvent&) { if (draggingHeader && onMoved) onMoved(); draggingHeader = false; }

// ================================================================ preset bar and header
class PresetBar : public juce::Component, public juce::SettableTooltipClient {
public:
    PresetBar(KazgrunProcessor& p) : proc(p) { setTooltip("Browse presets"); setRepaintsOnMouseActivity(true); }
    std::function<void()> onOpen;
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, 10.f);
        g.setColour(isMouseOver() ? col::rim : col::border); g.drawRoundedRectangle(r, 10.f, 1.f);
        drawPresetSigil(g, { r.getX() + 8, r.getY() + 3, r.getHeight() - 6, r.getHeight() - 6 }, sigilLive(proc));
        const auto pr = proc.presetInfo(proc.currentPreset);
        const juce::String fam = pr.user ? juce::String("User") : pr.category;
        const float x = r.getX() + r.getHeight() + 14;
        g.setColour(col::text); g.setFont(Fonts::get().label(15.f));
        g.drawText(pr.name, juce::Rectangle<float>(x, r.getY() + 4, r.getWidth() - x - 30, 20), juce::Justification::centredLeft);
        // family identity: accent, sigil, family name in its colour, plain type muted
        const auto fc = familyColour(fam);
        {
            juce::Graphics::ScopedSaveState s(g);
            juce::Path field; field.addRoundedRectangle(r, 10.f); g.reduceClipRegion(field);
            drawFamilyMotif(g, fam, r.withTrimmedLeft(r.getWidth() * 0.45f), 0.35f);
            g.setColour(fc); g.fillRect(r.withWidth(3.f));
        }
        drawFamilyGlyph(g, fam, juce::Rectangle<float>{ x, r.getY() + 24, 13, 13 }, fc);
        auto ff = Fonts::get().label(11.f);
        g.setColour(fc); g.setFont(ff);
        g.drawText(fam, juce::Rectangle<float>(x + 18, r.getY() + 23, 120, 15), juce::Justification::centredLeft);
        const float fw = juce::GlyphArrangement::getStringWidth(ff, fam);
        g.setColour(col::muted);
        g.drawText(dot + (pr.user ? pr.category : KazgrunProcessor::familyKind(fam)) + dot + classShort(pr.behaviour), juce::Rectangle<float>(x + 18 + fw, r.getY() + 23, r.getWidth() - x - fw - 50, 15), juce::Justification::centredLeft);
        drawSigil(g, "down", { r.getRight() - 30, r.getCentreY() - 8, 16, 16 }, col::value);
    }
    void mouseUp(const juce::MouseEvent&) override { if (onOpen) onOpen(); }
private:
    KazgrunProcessor& proc;
};

class MatrixButton : public juce::Component, public juce::SettableTooltipClient {
public:
    MatrixButton(KazgrunProcessor& p) : proc(p) { setTooltip("Open the mod matrix"); setRepaintsOnMouseActivity(true); }
    std::function<void()> onClick;
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, r.getHeight() * 0.5f);
        g.setColour(col::ether.withAlpha(isMouseOver() ? 1.f : 0.7f)); g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.2f);
        drawSigil(g, "matrix", { r.getX() + 14, r.getCentreY() - 9, 18, 18 }, col::ether);
        g.setColour(col::text); g.setFont(Fonts::get().label(13.f));
        g.drawText("Mod matrix" + dot + juce::String(usedSlots(proc)), r.withTrimmedLeft(40), juce::Justification::centredLeft);
    }
    void mouseUp(const juce::MouseEvent&) override { if (onClick) onClick(); }
private:
    KazgrunProcessor& proc;
};

class HeaderBar : public juce::Component {
public:
    HeaderBar(KazgrunProcessor& p, Content& c) : proc(p), content(c), preset(p), mode(p, "play_mode"), voices(p, "voices"),
          quality(p, "quality"), matrix(p), master(p, "master_gain", "Master", 16.f), prev("left", "Previous preset"),
          next("right", "Next preset"), gear("gear", "Settings: UI scale, motion, glide, drift, bend"),
          audio("audio", "Audio & MIDI: output device, driver (ASIO) and MIDI controllers") {
        for (juce::Component* k : std::initializer_list<juce::Component*> { &preset, &mode, &voices, &quality, &matrix, &master, &prev, &next, &gear, &meter }) addAndMakeVisible(k);
        if (juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_Standalone) addAndMakeVisible(audio);
        audio.onClick = [this] { content.togglePopup("audio"); };
        master.setInline(true);
        prev.onClick = [this] { proc.loadPreset(proc.currentPreset - 1); content.repaint(); };
        next.onClick = [this] { proc.loadPreset(proc.currentPreset + 1); content.repaint(); };
        preset.onOpen = [this] { content.togglePopup("presets"); };
        matrix.onClick = [this] { content.togglePopup("matrix"); };
        gear.onClick = [this] { content.togglePopup("settings"); };
    }
    void paint(juce::Graphics& g) override {
        drawCard(g, getLocalBounds().toFloat().reduced(0.5f));
        drawSigil(g, "merged", { 22.f, (getHeight() - 30) * 0.5f, 30.f, 30.f }, col::value, 1.6f);
        g.setColour(col::value); g.setFont(Fonts::get().title(25.f));
        g.drawText("KAZGRUN-DUR", 66, 0, 290, getHeight(), juce::Justification::centredLeft);
        g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
        g.drawText("Voices", voices.getX() - 50, 0, 46, getHeight(), juce::Justification::centredRight);
    }
    void resized() override {
        const int cy = getHeight() / 2;
        prev.setBounds(352, cy - 16, 32, 32);
        preset.setBounds(392, cy - 22, 300, 44);
        next.setBounds(700, cy - 16, 32, 32);
        int x = getWidth() - 14;
        auto place = [&](juce::Component& c, int w, int h) { x -= w; c.setBounds(x, cy - h / 2, w, h); x -= 12; };
        place(gear, 32, 32);
        if (audio.isVisible()) place(audio, 32, 32);
        place(meter, 34, 30);
        place(master, 110, 46);
        place(matrix, 168, 36);
        place(quality, quality.preferredWidth(), 30);
        place(voices, Stepper::kWidth, 30);
        x -= 48;
        place(mode, mode.preferredWidth(), 30);
    }
    void tick() {
        meter.setLevel(proc.engine.outputPeak.load(std::memory_order_relaxed)); meter.repaint();
        const int notes = proc.midiNotesIn.load(std::memory_order_relaxed);
        if (notes != lastNotes) { lastNotes = notes; lamp = 1.f; } else lamp = juce::jmax(0.f, lamp - 0.12f);
        repaint(midiLampArea().expanded(4).toNearestInt());
    }
    // MIDI activity lamp under the master meter: lights on every incoming note
    juce::Rectangle<float> midiLampArea() const { return { (float)meter.getX() - 2.f, (float)meter.getBottom() + 3.f, (float)meter.getWidth() + 4.f, 10.f }; }
    void paintOverChildren(juce::Graphics& g) override {
        const auto r = midiLampArea();
        const auto dotR = juce::Rectangle<float>(r.getX(), r.getY() + 2.f, 6.f, 6.f);
        g.setColour(lamp > 0.f ? col::value.withAlpha(0.35f + 0.65f * lamp) : col::graphEdge); g.fillEllipse(dotR);
        g.setColour(lamp > 0.f ? col::text : col::muted); g.setFont(Fonts::get().value(8.5f));
        g.drawText("MIDI", r.withTrimmedLeft(9.f), juce::Justification::centredLeft);
    }
    void slow() { preset.repaint(); matrix.repaint(); master.repaint(); }
private:
    int lastNotes = 0; float lamp = 0;
    KazgrunProcessor& proc;
    Content& content;
    PresetBar preset;
    Segment mode;
    Stepper voices;
    Segment quality;
    MatrixButton matrix;
    Knob master;
    IconButton prev, next, gear, audio;
    Meter meter;
};

// ================================================================ effects rack (six draggable FX cards)
class FxRack : public juce::Component {
public:
    explicit FxRack(KazgrunProcessor& p, std::function<void(int)> expandFx) : proc(p) {
        static const char* names[6] = { "FORGE", "CHOIR", "ECHO", "HALL", "TILT", "SEAL" };
        static const char* onIds[6] = { "forge_on", "choir_on", "echo_on", "hall_on", "tilt_on", "seal_on" };
        static const char* front[6][2][2] = {
            { { "forge_drive", "Drive" }, { "forge_mix", "Mix" } }, { { "choir_depth", "Depth" }, { "choir_mix", "Mix" } },
            { { "echo_time", "Time" }, { "echo_mix", "Mix" } }, { { "hall_decay", "Decay" }, { "hall_mix", "Mix" } },
            { { "tilt_tilt", "Tilt" }, { "tilt_highcut", "Hi cut" } }, { { "seal_ceiling", "Ceiling" }, { "seal_release", "Release" } } };
        for (int i = 0; i < 6; ++i) {
            auto c = std::make_unique<Card>(names[i], "fx", col::value);
            c->dragHandle = true;
            auto* on = c->add<Toggle>(p, onIds[i], "On");
            c->header = { on };
            auto* gph = c->add<FxGraph>(p, i);
            Knob* k[2] = { c->add<Knob>(p, front[i][0][0], front[i][0][1], kMainR), c->add<Knob>(p, front[i][1][0], front[i][1][1], kMainR) };
            Card* raw = c.get();
            c->layout = [raw, gph, k](juce::Rectangle<int> b) {
                gph->setBounds(14, 58, 74, b.getHeight() - 74);
                const int cw = (b.getWidth() - 96 - 8) / 2;
                for (int j = 0; j < 2; ++j) k[j]->setBounds(96 + j * cw, 54, cw, Knob::cellHeight(kMainR));
                juce::ignoreUnused(raw);
            };
            c->onExpand = [expandFx, i] { expandFx(i); };
            c->onHandle = [this, raw, i](const juce::MouseEvent& e, int phase) {
                if (phase == 0) { dragging = i; grabX = e.getEventRelativeTo(this).x - raw->getX(); raw->toFront(false); }
                else if (phase == 1) raw->setTopLeftPosition(juce::jlimit(0, getWidth() - slotWidth(), e.getEventRelativeTo(this).x - grabX), 0);
                else drop(*raw, i);
            };
            graphs.push_back(gph);
            addAndMakeVisible(*c);
            slots.push_back(std::move(c));
        }
    }
    void resized() override { placeSlots(); }
    void tick() {
        const int code = (int)rawParam(proc, "fx_order");
        if (code != lastCode && dragging < 0) { lastCode = code; placeSlots(); }
    }
    void slow() { for (auto& s : slots) s->repaint(); }
private:
    int slotWidth() const { return (getWidth() - 5 * 10) / 6; }
    void placeSlots() {
        int order[6]; kz::decodeOrder((int)rawParam(proc, "fx_order"), order);
        for (int pos = 0; pos < 6; ++pos) slots[(size_t)order[pos]]->setBounds(pos * (slotWidth() + 10), 0, slotWidth(), getHeight());
    }
    void drop(Card& c, int index) {
        dragging = -1;
        int order[6]; kz::decodeOrder((int)rawParam(proc, "fx_order"), order);
        const int newPos = juce::jlimit(0, 5, (c.getX() + slotWidth() / 2) / (slotWidth() + 10));
        std::vector<int> v(order, order + 6);
        v.erase(std::find(v.begin(), v.end(), index));
        v.insert(v.begin() + newPos, index);
        std::vector<int> rest { 0, 1, 2, 3, 4, 5 };
        static const int fact[6] = { 120, 24, 6, 2, 1, 1 };
        int code = 0;
        for (int i = 0; i < 6; ++i) {
            const auto it = std::find(rest.begin(), rest.end(), v[(size_t)i]);
            code += (int)(it - rest.begin()) * fact[i];
            rest.erase(it);
        }
        setParamPlain(proc, "fx_order", (float)code);
        lastCode = code;
        placeSlots();
    }
    KazgrunProcessor& proc;
    std::vector<std::unique_ptr<Card>> slots;
    std::vector<FxGraph*> graphs;
    int dragging = -1, grabX = 0, lastCode = -1;
};

// ================================================================ mod matrix body
class MatrixBody : public juce::Component {
public:
    explicit MatrixBody(KazgrunProcessor& p) : proc(p) {
        using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
        using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
        for (int n = 0; n < kz::kNumSlots; ++n) {
            const juce::String base = "mm" + juce::String(n + 1);
            auto& row = rows[(size_t)n];
            static const char* suffix[4] = { "_src", "_dest", "_via", "_curve" };
            for (int c = 0; c < 4; ++c) {
                auto* choice = dynamic_cast<juce::AudioParameterChoice*>(&param(p, base + suffix[c]));
                row.boxes[c].addItemList(choice->choices, 1);
                addAndMakeVisible(row.boxes[c]);
                row.boxAtt[c] = std::make_unique<CA>(p.apvts, base + suffix[c], row.boxes[c]);
            }
            row.amount.setSliderStyle(juce::Slider::LinearHorizontal);
            row.amount.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
            row.amount.setColour(juce::Slider::thumbColourId, col::ether);
            row.amount.setColour(juce::Slider::trackColourId, col::ether.withAlpha(0.6f));
            row.amount.setColour(juce::Slider::backgroundColourId, col::track);
            row.amount.setColour(juce::Slider::textBoxTextColourId, col::text);
            row.amount.setColour(juce::Slider::textBoxOutlineColourId, col::border);
            addAndMakeVisible(row.amount);
            row.amtAtt = std::make_unique<SA>(p.apvts, base + "_amt", row.amount);
        }
        const std::vector<std::pair<int, const char*>> tray {
            { kz::S_AMP_ENV, "Amp" }, { kz::S_ENV1, "Env 1" }, { kz::S_ENV2, "Env 2" }, { kz::S_LFO1, "LFO 1" }, { kz::S_LFO2, "LFO 2" },
            { kz::S_LFO3, "LFO 3" }, { kz::S_CA1_DENSITY, "Wolf 1" }, { kz::S_CA2_DENSITY, "Wolf 2" }, { kz::S_VELOCITY, "Velocity" },
            { kz::S_KEY, "Key" }, { kz::S_MOD_WHEEL, "Wheel" }, { kz::S_CHAN_AT, "Pressure" }, { kz::S_NOTE_RANDOM, "Random" },
            { kz::S_FOLLOW_GOLD, "Gold" }, { kz::S_FOLLOW_LAPIS, "Lapis" }, { kz::S_FOLLOW_CARN, "Carnelian" },
            { kz::S_MACRO1, "Macro 1" }, { kz::S_MACRO2, "Macro 2" }, { kz::S_MACRO3, "Macro 3" }, { kz::S_MACRO4, "Macro 4" } };
        for (auto& [s, n] : tray) { glyphs.push_back(std::make_unique<SourceGlyph>(s, n)); addAndMakeVisible(*glyphs.back()); }
    }
    static constexpr int W = 558, H = 560;
    void paint(juce::Graphics& g) override {
        g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
        const char* heads[5] = { "Source", "Destination", "Via", "Curve", "Amount" };
        for (int c = 0; c < 5; ++c) g.drawText(heads[c], colX[c], 0, 140, 16, juce::Justification::centredLeft);
        g.setFont(Fonts::get().value(12.f));
        for (int n = 0; n < kz::kNumSlots; ++n) {
            const bool used = rawParam(proc, "mm" + juce::String(n + 1) + "_src") > 0.5f;
            g.setColour(used ? col::ether : col::muted);
            g.drawText(juce::String(n + 1), 0, rowY(n), 24, 24, juce::Justification::centredLeft);
        }
        g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
        g.drawText("Sources: drag one onto any knob on the page", 0, trayY() - 22, 400, 16, juce::Justification::centredLeft);
    }
    void resized() override {
        const int w = getWidth();
        colX[0] = 28; colX[1] = 28 + (w - 28) * 22 / 100; colX[2] = 28 + (w - 28) * 50 / 100; colX[3] = 28 + (w - 28) * 64 / 100; colX[4] = 28 + (w - 28) * 77 / 100;
        for (int n = 0; n < kz::kNumSlots; ++n) {
            auto& row = rows[(size_t)n];
            for (int c = 0; c < 4; ++c) row.boxes[c].setBounds(colX[c], rowY(n), colX[c + 1] - colX[c] - 8, 23);
            row.amount.setBounds(colX[4], rowY(n), w - colX[4], 23);
        }
        int x = 0, y = trayY();
        for (auto& gph : glyphs) {
            const int gw = gph->preferredWidth();
            if (x + gw > w) { x = 0; y += 34; }
            gph->setBounds(x, y, gw, 28); x += gw + 8;
        }
    }
private:
    int rowY(int n) const { return 20 + n * 26; }
    int trayY() const { return rowY(kz::kNumSlots) + 30; }
    struct RowCtl {
        juce::ComboBox boxes[4];
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> boxAtt[4];
        juce::Slider amount;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amtAtt;
    };
    KazgrunProcessor& proc;
    std::array<RowCtl, kz::kNumSlots> rows;
    std::vector<std::unique_ptr<SourceGlyph>> glyphs;
    int colX[5] {};
};

// ================================================================ preset browser body
// Left: the 18 families (sigil, name, plain type). Top: search and filter chips.
// Right: preset tiles grouped by family, scrolled with the mouse wheel.
class PresetBrowser : public juce::Component {
public:
    PresetBrowser(KazgrunProcessor& p, std::function<void()> changed) : proc(p), onChanged(std::move(changed)) {
        search.setTextToShowWhenEmpty("Search names, categories or classes", col::muted);
        search.setFont(Fonts::get().label(13.f));
        search.setIndents(34, 8);
        search.onTextChange = [this] { scroll = 0; repaint(); };
        addAndMakeVisible(search);
        for (auto* n : { "Uniform", "Periodic", "Chaotic", "Complex" }) character.push_back({ n });
        favOnly.text = "";
        // saving: the same sound state the host keeps, written once per name
        saveName.setTextToShowWhenEmpty("Name this sound", col::muted);
        saveName.setFont(Fonts::get().label(12.f));
        saveName.setIndents(8, 6);
        saveName.onReturnKey = [this] { save(); };
        addAndMakeVisible(saveName);
        int id = 1; for (auto& f : KazgrunProcessor::families()) saveCat.addItem(f, id++);
        saveCat.setSelectedId(juce::jmax(1, KazgrunProcessor::families().indexOf(proc.presetInfo(proc.currentPreset).category) + 1), juce::dontSendNotification);
        addAndMakeVisible(saveCat);
        saveBtn.setButtonText("Save");
        saveBtn.onClick = [this] { save(); };
        addAndMakeVisible(saveBtn);
        // open on all sounds, scrolled to the loaded preset's category
        revealCurrent = true;
    }
    static constexpr int W = 558, H = 600;
    static constexpr float listW = 168, top = 80, tileGap = 8, tileH = 118, headH = 30;
    void resized() override {
        search.setBounds(0, 0, getWidth(), 32);
        const int y0 = getHeight() - 150;
        saveName.setBounds(0, y0 + 22, (int)listW, 28);
        saveCat.setBounds(0, y0 + 56, (int)listW - 64, 28);
        saveBtn.setBounds((int)listW - 58, y0 + 56, 58, 28);
    }
    void paintOverChildren(juce::Graphics& g) override { drawSigil(g, "search", { (float)search.getX() + 10, 8.f, 16.f, 16.f }, col::muted); }

    void paint(juce::Graphics& g) override {
        paintChips(g);
        paintFamilies(g);
        paintTiles(g);
        // save box under the category list
        const float y0 = (float)getHeight() - 150;
        g.setColour(col::value); g.setFont(Fonts::get().title(11.5f));
        g.drawText("SAVE SOUND", juce::Rectangle<float>(0, y0, listW, 18), juce::Justification::centredLeft);
        g.setColour(status.startsWith("Saved") ? col::ether : col::muted); g.setFont(Fonts::get().label(11.f));
        g.drawFittedText(status, juce::Rectangle<int>(0, (int)y0 + 88, (int)listW, 58), juce::Justification::topLeft, 4);
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        if (e.position.x < tilesX()) return;
        scroll = juce::jlimit(0.f, maxScroll(), scroll - w.deltaY * 260.f);
        repaint();
    }
    void mouseDown(const juce::MouseEvent& e) override {
        for (auto& c : chips) if (c.area.contains(e.position)) { *c.flag = !*c.flag; scroll = 0; repaint(); return; }
        for (int i = 0; i < famRows.size(); ++i) if (famRows[i].contains(e.position)) { family = i; scroll = 0; repaint(); return; }
        if (e.position.y < top || e.position.x < tilesX()) return;
        for (auto& t : tiles) {
            const auto info = proc.presetInfo(t.index);
            if (t.star.expanded(4).contains(e.position)) {
                if (proc.favourites.contains(info.name)) proc.favourites.removeString(info.name); else proc.favourites.add(info.name);
                repaint(); return;
            }
            if (!t.area.contains(e.position)) continue;
            if (e.mods.isPopupMenu() && info.user) {
                juce::PopupMenu m;
                m.addSectionHeader(info.name);
                m.addItem(1, "Delete (moves the file to the bin)");
                const int idx = t.index;
                m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, idx](int r) {
                    if (r == 1) { proc.deleteUserPreset(idx); status = "Deleted."; repaint(); if (onChanged) onChanged(); }
                });
                return;
            }
            proc.loadPreset(t.index); repaint(); if (onChanged) onChanged(); return;
        }
    }
private:
    struct Chip { juce::Rectangle<float> area; bool* flag; };
    struct Tile { juce::Rectangle<float> area, star; int index; };
    struct Item { bool header; int index; juce::String family; juce::Rectangle<float> r; };   // r in content space

    void save() {
        const auto cat = KazgrunProcessor::families()[juce::jmax(0, saveCat.getSelectedId() - 1)];
        const auto err = proc.saveUserPreset(saveName.getText(), cat);
        status = err.isEmpty() ? "Saved as " + saveName.getText().trim() + " in User. Saving the same name again replaces it." : err;
        if (err.isEmpty()) { family = KazgrunProcessor::families().size() + 1; revealCurrent = true; if (onChanged) onChanged(); }
        repaint();
    }
    static juce::String groupOf(const KazgrunProcessor::PresetInfo& in) { return in.user ? juce::String("User") : in.category; }
    juce::StringArray groups() const { auto g = KazgrunProcessor::families(); g.add("User"); return g; }

    float tilesX() const { return listW + 12; }
    float tileW() const { return (getWidth() - tilesX() - 10 - 2 * tileGap) / 3.f; }

    void paintChips(juce::Graphics& g) {
        chips.clear();
        auto f = Fonts::get().label(11.5f);
        float x = 0; const float y = 42, h = 26;
        auto chip = [&](const juce::String& text, bool& flag, std::function<void(juce::Rectangle<float>)> icon = {}) {
            const float iw = icon ? (text.isEmpty() ? 8.f : 18.f) : 0.f;
            const float w = text.isEmpty() ? h + 4.f : juce::GlyphArrangement::getStringWidth(f, text) + 20.f + iw;
            const auto r = juce::Rectangle<float>(x, y, w, h);
            if (flag) { g.setColour(col::value); g.fillRoundedRectangle(r, h * 0.5f); } else fillField(g, r, h * 0.5f);
            g.setColour(flag ? col::value : col::border); g.drawRoundedRectangle(r.reduced(0.5f), h * 0.5f, 1.f);
            if (icon) icon(text.isEmpty() ? r.withSizeKeepingCentre(14, 14) : juce::Rectangle<float>(x + 9, y + 6, 14, 14));
            g.setColour(flag ? juce::Colour(0xff15130a) : col::text); g.setFont(f);
            g.drawText(text, r.withTrimmedLeft(iw), juce::Justification::centred);
            chips.push_back({ r, &flag }); x += w + 6;
        };
        // Wolfram's four classes of behaviour, each with a glyph of a rule from that class
        static const int classRule[4] = { 4, 57, 30, 110 };
        for (size_t k = 0; k < character.size(); ++k)
            chip(character[k].text, character[k].on, [&, k](juce::Rectangle<float> r) {
                uint64_t row = 1ull << 4;
                for (int yy = 0; yy < 5; ++yy) {
                    for (int xx = 0; xx < 9; ++xx) if ((row >> xx) & 1ull) { g.setColour(character[k].on ? juce::Colour(0xff15130a) : col::value); g.fillRect(r.getX() + xx * 1.6f, r.getY() + 2 + yy * 2.f, 1.3f, 1.6f); }
                    row = caStep(row, classRule[k], 9); if (!row) row = 1ull << 4;
                }
            });
        x += 6;
        chip(favOnly.text, favOnly.on, [&](juce::Rectangle<float> r) { drawSigil(g, "star", r, favOnly.on ? juce::Colour(0xff15130a) : col::value); });
        // core balance: a core-coloured sigil per chip, "heavy" meaning weight of 45% or more
        x = getWidth() - 3 * 34.f + 6;
        static const char* sig[3] = { "gold", "lapis", "carnelian" };
        for (int k = 0; k < 3; ++k) {
            const auto r = juce::Rectangle<float>(x, y, 28, h);
            if (heavy[k]) { g.setColour(col::core(k).withAlpha(0.3f)); g.fillRoundedRectangle(r, h * 0.5f); } else fillField(g, r, h * 0.5f);
            g.setColour(heavy[k] ? col::core(k) : col::border); g.drawRoundedRectangle(r.reduced(0.5f), h * 0.5f, 1.f);
            drawSigil(g, sig[k], r.withSizeKeepingCentre(15, 15), col::core(k), 1.3f);
            chips.push_back({ r, &heavy[k] }); x += 34;
        }
    }

    void paintFamilies(juce::Graphics& g) {
        famRows.clearQuick();
        const auto fams = groups();
        const float rowH = 26;
        float y = top;
        for (int i = 0; i <= fams.size(); ++i) {
            const auto r = juce::Rectangle<float>(0, y, listW, rowH - 2);
            const bool on = family == i;
            const juce::String fam = i == 0 ? juce::String() : fams[i - 1];
            const auto c = i == 0 ? col::value : familyColour(fam);
            if (on) {
                g.setColour(c.withAlpha(0.16f)); g.fillRoundedRectangle(r, 6.f);
                g.setColour(c); g.fillRoundedRectangle(r.withWidth(3.f), 1.5f);
            }
            if (i == 0) {
                drawSigil(g, "merged", { 9, y + 4, 16, 16 }, col::value, 1.2f);
                g.setColour(on ? col::text : col::muted); g.setFont(Fonts::get().label(12.f));
                g.drawText("All sounds", juce::Rectangle<float>(32, y, listW - 34, rowH - 2), juce::Justification::centredLeft);
            } else {
                drawFamilyGlyph(g, fam, juce::Rectangle<float>{ 9, y + 6, 16, 12 }, c);
                auto nf = Fonts::get().label(12.f);
                g.setColour(on ? col::text : col::text.withAlpha(0.85f)); g.setFont(nf);
                g.drawText(fam, juce::Rectangle<float>(32, y, listW - 34, rowH - 2), juce::Justification::centredLeft);
                const float nw = juce::GlyphArrangement::getStringWidth(nf, fam);
                g.setColour(col::muted.withAlpha(0.8f)); g.setFont(Fonts::get().label(10.5f));
                g.drawText(KazgrunProcessor::familyKind(fam), juce::Rectangle<float>(32 + nw + 6, y, listW - 40 - nw, rowH - 2), juce::Justification::centredLeft);
            }
            famRows.add(r); y += rowH;
        }
        g.setColour(col::graphEdge); g.drawVerticalLine((int)listW + 5, top, (float)getHeight());
    }

    std::vector<Item> layoutItems() {
        std::vector<Item> items;
        const float tw = tileW();
        float y = 0; int col = 0;
        for (auto& grp : groups()) {
            bool first = true;
            for (int i = 0; i < proc.numPresets(); ++i) {
                const auto in = proc.presetInfo(i);
                if (groupOf(in) != grp || !matches(i, in)) continue;
                if (first) {
                    if (col != 0) { y += tileH + tileGap; col = 0; }
                    items.push_back({ true, i, grp, { 0, y, 3 * tw + 2 * tileGap, headH } });
                    y += headH; first = false;
                }
                items.push_back({ false, i, grp, { col * (tw + tileGap), y, tw, tileH } });
                if (++col == 3) { col = 0; y += tileH + tileGap; }
            }
        }
        contentH = y + (col != 0 ? tileH + tileGap : 0);
        return items;
    }
    float maxScroll() const { return juce::jmax(0.f, contentH - (getHeight() - top)); }

    void paintTiles(juce::Graphics& g) {
        tiles.clear();
        const auto items = layoutItems();
        if (revealCurrent) {
            revealCurrent = false;
            for (auto& it : items) if (!it.header && it.index == proc.currentPreset) scroll = juce::jlimit(0.f, maxScroll(), it.r.getY() - headH);
        }
        scroll = juce::jlimit(0.f, maxScroll(), scroll);
        const float x0 = tilesX(), viewH = getHeight() - top;
        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(juce::Rectangle<int>((int)x0, (int)top, getWidth() - (int)x0, (int)viewH));
        for (auto& it : items) {
            const auto r = it.r.translated(x0, top - scroll);
            if (r.getBottom() < top || r.getY() > getHeight()) continue;
            const auto fc = familyColour(it.family);
            if (it.header) {
                drawFamilyGlyph(g, it.family, juce::Rectangle<float>{ r.getX(), r.getY() + 8, 16, 12 }, fc);
                auto hf = Fonts::get().title(12.5f);
                g.setColour(fc); g.setFont(hf);
                g.drawText(it.family.toUpperCase(), juce::Rectangle<float>(r.getX() + 24, r.getY() + 4, 200, 20), juce::Justification::centredLeft);
                const float nw = juce::GlyphArrangement::getStringWidth(hf, it.family.toUpperCase());
                g.setColour(col::muted); g.setFont(Fonts::get().label(11.5f));
                g.drawText(KazgrunProcessor::familyKind(it.family) + dot + "rule " + juce::String(familyStyle(it.family).rule),
                           juce::Rectangle<float>(r.getX() + 32 + nw, r.getY() + 4, 260, 20), juce::Justification::centredLeft);
                g.setColour(fc.withAlpha(0.35f)); g.fillRect(r.getX(), r.getBottom() - 5, r.getWidth(), 1.f);
                continue;
            }
            const int i = it.index;
            const auto info = proc.presetInfo(i);
            const bool cur = i == proc.currentPreset;
            juce::Path shape; shape.addRoundedRectangle(r, 8.f);
            g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 2.f), 8.f);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff141710), r.getX(), r.getY(), col::graphBg, r.getX(), r.getBottom(), false));
            g.fillPath(shape);
            {
                juce::Graphics::ScopedSaveState inner(g);
                g.reduceClipRegion(shape);
                drawFamilyMotif(g, it.family, r, cur ? 0.8f : 0.5f);
                g.setColour(fc.withAlpha(cur ? 1.f : 0.85f)); g.fillRect(r.withHeight(3.f));
            }
            g.setColour(cur ? col::value : fc.withAlpha(0.35f)); g.strokePath(shape, juce::PathStrokeType(cur ? 1.5f : 1.f));
            drawFamilyGlyph(g, it.family, juce::Rectangle<float>{ r.getX() + 8, r.getY() + 10, 14, 10 }, fc);
            drawPresetSigil(g, r.withHeight(70).withSizeKeepingCentre(56, 56).translated(0, 6), sigilForPreset(proc, i));
            // text with a dark halo so the motif never fights the words
            auto halo = [&g](const juce::String& t, juce::Rectangle<float> tr, juce::Colour c) {
                g.setColour(col::graphBg.withAlpha(0.9f));
                for (auto [dx, dy] : { std::pair<float, float> { -1.2f, 0 }, { 1.2f, 0 }, { 0, -1.2f }, { 0, 1.2f }, { -1, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 } })
                    g.drawText(t, tr.translated(dx, dy), juce::Justification::centred);
                g.setColour(c); g.drawText(t, tr, juce::Justification::centred);
            };
            g.setFont(Fonts::get().label(13.f));
            halo(info.name, r.withTrimmedTop(74).withHeight(18), col::text);
            g.setFont(Fonts::get().label(10.5f));
            halo((info.user ? info.category + dot : juce::String()) + "Class " + classShort(info.behaviour), r.withTrimmedTop(93).withHeight(15), fc);
            const auto star = juce::Rectangle<float>(r.getRight() - 24, r.getY() + 8, 16, 16);
            const bool fav = proc.favourites.contains(info.name);
            if (fav) { juce::Path s(sigilShape("star").stroke); s.applyTransform(juce::AffineTransform::scale(16.f / 24.f).translated(star.getPosition())); g.setColour(col::value); g.fillPath(s); }
            else drawSigil(g, "star", star, col::muted.withAlpha(0.6f));
            if (r.getY() >= top - 1 && r.getBottom() <= getHeight() + 1) tiles.push_back({ r, star, i });
            else tiles.push_back({ r.getIntersection({ x0, top, (float)getWidth() - x0, viewH }), star, i });
        }
        if (items.empty()) {
            g.setColour(col::muted); g.setFont(Fonts::get().label(13.f));
            g.drawText(family == groups().size() ? "No saved sounds yet: name one on the left and press Save" : "No presets match these filters",
                       juce::Rectangle<float>(x0, top + 40, getWidth() - x0, 30), juce::Justification::centred);
        }
        // scroll indicator
        if (maxScroll() > 0) {
            const float track = viewH - 8, thumb = juce::jmax(30.f, track * viewH / contentH);
            const float ty = top + 4 + (track - thumb) * (scroll / maxScroll());
            g.setColour(col::graphEdge); g.fillRoundedRectangle((float)getWidth() - 4, top + 4, 3, track, 1.5f);
            g.setColour(col::bronze); g.fillRoundedRectangle((float)getWidth() - 4, ty, 3, thumb, 1.5f);
        }
    }

    bool matches(int i, const KazgrunProcessor::PresetInfo& in) {
        const auto grps = groups();
        if (family > 0 && grps[family - 1] != groupOf(in)) return false;
        if (favOnly.on && !proc.favourites.contains(in.name)) return false;
        const auto q = search.getText().trim().toLowerCase();
        static const char* cls[5] = { "", "uniform", "periodic", "chaotic", "complex" };
        if (q.isNotEmpty() && !(in.name + " " + in.category + " " + KazgrunProcessor::familyKind(in.category) + " " + in.tags + " " + cls[juce::jlimit(1, 4, in.behaviour)]).toLowerCase().contains(q)) return false;
        const auto d = sigilForPreset(proc, i);
        for (int k = 0; k < 3; ++k) if (heavy[k] && d.w[k] < 0.45f) return false;
        bool anyClass = false, classOk = false;
        for (size_t k = 0; k < character.size(); ++k) if (character[k].on) { anyClass = true; classOk |= in.behaviour == (int)k + 1; }
        return !anyClass || classOk;
    }
    KazgrunProcessor& proc;
    std::function<void()> onChanged;
    juce::TextEditor search, saveName;
    juce::ComboBox saveCat;
    juce::TextButton saveBtn;
    juce::String status { "Saves every parameter, as a project does. One file per name; the same sound is never stored twice." };
    std::vector<Check> character;
    Check favOnly;
    bool heavy[3] { false, false, false };
    std::vector<Chip> chips;
    juce::Array<juce::Rectangle<float>> famRows;
    std::vector<Tile> tiles;
    int family = 0;
    float scroll = 0, contentH = 0;
    bool revealCurrent = false;
};

// two Wolfram tablets side by side (pop-up graph)
class TabletPair : public juce::Component {
public:
    TabletPair(KazgrunProcessor& p) : a(p, 0), b(p, 1) { addAndMakeVisible(a); addAndMakeVisible(b); }
    void resized() override { auto r = getLocalBounds(); a.setBounds(r.removeFromLeft(r.getWidth() / 2 - 6)); r.removeFromLeft(12); b.setBounds(r); }
    WolframTablet a, b;
};

// ================================================================ content
Card* Content::card(juce::String title, juce::String sigil, juce::Colour c, bool expandable) {
    cards.push_back(std::make_unique<Card>(std::move(title), std::move(sigil), c, expandable));
    addAndMakeVisible(*cards.back());
    return cards.back().get();
}

Content::Content(KazgrunProcessor& p) : proc(p) {
    background = makeBackground(kW, kH, !p.reduceMotion);
    headerBar = std::make_unique<HeaderBar>(p, *this);
    addAndMakeVisible(*headerBar);
    auto K = [&](Card* c, const char* id, const char* label) { return c->add<Knob>(p, id, label, kMainR); };

    gold = card("GOLD" + dot + "FM", "gold", col::gold);
    gold->header = { gold->add<Dropdown>(p, "gold_algo", juce::StringArray { "Algo 1", "Algo 2", "Algo 3", "Algo 4", "Algo 5", "Algo 6", "Algo 7", "Algo 8" }) };
    gold->header[0]->setSize(108, 28);
    gold->graph = gold->add<FmView>(p);
    gold->knobSets[0] = { K(gold, "gold_index", "Index"), K(gold, "gold_feedback", "Feedback"), K(gold, "gold_tilt", "Tilt"), K(gold, "gold_keytrack", "Key track") };
    gold->onExpand = [this] { togglePopup("gold"); };

    lapis = card("LAPIS" + dot + "SUBTRACTIVE", "lapis", col::lapis);
    lapis->graph = lapis->add<WaveView>(p);
    lapis->knobSets[0] = { K(lapis, "lapis_osc1_shape", "Shape"), K(lapis, "lapis_detune", "Detune"), K(lapis, "lapis_flt_cutoff", "Cutoff"), K(lapis, "lapis_flt_res", "Reso") };
    lapis->onExpand = [this] { togglePopup("lapis"); };

    carn = card("CARNELIAN" + dot + "GRANULAR", "carnelian", col::carnelian);
    carn->header = { carn->add<Toggle>(p, "carn_freeze", "Freeze") };
    auto* gv = carn->add<GrainView>(p); carn->graph = gv; grainViews.push_back(gv);
    carn->knobSets[0] = { K(carn, "carn_position", "Position"), K(carn, "carn_size", "Size"), K(carn, "carn_density", "Density"), K(carn, "carn_spray", "Spray") };
    carn->onExpand = [this] { togglePopup("carn"); };

    macros = card("MACROS", "macro", col::value, false);
    macros->knobSets[0] = { K(macros, "macro1", "Radiance"), K(macros, "macro2", "Weight"), K(macros, "macro3", "Erosion"), K(macros, "macro4", "Drift") };

    xy = std::make_unique<XYOrb>(p); addAndMakeVisible(*xy);
    xy->reduceMotion = p.reduceMotion;

    heart = card("", "", col::value, false);
    {
        auto* hk = heart->add<Knob>(p, "heart", "Heart", kPopR); hk->setInline(true);
        heart->layout = [hk](juce::Rectangle<int> b) { hk->setBounds(12, 4, 110, b.getHeight() - 8); };
        heart->painter = [this](juce::Graphics& g) {
            float w[3]; liveWeights(proc, w);
            static const char* n[3] = { "Gold", "Lapis", "Carnelian" };
            static const char* s[3] = { "gold", "lapis", "carnelian" };
            int x = heart->getWidth() - 3 * 120 - 6;
            for (int i = 0; i < 3; ++i) {
                drawSigil(g, s[i], { (float)x, heart->getHeight() * 0.5f - 8, 16, 16 }, col::core(i));
                g.setColour(col::text); g.setFont(Fonts::get().label(12.f));
                g.drawText(n[i], x + 22, 0, 70, heart->getHeight(), juce::Justification::centredLeft);
                g.setColour(col::value); g.setFont(Fonts::get().value(12.f));
                g.drawText(juce::String(juce::roundToInt(w[i] * 100)) + "%", x + 22 + (i == 2 ? 66 : 42), 0, 44, heart->getHeight(), juce::Justification::centredLeft);
                x += 120;
            }
        };
    }

    wolfram = card("WOLFRAM LOGIC", "wolfram", col::value);
    {
        // Units: each unit's tablet, its rule, and what it does to the sound directly
        // (unit 1 sieves the harmonics, unit 2 gates the output; swappable in the pop-up).
        // Tone: the rule tone, the automaton every voice plays as its waveform.
        Knob* rule[2]; Knob* act[2];
        for (int u = 0; u < 2; ++u) {
            tablets[u] = wolfram->add<WolframTablet>(p, u);
            rule[u] = wolfram->add<Knob>(p, "ca" + juce::String(u + 1) + "_rule", "Rule", kMainR);
            act[u] = wolfram->add<Knob>(p, u == 0 ? "ca_sieve" : "ca_gate", u == 0 ? "Sieve" : "Gate", kMainR);
            live.push_back(tablets[u]);
        }
        auto* tv = wolfram->add<RuleToneView>(p); tv->showWave = false; live.push_back(tv);
        Knob* tk[4] = { K(wolfram, "rt_rule", "Rule"), K(wolfram, "rt_gold", "Gold"), K(wolfram, "rt_lapis", "Lapis"), K(wolfram, "rt_carn", "Carnelian") };
        auto* sel = wolfram->add<Segment>(juce::StringArray { "Units", "Tone" });
        wolfram->header = { sel };
        auto mode = std::make_shared<int>(0);
        wolfram->layout = [this, rule, act, tv, tk, mode](juce::Rectangle<int> b) {
            const int half = (b.getWidth() - 32) / 2;
            for (int u = 0; u < 2; ++u) {
                const int x = 16 + u * half;
                tablets[u]->setBounds(x, 54, 100, b.getHeight() - 70);
                rule[u]->setBounds(x + 106, 74, 72, Knob::cellHeight(kMainR));
                act[u]->setBounds(x + 178, 74, 72, Knob::cellHeight(kMainR));
                tablets[u]->setVisible(*mode == 0); rule[u]->setVisible(*mode == 0); act[u]->setVisible(*mode == 0);
            }
            tv->setBounds(16, 54, 124, b.getHeight() - 70); tv->setVisible(*mode == 1);
            const int kw = (b.getWidth() - 16 - 150) / 4;
            for (int k = 0; k < 4; ++k) { tk[k]->setBounds(150 + k * kw, 74, kw, Knob::cellHeight(kMainR)); tk[k]->setVisible(*mode == 1); }
        };
        wolfram->painter = [this, mode](juce::Graphics& g) {
            if (*mode == 1) {
                g.setColour(col::value); g.setFont(Fonts::get().title(12.f));
                g.drawText("RULE TONE", 156, 52, 200, 18, juce::Justification::centredLeft);
                g.setColour(col::muted); g.setFont(Fonts::get().value(11.f));
                const int r = (int)rawParam(proc, "rt_rule");
                g.drawText(param(proc, "rt_mode").getCurrentValueAsText() + dot + kz::ruleClassName(kz::ruleClass(r)),
                           156, wolfram->getHeight() - 26, 300, 16, juce::Justification::centredLeft);
                return;
            }
            const int half = (wolfram->getWidth() - 32) / 2;
            for (int u = 0; u < 2; ++u) {
                const int x = 16 + u * half;
                const juce::String b = "ca" + juce::String(u + 1);
                g.setColour(col::value); g.setFont(Fonts::get().title(12.f));
                g.drawText("UNIT " + juce::String(u + 1), x + 112, 52, 120, 18, juce::Justification::centredLeft);
                g.setColour(col::muted); g.setFont(Fonts::get().value(11.f));
                g.drawText(param(proc, b + "_clock").getCurrentValueAsText() + dot + param(proc, b + "_seed").getCurrentValueAsText(),
                           x + 112, wolfram->getHeight() - 26, 140, 16, juce::Justification::centredLeft);
            }
        };
        sel->onChange = [this, mode](int i) { *mode = i; wolfram->resized(); wolfram->repaint(); };
        // show the tone when a preset plays it, the units when it does not
        auto follow = [this, sel] {
            const bool toneOn = rawParam(proc, "rt_gold") + rawParam(proc, "rt_lapis") + rawParam(proc, "rt_carn") > 0.001f;
            if ((toneOn ? 1 : 0) != sel->getSelected()) sel->setSelected(toneOn ? 1 : 0);
        };
        for (auto* id : { "rt_gold", "rt_lapis", "rt_carn" })
            followAtts.push_back(std::make_unique<juce::ParameterAttachment>(param(proc, id), [follow](float) { follow(); }, nullptr));
        follow();
        wolfram->onExpand = [this, mode] { togglePopup(*mode == 1 ? "tone" : "wolfram"); };
    }

    vf = card("FILTER & BODY", "filter", col::value);
    vf->header = { vf->add<Segment>(p, "vf_type") };
    vf->graph = vf->add<FilterView>(p); vf->graphWidth = 150;
    vf->knobSets[0] = { K(vf, "vf_cutoff", "Cutoff"), K(vf, "vf_res", "Reso"), K(vf, "vf_env_amt", "Env amt"), K(vf, "vf_drive", "Drive") };
    vf->onExpand = [this] { togglePopup("vf"); };

    env = card("ENVELOPES", "envelope", col::value);
    {
        auto* sel = env->add<Segment>(juce::StringArray { "Amp", "Env 1", "Env 2" });
        auto* ev = env->add<EnvView>(p, 0);
        env->graph = ev; env->graphWidth = 150; env->header = { sel };
        env->knobSets.clear();
        for (int e = 0; e < 3; ++e) {
            const juce::String pre = EnvView::prefixOf(e);
            env->knobSets.push_back({ K(env, (pre + "_a").toRawUTF8(), "Attack"), K(env, (pre + "_d").toRawUTF8(), "Decay"),
                                      K(env, (pre + "_s").toRawUTF8(), "Sustain"), K(env, (pre + "_r").toRawUTF8(), "Release") });
        }
        sel->onChange = [this, ev](int i) { ev->setWhich(i); env->showSet(i); };
        env->showSet(0);
        env->onExpand = [this] { togglePopup("env"); };
    }

    lfo = card("LFOS", "lfo", col::value);
    {
        auto* sel = lfo->add<Segment>(juce::StringArray { "1", "2", "3" });
        auto* lv = lfo->add<LfoView>(p, 0);
        lfo->graph = lv; lfo->graphWidth = 150;
        std::vector<juce::Component*> shapes;
        lfo->knobSets.clear();
        for (int l = 0; l < 3; ++l) {
            const juce::String pre = "lfo" + juce::String(l + 1);
            auto* shp = lfo->add<Dropdown>(p, pre + "_shape"); shp->setSize(112, 28); shapes.push_back(shp);
            lfo->knobSets.push_back({ K(lfo, (pre + "_rate").toRawUTF8(), "Rate"), K(lfo, (pre + "_phase").toRawUTF8(), "Phase"),
                                      K(lfo, (pre + "_fade").toRawUTF8(), "Fade"), lfo->add<Dropdown>(p, pre + "_sync") });
            lfo->knobSets.back().back()->setName("Sync");
        }
        // the shape dropdowns sit in the header; only the selected LFO's shows
        lfo->header = { shapes[0], shapes[1], shapes[2], sel };
        auto show = [this, lv, shapes](int i) {
            lv->setWhich(i); lfo->showSet(i);
            for (int k = 0; k < 3; ++k) shapes[(size_t)k]->setVisible(k == i);
            lfo->resized();
        };
        sel->onChange = show;
        show(0);
        lfo->onExpand = [this] { togglePopup("lfo"); };
    }

    arp = card("ARP & REPEATS", "arp", col::value);
    {
        // two sections on one card: the arpeggiator and note repeats (played notes,
        // sequenced by a Wolfram unit or at random)
        auto* sel = arp->add<Segment>(juce::StringArray { "Arp", "Repeats" });
        auto* mode = arp->add<Dropdown>(p, "arp_mode"); mode->setSize(112, 28);
        auto* seq = arp->add<Dropdown>(p, "rpt_seq"); seq->setSize(112, 28);
        auto* arpOn = arp->add<Toggle>(p, "arp_on", "On");
        auto* rptOn = arp->add<Toggle>(p, "rpt_on", "On");
        auto* av = arp->add<ArpView>(p); live.push_back(av);
        auto* rv = arp->add<RepeatView>(p); live.push_back(rv);
        arp->graph = av; arp->graphWidth = 150;
        arp->knobSets.clear();
        arp->knobSets.push_back({ K(arp, "arp_rate", "Rate"), K(arp, "arp_gate", "Gate"), K(arp, "arp_swing", "Swing"), K(arp, "arp_ratchet", "Repeats") });
        arp->knobSets.push_back({ K(arp, "rpt_count", "Count"), K(arp, "rpt_rate", "Rate"), K(arp, "rpt_decay", "Fade"), K(arp, "rpt_pitch", "Pitch") });
        arp->header = { sel, mode, seq, arpOn, rptOn };
        auto show = [this, av, rv, mode, seq, arpOn, rptOn](int i) {
            arp->graph = i == 0 ? (juce::Component*)av : (juce::Component*)rv;
            av->setVisible(i == 0); rv->setVisible(i == 1);
            mode->setVisible(i == 0); arpOn->setVisible(i == 0);
            seq->setVisible(i == 1); rptOn->setVisible(i == 1);
            arp->showSet(i); arp->resized();
        };
        sel->onChange = show;
        // the card opens on whichever section is in use: Repeats when only note
        // repeats are on (a preset or the pop-up toggle), Arp when the arp is on
        auto follow = [this, sel] {
            const bool a = param(proc, "arp_on").getValue() > 0.5f;
            const bool r = param(proc, "rpt_on").getValue() > 0.5f;
            const int want = (r && !a) ? 1 : (a && !r) ? 0 : sel->getSelected();
            if (want != sel->getSelected()) sel->setSelected(want);
        };
        for (auto* id : { "arp_on", "rpt_on" })
            followAtts.push_back(std::make_unique<juce::ParameterAttachment>(param(proc, id), [follow](float) { follow(); }, nullptr));
        show(0);
        follow();
        arp->onExpand = [this, sel] { togglePopup(sel->getSelected() == 1 ? "rpt" : "arp"); };
    }

    fx = std::make_unique<FxRack>(p, [this](int i) { togglePopup("fx" + juce::String(i)); });
    addAndMakeVisible(*fx);
    setSize(kW, kH);
}

Content::~Content() = default;

void Content::setReduceMotion(bool b) {
    proc.reduceMotion = b;
    background = makeBackground(kW, kH, !b);
    xy->reduceMotion = b;
    repaint();
}

std::unique_ptr<Popup> Content::build(const juce::String& key) {
    auto& p = proc;
    std::unique_ptr<Popup> pp;
    auto K = [&](const juce::String& id, const char* label) -> juce::Component* { return pp->own<Knob>(p, id, label, kPopR); };
    auto named = [&](juce::Component* c, const juce::String& id) { c->setName(caption(id)); return c; };
    auto S = [&](const juce::String& id) -> juce::Component* { return named(pp->own<Segment>(p, id), id); };
    auto D = [&](const juce::String& id) -> juce::Component* { return named(pp->own<Dropdown>(p, id), id); };
    auto T = [&](const juce::String& id, const char* label) -> juce::Component* { return pp->own<Toggle>(p, id, label); };
    auto N = [&](const juce::String& id) -> juce::Component* { return named(pp->own<Stepper>(p, id), id); };

    if (key == "gold") {
        pp = std::make_unique<Popup>(p, key, "GOLD" + dot + "FM", "gold");
        pp->graph = pp->own<FmView>(p); pp->graphH = 150;
        pp->header = { pp->own<Dropdown>(p, "gold_algo", juce::StringArray { "Algo 1", "Algo 2", "Algo 3", "Algo 4", "Algo 5", "Algo 6", "Algo 7", "Algo 8" }) };
        pp->rows.push_back({ "CORE", "gold", { K("gold_index", "Index"), K("gold_feedback", "Feedback"), K("gold_tilt", "Tilt"), K("gold_keytrack", "Key track"),
                                               pp->own<Segment>(p, "gold_ratio_snap", juce::StringArray { "Free", "Harmonic" }), S("gold_tap") } });
        static const char* roman[4] = { "OP I", "OP II", "OP III", "OP IV" };
        for (int o = 0; o < 4; ++o) {
            const juce::String b = "gold_op" + juce::String(o + 1);
            pp->rows.push_back({ roman[o], "", { K(b + "_ratio", "Ratio"), K(b + "_fine", "Fine"), K(b + "_level", "Level") } });
        }
    } else if (key == "lapis") {
        pp = std::make_unique<Popup>(p, key, "LAPIS" + dot + "SUBTRACTIVE", "lapis");
        pp->graph = pp->own<WaveView>(p); pp->graphH = 140;
        for (int o = 1; o <= 2; ++o) {
            const juce::String b = "lapis_osc" + juce::String(o);
            Popup::Row r { "OSC " + juce::String(o == 1 ? "I" : "II"), "lapis", { K(b + "_shape", "Shape"), K(b + "_pw", "Pulse w"), K(b + "_oct", "Octave"),
                                                                                    K(b + "_semi", "Semi"), K(b + "_fine", "Fine"), K(b + "_level", "Level") } };
            if (o == 2) r.items.push_back(T("lapis_sync", "Sync"));
            pp->rows.push_back(r);
        }
        pp->rows.push_back({ "VOICES", "", { N("lapis_unison"), K("lapis_detune", "Detune"), K("lapis_spread", "Spread"), K("lapis_sub", "Sub"),
                                             K("lapis_noise", "Noise"), K("lapis_noise_color", "Colour") } });
        pp->rows.push_back({ "FILTER", "filter", { S("lapis_flt_type"), K("lapis_flt_cutoff", "Cutoff"), K("lapis_flt_res", "Reso"),
                                                   K("lapis_flt_drive", "Drive"), K("lapis_flt_keytrack", "Key track"), S("lapis_tap") } });
    } else if (key == "carn") {
        pp = std::make_unique<Popup>(p, key, "CARNELIAN" + dot + "GRANULAR", "carnelian");
        auto* gv = pp->own<GrainView>(p); gv->editable = true; grainViews.push_back(gv);
        pp->graph = gv; pp->graphH = 150;
        pp->header = { T("carn_freeze", "Freeze") };
        pp->rows.push_back({ "SOURCE", "carnelian", { S("carn_source"), N("carn_table"), S("carn_tap") } });
        pp->rows.push_back({ "GRAINS", "", { K("carn_position", "Position"), K("carn_spray", "Spray"), K("carn_size", "Size"), K("carn_density", "Density"),
                                             K("carn_window", "Window"), K("carn_scatter", "Scatter") } });
        pp->rows.push_back({ "PITCH", "", { K("carn_pitch", "Pitch"), K("carn_pitch_spread", "Spread"), K("carn_reverse", "Reverse"), K("carn_keytrack", "Key track") } });
    } else if (key == "vf") {
        pp = std::make_unique<Popup>(p, key, "FILTER & BODY", "filter");
        auto* fv = pp->own<FilterView>(p); fv->editable = true;
        pp->graph = fv; pp->graphH = 150;
        pp->header = { S("vf_type") };
        pp->rows.push_back({ "SHAPE", "filter", { S("vf_slope"), S("vf_route"), K("vf_cutoff", "Cutoff"), K("vf_res", "Reso"), K("vf_drive", "Drive"), K("vf_ladder", "Ladder") } });
        pp->rows.push_back({ "TRACK", "", { K("vf_keytrack", "Key track"), K("vf_env_amt", "Env amt"), K("vf_vel_amt", "Velocity") } });
        pp->rows.push_back({ "BODY", "body", { D("body_type"), K("body_mix", "Mix"), K("body_tune", "Tune"), K("body_decay", "Decay"), K("body_tone", "Tone"),
                                               K("body_pick", "Pick"), K("body_keytrack", "Key track") } });
    } else if (key == "env") {
        pp = std::make_unique<Popup>(p, key, "ENVELOPES", "envelope");
        auto* ev = pp->own<EnvView>(p, 0); ev->editable = true; ev->showGhost = true;
        pp->graph = ev; pp->graphH = 170;
        auto* sel = pp->own<Segment>(juce::StringArray { "Amp", "Env 1", "Env 2" });
        sel->onChange = [ev](int i) { ev->setWhich(i); };
        pp->header = { sel };
        pp->rows.push_back({ "AMP", "amp", { K("env_amp_a", "Attack"), K("env_amp_d", "Decay"), K("env_amp_s", "Sustain"), K("env_amp_r", "Release"),
                                             K("env_amp_curve", "Curve"), K("env_amp_vel", "Velocity") }, pp->own<EnvView>(p, 0) });
        for (int e = 1; e <= 2; ++e) {
            const juce::String b = "env" + juce::String(e);
            pp->rows.push_back({ "ENV " + juce::String(e), "env" + juce::String(e), { K(b + "_delay", "Delay"), K(b + "_a", "Attack"), K(b + "_d", "Decay"), K(b + "_s", "Sustain"),
                                                         K(b + "_r", "Release"), K(b + "_curve", "Curve"), T(b + "_loop", "Loop") }, pp->own<EnvView>(p, e) });
        }
    } else if (key == "lfo") {
        pp = std::make_unique<Popup>(p, key, "LFOS", "lfo");
        auto* lv = pp->own<LfoView>(p, 0);
        pp->graph = lv; pp->graphH = 140;
        auto* sel = pp->own<Segment>(juce::StringArray { "LFO 1", "LFO 2", "LFO 3" });
        sel->onChange = [lv](int i) { lv->setWhich(i); };
        pp->header = { sel };
        for (int l = 1; l <= 3; ++l) {
            const juce::String b = "lfo" + juce::String(l);
            pp->rows.push_back({ "LFO " + juce::String(l), "lfo" + juce::String(l), { D(b + "_shape"), K(b + "_rate", "Rate"), D(b + "_sync"), K(b + "_phase", "Phase"),
                                                           K(b + "_fade", "Fade"), S(b + "_mode"), T(b + "_retrig", "Retrig") }, pp->own<LfoView>(p, l - 1) });
        }
    } else if (key == "wolfram") {
        pp = std::make_unique<Popup>(p, key, "WOLFRAM LOGIC", "wolfram");
        auto* tp = pp->own<TabletPair>(p);
        popupTablets.push_back(&tp->a); popupTablets.push_back(&tp->b);
        pp->graph = tp; pp->graphH = 150;
        for (int u = 1; u <= 2; ++u) {
            const juce::String b = "ca" + juce::String(u);
            pp->rows.push_back({ "UNIT " + juce::String(u), "wolf" + juce::String(u), { K(b + "_rule", "Rule"), K(b + "_width", "Width"), D(b + "_clock"),
                                                              K(b + "_rate", "Free rate"), S(b + "_seed"), K(b + "_mutate", "Mutate"), K(b + "_tap", "Tap cell"), K(b + "_window", "Window") } });
        }
        pp->rows.push_back({ "SIEVE", "", { K("ca_sieve", "Amount"), S("ca_sieve_unit"), K("ca_sieve_res", "Focus"), K("ca_sieve_glide", "Glide"),
                                            N("ca_sieve_oct"), T("ca_sieve_root", "Keep root") } });
        pp->rows.push_back({ "GATE", "", { K("ca_gate", "Depth"), S("ca_gate_unit"), K("ca_gate_shape", "Softness"), K("ca_gate_filter", "Filter") } });
        pp->header = { T("rule_distinct", "16 musical rules") };
    } else if (key == "tone") {
        pp = std::make_unique<Popup>(p, key, "RULE TONE", "wolfram");
        auto* tv = pp->own<RuleToneView>(p); live.push_back(tv);
        pp->graph = tv; pp->graphH = 140;
        pp->header = { T("rule_distinct", "16 musical rules") };
        pp->rows.push_back({ "RULE", "wolfram", { K("rt_rule", "Rule"), pp->own<RuleGlyph>(p, "rt_rule"), K("rt_width", "Width"), S("rt_mode"), S("rt_seed") } });
        pp->rows.push_back({ "MOTION", "", { K("rt_step", "Step"), K("rt_morph", "Morph"), K("rt_tilt", "Brightness") } });
        pp->rows.push_back({ "CORES", "", { K("rt_gold", "Gold"), K("rt_lapis", "Lapis"), K("rt_carn", "Carnelian") } });
    } else if (key == "arp") {
        pp = std::make_unique<Popup>(p, key, "ARPEGGIATOR", "arp");
        auto* av = pp->own<ArpView>(p); live.push_back(av);
        auto* lv = pp->own<LaneView>(p, 0); live.push_back(lv);
        pp->graph = pp->own<WithLane>(*av, *lv); pp->graphH = 100;
        pp->header = { T("arp_on", "Arp"), T("arp_latch", "Latch") };
        pp->rows.push_back({ "ARP", "arp", { D("arp_mode"), D("arp_rate"), N("arp_octaves"), K("arp_gate", "Gate"), K("arp_swing", "Swing") } });
        pp->rows.push_back({ "HITS", "", { N("arp_ratchet"), K("arp_ratchet_decay", "Fade"), K("arp_ratchet_pitch", "Pitch step"), S("arp_ratchet_src") } });
        pp->rows.push_back({ "RULE", "wolfram", { N("arp_rule"), pp->own<RuleGlyph>(p, "arp_rule"), N("arp_rule_cell"), D("arp_rule_seed"), T("rule_distinct", "16 rules") } });
        pp->rows.push_back({ "DRIVES", "", { K("arp_r_accent", "Accent"), K("arp_r_pitch", "Pitch"), K("arp_r_gate", "Gate"), K("arp_r_pan", "Pan"),
                                             K("arp_r_echo", "Echo throw"), K("arp_r_cutoff", "Cutoff") } });
    } else if (key == "rpt") {
        pp = std::make_unique<Popup>(p, key, "NOTE REPEATS", "wolfram");
        auto* rv = pp->own<RepeatView>(p); live.push_back(rv);
        auto* lv = pp->own<LaneView>(p, 1); live.push_back(lv);
        pp->graph = pp->own<WithLane>(*rv, *lv); pp->graphH = 100;
        pp->header = { T("rpt_on", "Repeats") };
        pp->rows.push_back({ "REPEATS", "arp", { N("rpt_count"), D("rpt_rate"), K("rpt_gate", "Gate"), K("rpt_swing", "Swing"), K("rpt_decay", "Fade"), K("rpt_pitch", "Pitch step") } });
        pp->rows.push_back({ "STEPS", "", { S("rpt_seq") } });
        pp->rows.push_back({ "RULE", "wolfram", { N("rpt_rule"), pp->own<RuleGlyph>(p, "rpt_rule"), N("rpt_rule_cell"), D("rpt_rule_seed"), T("rule_distinct", "16 rules") } });
        pp->rows.push_back({ "DRIVES", "", { K("rpt_r_accent", "Accent"), K("rpt_r_pitch", "Pitch"), K("rpt_r_gate", "Gate"), K("rpt_r_pan", "Pan"),
                                             K("rpt_r_echo", "Echo throw"), K("rpt_r_cutoff", "Cutoff") } });
    } else if (key.startsWith("fx")) {
        const int i = key.getLastCharacters(1).getIntValue();
        static const char* names[6] = { "FORGE", "CHOIR", "ECHO", "HALL", "TILT", "SEAL" };
        static const char* onIds[6] = { "forge_on", "choir_on", "echo_on", "hall_on", "tilt_on", "seal_on" };
        static const std::vector<std::vector<std::pair<const char*, const char*>>> all {
            { { "forge_drive", "Drive" }, { "forge_fold", "Fold" }, { "forge_tone", "Tone" }, { "forge_mix", "Mix" } },
            { { "choir_rate", "Rate" }, { "choir_depth", "Depth" }, { "choir_width", "Width" }, { "choir_mix", "Mix" } },
            { { "echo_time", "Time" }, { "echo_fb", "Feedback" }, { "echo_pingpong", "Ping-pong" }, { "echo_damp", "Damp" }, { "echo_ca_gate", "Wolfram" }, { "echo_mix", "Mix" } },
            { { "hall_size", "Size" }, { "hall_decay", "Decay" }, { "hall_damp", "Damp" }, { "hall_shimmer", "Shimmer" }, { "hall_predelay", "Pre-delay" }, { "hall_mix", "Mix" } },
            { { "tilt_tilt", "Tilt" }, { "tilt_lowcut", "Low cut" }, { "tilt_highcut", "High cut" } },
            { { "seal_ceiling", "Ceiling" }, { "seal_release", "Release" } } };
        pp = std::make_unique<Popup>(p, key, names[i], "fx");
        pp->graph = pp->own<FxGraph>(p, i); pp->graphH = 140;
        pp->header = { T(onIds[i], "On") };
        Popup::Row r { "SETTINGS", "", {} };
        for (auto& [id, l] : all[(size_t)i]) r.items.push_back(K(id, l));
        if (i == 1) r.items.insert(r.items.begin() + 2, N("choir_voices"));
        if (i == 2) r.items.insert(r.items.begin() + 1, D("echo_sync"));
        pp->rows.push_back(r);
    } else if (key == "matrix") {
        pp = std::make_unique<Popup>(p, key, "MOD MATRIX", "matrix");
        pp->body = pp->own<MatrixBody>(p); pp->bodyW = MatrixBody::W; pp->bodyH = MatrixBody::H;
    } else if (key == "presets") {
        pp = std::make_unique<Popup>(p, key, "PRESETS", "merged");
        pp->body = pp->own<PresetBrowser>(p, [this] { repaint(); }); pp->bodyW = PresetBrowser::W; pp->bodyH = PresetBrowser::H;
    } else if (key == "audio") {
        auto* dm = standaloneDevices();
        if (dm == nullptr) return {};
        pp = std::make_unique<Popup>(p, key, "AUDIO & MIDI", "audio");
        pp->body = pp->own<DeviceBody>(*dm); pp->bodyW = DeviceBody::W; pp->bodyH = DeviceBody::H;
    } else if (key == "settings") {
        pp = std::make_unique<Popup>(p, key, "SETTINGS", "gear");
        static const float scales[5] = { 0.75f, 1.f, 1.25f, 1.5f, 2.f };
        int cur = 1; for (int i = 0; i < 5; ++i) if (std::abs(p.uiScale - scales[i]) < 0.01f) cur = i;
        auto* sc = pp->own<Segment>(juce::StringArray { "75%", "100%", "125%", "150%", "200%" }, cur);
        sc->onChange = [this](int i) { if (onScale) onScale(scales[i]); };
        auto* rm = pp->own<LocalToggle>("Reduce motion", p.reduceMotion);
        rm->onChange = [this](bool b) { setReduceMotion(b); };
        pp->rows.push_back({ "DISPLAY", "xy", { sc, rm } });
        pp->rows.push_back({ "PLAY", "key", { K("glide", "Glide"), K("drift", "Drift"), K("bend_range", "Bend") } });
    }
    if (pp) {
        const bool right = key == "vf" || key == "env" || key == "lfo" || key == "arp" || key == "rpt" || key == "settings" || key == "matrix" || key == "presets" || key == "audio";
        pp->maxW = right ? 590 : 512;
        pp->fit();
    }
    return pp;
}

void Content::keepClear(Popup& pp) {
    const auto area = getLocalBounds().reduced(4);
    const auto guard = xy->protectedAreas();
    auto clear = [&](juce::Rectangle<int> b) {
        if (!area.contains(b)) return false;
        for (auto& g : guard) if (b.intersects(g)) return false;
        return true;
    };
    auto b = pp.getBounds().constrainedWithin(area);
    if (clear(b)) { pp.setBounds(b); return; }
    // nearest clear spot: slide sideways first, then vertically
    juce::Rectangle<int> best = b; int bestCost = std::numeric_limits<int>::max();
    for (int dy = -1000; dy <= 1000; dy += 8)
        for (int dx = -1600; dx <= 1600; dx += 8) {
            const auto c = b.translated(dx, dy);
            const int cost = std::abs(dx) + 2 * std::abs(dy);
            if (cost < bestCost && clear(c)) { best = c; bestCost = cost; }
        }
    pp.setBounds(best);
}

void Content::refreshBackdrop(Popup& pp) {
    pp.setVisible(false);
    auto snap = createComponentSnapshot(pp.getBounds(), true, 0.125f);
    pp.setVisible(true);
    // 16 px blur: downscale to 1/8, then back up with smoothing
    snap = snap.rescaled(juce::jmax(1, pp.getWidth() / 16), juce::jmax(1, pp.getHeight() / 16), juce::Graphics::highResamplingQuality);
    pp.setBackdrop(snap.rescaled(pp.getWidth(), pp.getHeight(), juce::Graphics::highResamplingQuality));
}

void Content::placePopup(Popup& pp) {
    auto it = proc.popupPos.find(pp.key);
    if (it != proc.popupPos.end()) pp.setTopLeftPosition(it->second);
    else {
        const bool rightSide = pp.key == "vf" || pp.key == "env" || pp.key == "lfo" || pp.key == "arp" || pp.key == "rpt" || pp.key == "settings" || pp.key == "matrix" || pp.key == "presets" || pp.key == "audio";
        if (pp.key.startsWith("fx")) {
            const int i = pp.key.getLastCharacters(1).getIntValue();
            int order[6]; kz::decodeOrder((int)rawParam(proc, "fx_order"), order);
            int pos = 0; for (int k = 0; k < 6; ++k) if (order[k] == i) pos = k;
            pp.setTopLeftPosition(juce::jlimit(16, kW - 16 - pp.getWidth(), 16 + pos * 262), fx->getY() - pp.getHeight() + 40);
        } else
            pp.setTopLeftPosition(rightSide ? kW - 16 - pp.getWidth() : 16, pp.key == "presets" ? 84 : 96);
    }
    keepClear(pp);
}

void Content::togglePopup(const juce::String& key) {
    auto it = popups.find(key);
    if (it != popups.end() && it->second->isVisible()) { it->second->setVisible(false); return; }
    if (it == popups.end()) {
        auto pp = build(key);
        if (!pp) return;
        Popup* raw = pp.get();
        raw->onClose = [raw] { raw->setVisible(false); };
        raw->onMoved = [this, raw] { keepClear(*raw); proc.popupPos[raw->key] = raw->getPosition(); refreshBackdrop(*raw); };
        addChildComponent(*raw);
        it = popups.emplace(key, std::move(pp)).first;
    }
    auto& pp = *it->second;
    placePopup(pp);
    pp.setVisible(true);
    pp.toFront(false);
    refreshBackdrop(pp);
}

void Content::paint(juce::Graphics& g) { g.drawImageAt(background, 0, 0); }

void Content::resized() {
    headerBar->setBounds(16, 14, 1568, 64);
    const int cw = 464, ch = 172, gap = 8, top = 88;
    gold->setBounds(16, top, cw, ch);
    lapis->setBounds(16, top + (ch + gap), cw, ch);
    carn->setBounds(16, top + 2 * (ch + gap), cw, ch);
    macros->setBounds(16, top + 3 * (ch + gap), cw, ch);
    const int cx = 16 + cw + 12, rx = kW - 16 - cw - 68, cwid = rx - 12 - cx;
    xy->setBounds(cx, top, cwid, 452);
    heart->setBounds(cx, top + 460, cwid, 56);
    wolfram->setBounds(cx, top + 524, cwid, 4 * ch + 3 * gap - 524);
    const int rw = kW - 16 - rx;
    vf->setBounds(rx, top, rw, ch);
    env->setBounds(rx, top + (ch + gap), rw, ch);
    lfo->setBounds(rx, top + 2 * (ch + gap), rw, ch);
    arp->setBounds(rx, top + 3 * (ch + gap), rw, ch);
    fx->setBounds(16, top + 4 * (ch + gap) + 4, kW - 32, kH - 14 - (top + 4 * (ch + gap) + 4));
}

void Content::tick(int frame) {
    float lv[3];
    for (int k = 0; k < 3; ++k) lv[k] = proc.engine.orbLevel[k].load(std::memory_order_relaxed);
    xy->setLevels(lv);
    if (!proc.reduceMotion || frame % 6 == 0) xy->repaint();
    uint64_t rows[2][16];
    for (int u = 0; u < 2; ++u) for (int r = 0; r < 16; ++r) rows[u][r] = proc.engine.wolframRows[u][r].load(std::memory_order_relaxed);
    for (int u = 0; u < 2; ++u) tablets[u]->setRows(rows[u]);
    for (size_t i = 0; i < popupTablets.size(); ++i) { popupTablets[i]->setRows(rows[i % 2]); popupTablets[i]->repaint(); }
    for (auto* gv : grainViews) { gv->update(); gv->repaint(); }
    for (auto* c : live) c->repaint();
    headerBar->tick();
    fx->tick();
    if (frame % 3 == 0) {   // knobs (live mod dots), curves and readouts at 10 Hz
        for (auto& c : cards) c->repaint();
        headerBar->slow();
        fx->slow();
        for (auto& [k, pp] : popups) if (pp->isVisible()) pp->repaint();
    }
}

} // namespace kzui

// ================================================================ editor
KazgrunEditor::KazgrunEditor(KazgrunProcessor& p) : AudioProcessorEditor(p), proc(p), content(p) {
    setLookAndFeel(&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel(&lnf);
    addAndMakeVisible(content);
    content.onScale = [this](float s) { proc.uiScale = s; setSize(juce::roundToInt(1440 * s), juce::roundToInt(900 * s)); };
    setResizable(true, true);
    setResizeLimits(1080, 675, 2880, 1800);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio((double)kW / kH);
    setSize(juce::roundToInt(1440 * p.uiScale), juce::roundToInt(900 * p.uiScale));
    startTimerHz(30);
    // debugging aid: KZ_OPEN_POPUP=audio opens a pop-up shortly after start
    if (auto* env = std::getenv("KZ_OPEN_POPUP"))
        juce::Timer::callAfterDelay(800, [safe = juce::Component::SafePointer<KazgrunEditor>(this), key = juce::String(env)] { if (safe) safe->openPopup(key); });
}

KazgrunEditor::~KazgrunEditor() {
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void KazgrunEditor::resized() {
    const float s = (float)getWidth() / (float)kW;
    content.setTransform(juce::AffineTransform::scale(s));
    content.setBounds(0, 0, kW, kH);
    proc.uiScale = juce::jlimit(0.75f, 2.f, getWidth() / 1440.f);
}

// Standalone app: the Windows build does not open MIDI inputs by itself, so
// every input is switched on at start when none is on yet, and any controller
// plugged in later is switched on when it appears. The window gets the app icon.
static void standaloneHousekeeping(juce::Component& editor, bool& iconSet) {
    auto* dm = kzui::standaloneDevices();
    if (dm == nullptr) return;
    static bool started = false;
    static juce::Array<juce::MidiDeviceInfo> known;
    const auto now = juce::MidiInput::getAvailableDevices();
    if (!started) {
        started = true;
        bool any = false;
        for (auto& d : now) any = any || dm->isMidiInputDeviceEnabled(d.identifier);
        if (!any) for (auto& d : now) dm->setMidiInputDeviceEnabled(d.identifier, true);
        known = now;
    } else if (now != known) {
        for (auto& d : now) if (!known.contains(d)) dm->setMidiInputDeviceEnabled(d.identifier, true);
        known = now;
    }
    if (!iconSet)
        if (auto* peer = editor.getPeer()) {
            peer->setIcon(juce::ImageCache::getFromMemory(BinaryData::icon256_png, BinaryData::icon256_pngSize));
            iconSet = true;
        }
}

void KazgrunEditor::timerCallback() {
    content.tick(++frame);
    if (frame == 3 || frame % 30 == 0) standaloneHousekeeping(*this, iconSet);
}
