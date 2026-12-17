// Parameter-bound controls of the v3 interface: knob (40 px body on the main
// page, 32 px in pop-ups, ether depth ring and live dot), segmented control,
// toggle pill, dropdown, stepper, icon button and the mod source chip.
#pragma once
#include "Sigils.h"
#include "../PluginProcessor.h"
#include "../../engine/RuleInfo.h"

namespace kzui {

inline juce::String sourceSigil(int s) {
    using namespace kz;
    switch (s) {
        case S_AMP_ENV: return "amp"; case S_ENV1: return "env1"; case S_ENV2: return "env2";
        case S_LFO1: return "lfo1"; case S_LFO2: return "lfo2"; case S_LFO3: return "lfo3";
        case S_VELOCITY: case S_REL_VEL: return "velocity"; case S_KEY: return "key";
        case S_MOD_WHEEL: return "wheel"; case S_CHAN_AT: case S_POLY_AT: return "pressure";
        case S_NOTE_RANDOM: return "random";
        case S_FOLLOW_GOLD: return "gold"; case S_FOLLOW_LAPIS: return "lapis"; case S_FOLLOW_CARN: return "carnelian";
        case S_MACRO1: case S_MACRO2: case S_MACRO3: case S_MACRO4: return "macro";
        default: break;
    }
    if (s >= S_CA1_DENSITY && s <= S_CA1_BIRTH) return "wolf1";
    if (s >= S_CA2_DENSITY && s <= S_CA2_BIRTH) return "wolf2";
    return "mod";
}

inline int destIndexOf(int paramIndex) {
    const auto& l = KazgrunProcessor::destList();
    for (size_t k = 0; k < l.size(); ++k) if (l[k] == paramIndex) return (int)k;
    return 0;
}

inline juce::RangedAudioParameter& param(KazgrunProcessor& p, const juce::String& id) {
    auto* rp = p.apvts.getParameter(id);
    jassert(rp != nullptr);
    return *rp;
}
inline float rawParam(KazgrunProcessor& p, const juce::String& id) { return p.apvts.getRawParameterValue(id)->load(); }
inline void setParamPlain(KazgrunProcessor& p, const juce::String& id, float plain, bool gesture = true) {
    auto& rp = param(p, id);
    if (gesture) rp.beginChangeGesture();
    rp.setValueNotifyingHost(rp.convertTo0to1(plain));
    if (gesture) rp.endChangeGesture();
}
inline int paramIndexOf(const juce::String& id) {
    for (int i = 0; i < kz::NUM_PARAMS; ++i) if (id == kz::paramInfo(i).id) return i;
    return -1;
}

// Number of matrix slots that currently route something.
inline int usedSlots(KazgrunProcessor& p) {
    int used = 0;
    for (int n = 0; n < kz::kNumSlots; ++n) {
        const juce::String b = "mm" + juce::String(n + 1);
        used += rawParam(p, b + "_src") > 0.5f && rawParam(p, b + "_dest") > 0.5f && rawParam(p, b + "_amt") != 0.f;
    }
    return used;
}

// ---------------------------------------------------------------- Knob
class Knob : public juce::Component, public juce::DragAndDropTarget, public juce::TooltipClient {
public:
    Knob(KazgrunProcessor& p, const juce::String& id, const juce::String& label = {}, float bodyRadius = 20.f)
        : proc(p), prm(param(p, id)), text(label.isEmpty() ? prm.getName(14) : label), r(bodyRadius),
          att(prm, [this](float) { repaint(); }, nullptr) {
        index = paramIndexOf(id);
        discrete = index >= 0 && kz::paramInfo(index).kind != kz::Kind::F;
        bipolar = index >= 0 && kz::paramInfo(index).min < 0 && kz::paramInfo(index).max > 0;
        isRule = id.endsWith("_rule");
        att.sendInitialUpdate();
        setRepaintsOnMouseActivity(true);
    }
    static int cellHeight(float r) { return (int)(2 * (r + 12)) + 30; }
    int preferredHeight() const { return cellHeight(r); }
    void setDisabledLook(bool b) { off = b; repaint(); }
    // knob at the left, label and value to its right (header, heart strip)
    void setInline(bool b) { inl = b; repaint(); }

    juce::String getTooltip() override {
        if (isRule) { const int r = (int)prm.convertFrom0to1(prm.getValue()); return prm.getName(40) + ": " + juce::String(r) + " (" + kz::ruleClassName(kz::ruleClass(r)) + ")"; }
        return prm.getName(40) + ": " + prm.getCurrentValueAsText();
    }

    void paint(juce::Graphics& g) override {
        const auto c = centre();
        const float v = prm.getValue();
        const bool hot = isMouseOverOrDragging();
        drawKnob(g, c, r, v, bipolar, hot, off);
        paintMod(g, c, v);
        if (dragOver) { g.setColour(col::ether.withAlpha(0.7f)); g.drawEllipse(c.x - r - 3, c.y - r - 3, (r + 3) * 2, (r + 3) * 2, 1.5f); }
        if (inl) {
            const float x = c.x + r + 12.f;
            g.setColour(col::muted); g.setFont(Fonts::get().label(11.f));
            g.drawText(text, juce::Rectangle<float>(x, c.y - 15, getWidth() - x, 14), juce::Justification::centredLeft, false);
            g.setColour(dragging ? col::value : col::text); g.setFont(Fonts::get().value(12.f));
            g.drawText(prm.getCurrentValueAsText(), juce::Rectangle<float>(x, c.y, getWidth() - x + 8, 15), juce::Justification::centredLeft, false);
            return;
        }
        const float top = c.y + r + 12.f;
        g.setColour(col::muted.withMultipliedAlpha(off ? 0.5f : 1.f));
        g.setFont(Fonts::get().label(11.f));
        g.drawText(text, juce::Rectangle<float>(-6, top, getWidth() + 12.f, 14), juce::Justification::centred, false);
        g.setColour(dragging ? col::value : col::text.withMultipliedAlpha(off ? 0.5f : 1.f));
        g.setFont(Fonts::get().value(dragging ? 13.f : 12.f));
        g.drawText(prm.getCurrentValueAsText(), juce::Rectangle<float>(-8, top + 14, getWidth() + 16.f, 15), juce::Justification::centred, false);
        if (isRule) {   // incrementer: step to the previous / next rule
            for (int d = 0; d < 2; ++d) {
                const auto a = arrowArea(d == 1);
                juce::Path t; const float cx = a.getCentreX(), cy = a.getCentreY();
                if (d == 0) t.addTriangle(cx + 3, cy - 4.5f, cx + 3, cy + 4.5f, cx - 3.5f, cy);
                else t.addTriangle(cx - 3, cy - 4.5f, cx - 3, cy + 4.5f, cx + 3.5f, cy);
                g.setColour((hotArrow == d ? col::value : col::muted).withMultipliedAlpha(off ? 0.5f : 1.f));
                g.fillPath(t);
            }
        }
    }
    juce::Rectangle<float> arrowArea(bool right) const {
        const auto c = centre(); const float top = c.y + r + 12.f + 14.f;
        return right ? juce::Rectangle<float>((float)getWidth() - 16.f, top - 2, 16.f, 19.f) : juce::Rectangle<float>(0.f, top - 2, 16.f, 19.f);
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const int h = !isRule ? -1 : arrowArea(false).contains(e.position) ? 0 : arrowArea(true).contains(e.position) ? 1 : -1;
        if (h != hotArrow) { hotArrow = h; repaint(); }
    }
    void mouseExit(const juce::MouseEvent&) override { if (hotArrow != -1) { hotArrow = -1; repaint(); } }
    void stepRuleBy(int dir) {
        const int r = (int)std::round(prm.convertFrom0to1(prm.getValue()));
        att.setValueAsCompleteGesture((float)kz::stepRule(r, dir, rawParam(proc, "rule_distinct") > 0.5f));
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        if (isRule && arrowArea(false).contains(e.position)) { stepRuleBy(-1); return; }
        if (isRule && arrowArea(true).contains(e.position)) { stepRuleBy(1); return; }
        dragging = true; startNorm = prm.getValue(); startPos = e.position;
        att.beginGesture();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (!dragging) return;
        const float sens = e.mods.isShiftDown() ? 1200.f : 220.f;
        const float d = ((startPos.y - e.position.y) + (e.position.x - startPos.x) * 0.5f) / sens;
        if (e.mods.isShiftDown() != fine) { fine = e.mods.isShiftDown(); startNorm = prm.getValue(); startPos = e.position; return; }
        setNorm(startNorm + d, true);
    }
    void mouseUp(const juce::MouseEvent&) override { if (dragging) { att.endGesture(); dragging = false; repaint(); } }
    void mouseDoubleClick(const juce::MouseEvent&) override { att.setValueAsCompleteGesture(prm.convertFrom0to1(prm.getDefaultValue())); }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        const float dir = (w.deltaY + w.deltaX) > 0 ? 1.f : -1.f;
        if (isRule) { stepRuleBy((int)dir); return; }
        float step = e.mods.isShiftDown() ? 0.002f : 0.01f;
        if (discrete) step = 1.f / juce::jmax(1.f, prm.getNormalisableRange().end - prm.getNormalisableRange().start);
        att.beginGesture(); setNorm(prm.getValue() + dir * step, true); att.endGesture();
    }

    // drop a mod source chip here: route it to this parameter in a free slot
    bool isInterestedInDragSource(const SourceDetails& d) override { return index >= 0 && d.description.toString().startsWith("modsrc:") && !discrete; }
    void itemDragEnter(const SourceDetails&) override { dragOver = true; repaint(); }
    void itemDragExit(const SourceDetails&) override { dragOver = false; repaint(); }
    void itemDropped(const SourceDetails& d) override {
        dragOver = false;
        const int src = d.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue();
        const int destIdx = destIndexOf(index);
        int slot = -1;
        for (int s = 0; s < kz::kNumSlots && slot < 0; ++s) {
            const juce::String base = "mm" + juce::String(s + 1);
            if ((int)rawParam(proc, base + "_src") == src && (int)rawParam(proc, base + "_dest") == destIdx) slot = s;
        }
        for (int s = 0; s < kz::kNumSlots && slot < 0; ++s) {
            const juce::String base = "mm" + juce::String(s + 1);
            if ((int)rawParam(proc, base + "_src") == 0 || rawParam(proc, base + "_amt") == 0.f) slot = s;
        }
        if (slot < 0) return;
        const juce::String base = "mm" + juce::String(slot + 1);
        setParamPlain(proc, base + "_src", (float)src);
        setParamPlain(proc, base + "_dest", (float)destIdx);
        if (rawParam(proc, base + "_amt") == 0.f) setParamPlain(proc, base + "_amt", 0.3f);
        repaint();
    }

private:
    juce::Point<float> centre() const { return inl ? juce::Point<float>(r + 11.f, getHeight() * 0.5f) : juce::Point<float>(getWidth() * 0.5f, r + 12.f); }
    void setNorm(float n, bool inGesture) {
        n = juce::jlimit(0.f, 1.f, n);
        float plain = prm.convertFrom0to1(n);
        if (discrete) plain = std::round(plain);
        if (isRule && rawParam(proc, "rule_distinct") > 0.5f) plain = (float)kz::nearestDistinct((int)plain);
        if (inGesture) att.setValueAsPartOfGesture(plain); else att.setValueAsCompleteGesture(plain);
    }
    void paintMod(juce::Graphics& g, juce::Point<float> c, float v) {
        if (index < 0 || discrete) return;
        const int destIdx = destIndexOf(index);
        float depth = 0.f;
        for (int s = 0; s < kz::kNumSlots; ++s) {
            const juce::String base = "mm" + juce::String(s + 1);
            if ((int)rawParam(proc, base + "_src") == 0 || (int)rawParam(proc, base + "_dest") != destIdx) continue;
            depth += rawParam(proc, base + "_amt");
        }
        if (depth == 0.f) return;
        const float a0 = -0.75f * juce::MathConstants<float>::pi, a1 = 0.75f * juce::MathConstants<float>::pi;
        const float ar = r + 5.f;
        auto ang = [&](float x) { return a0 + juce::jlimit(0.f, 1.f, x) * (a1 - a0); };
        juce::Path arc; arc.addCentredArc(c.x, c.y, ar + 5.f, ar + 5.f, 0, ang(juce::jmin(v, v + depth)), ang(juce::jmax(v, v + depth)), true);
        g.setColour(col::ether.withMultipliedAlpha(off ? 0.4f : 1.f));
        g.strokePath(arc, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float live = proc.engine.modView[index].load(std::memory_order_relaxed);
        if (live != 0.f) {
            const float a = ang(v + live);
            const juce::Point<float> p(c.x + std::sin(a) * ar, c.y - std::cos(a) * ar);
            g.setColour(col::ether); g.fillEllipse(p.x - 3, p.y - 3, 6, 6);
            g.setColour(col::voidBg); g.drawEllipse(p.x - 3, p.y - 3, 6, 6, 1.f);
        }
    }
    void showMenu() {
        juce::PopupMenu m;
        m.addSectionHeader(prm.getName(40));
        m.addItem(1, "Reset to default");
        const int destIdx = destIndexOf(index);
        bool modded = false;
        for (int s = 0; s < kz::kNumSlots; ++s)
            modded |= (int)rawParam(proc, "mm" + juce::String(s + 1) + "_dest") == destIdx && (int)rawParam(proc, "mm" + juce::String(s + 1) + "_src") != 0;
        m.addItem(2, "Remove modulation", index >= 0 && modded);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, destIdx](int res) {
            if (res == 1) att.setValueAsCompleteGesture(prm.convertFrom0to1(prm.getDefaultValue()));
            if (res == 2)
                for (int s = 0; s < kz::kNumSlots; ++s)
                    if ((int)rawParam(proc, "mm" + juce::String(s + 1) + "_dest") == destIdx) setParamPlain(proc, "mm" + juce::String(s + 1) + "_amt", 0.f);
            repaint();
        });
    }

    KazgrunProcessor& proc;
    juce::RangedAudioParameter& prm;
    juce::String text;
    float r;
    juce::ParameterAttachment att;
    int index = -1;
    bool discrete = false, bipolar = false, off = false, inl = false, dragging = false, dragOver = false, fine = false, isRule = false;
    int hotArrow = -1;
    float startNorm = 0;
    juce::Point<float> startPos;
};

// ---------------------------------------------------------------- Segmented control (<= 5 options)
class Segment : public juce::Component {
public:
    // bound to a choice / bool parameter
    Segment(KazgrunProcessor& p, const juce::String& id, juce::StringArray labels = {}) {
        auto& prm = param(p, id);
        if (labels.isEmpty()) {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(&prm)) labels = c->choices;
            else labels = { "Off", "On" };
        }
        items = labels;
        att = std::make_unique<juce::ParameterAttachment>(prm, [this](float v) { selected = juce::roundToInt(v); repaint(); if (onChange) onChange(selected); }, nullptr);
        att->sendInitialUpdate();
    }
    // local (UI state only)
    explicit Segment(juce::StringArray labels, int initial = 0) : items(std::move(labels)), selected(initial) {}
    std::function<void(int)> onChange;
    int getSelected() const { return selected; }
    void setSelected(int i) { selected = i; repaint(); if (onChange) onChange(i); }
    int preferredWidth() const {
        int w = 0; auto f = Fonts::get().label(12.f);
        for (auto& s : items) w += juce::jmax(34, (int)juce::GlyphArrangement::getStringWidth(f, s) + 20);
        return w + 4;
    }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, 7.f);
        g.setColour(col::border); g.drawRoundedRectangle(r, 7.f, 1.f);
        auto f = Fonts::get().label(12.f);
        float x = r.getX() + 2;
        const float scale = (r.getWidth() - 4) / ((float)preferredWidth() - 4.f);
        cells.clearQuick();
        for (int i = 0; i < items.size(); ++i) {
            const float w = juce::jmax(34.f, (float)juce::GlyphArrangement::getStringWidth(f, items[i]) + 20.f) * scale;
            const auto cell = juce::Rectangle<float>(x, r.getY() + 2, w, r.getHeight() - 4);
            if (i == selected) { g.setColour(col::value); g.fillRoundedRectangle(cell, 5.f); }
            else if (i > 0 && i - 1 != selected) { g.setColour(col::border.withAlpha(0.5f)); g.drawVerticalLine((int)x, cell.getY() + 5, cell.getBottom() - 5); }
            g.setColour(i == selected ? juce::Colour(0xff1a1209) : col::text);
            g.setFont(f);
            g.drawText(items[i], cell, juce::Justification::centred, false);
            cells.add(cell);
            x += w;
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        for (int i = 0; i < cells.size(); ++i)
            if (cells[i].contains(e.position)) {
                if (att) att->setValueAsCompleteGesture((float)i); else setSelected(i);
                return;
            }
    }
private:
    std::unique_ptr<juce::ParameterAttachment> att;
    juce::StringArray items;
    juce::Array<juce::Rectangle<float>> cells;
    int selected = 0;
};

// ---------------------------------------------------------------- Toggle pill
class Toggle : public juce::Component {
public:
    Toggle(KazgrunProcessor& p, const juce::String& id, juce::String label)
        : text(std::move(label)), att(param(p, id), [this](float v) { on = v > 0.5f; repaint(); if (onChange) onChange(on); }, nullptr) { att.sendInitialUpdate(); }
    std::function<void(bool)> onChange;
    bool isOn() const { return on; }
    int preferredWidth() const { return (int)juce::GlyphArrangement::getStringWidth(Fonts::get().label(12.f), text) + 40; }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, r.getHeight() * 0.5f);
        g.setColour(on ? col::value.withAlpha(0.8f) : col::border); g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.f);
        const float d = 12.f;
        const auto led = juce::Rectangle<float>(r.getX() + 9, r.getCentreY() - d / 2, d, d);
        if (on) { g.setColour(col::value.withAlpha(0.3f)); g.fillEllipse(led.expanded(3)); }
        g.setColour(on ? col::value : col::track); g.fillEllipse(led);
        g.setColour(col::text); g.setFont(Fonts::get().label(12.f));
        g.drawText(text, r.withTrimmedLeft(d + 14).withTrimmedRight(8), juce::Justification::centred, false);
    }
    void mouseDown(const juce::MouseEvent&) override { att.setValueAsCompleteGesture(on ? 0.f : 1.f); }
private:
    juce::String text;
    juce::ParameterAttachment att;
    bool on = false;
};

// ---------------------------------------------------------------- Dropdown (> 5 options)
class Dropdown : public juce::Component {
public:
    Dropdown(KazgrunProcessor& p, const juce::String& id, juce::StringArray items = {}) {
        auto& prm = param(p, id);
        if (items.isEmpty()) {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(&prm)) items = c->choices;
            else {
                const auto rg = prm.getNormalisableRange();
                for (int v = (int)rg.start; v <= (int)rg.end; ++v) items.add(juce::String(v));
            }
        }
        box.addItemList(items, 1);
        box.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(box);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, id, box);
    }
    void resized() override { box.setBounds(getLocalBounds()); }
    juce::ComboBox box;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

// ---------------------------------------------------------------- Stepper (counts)
class Stepper : public juce::Component {
public:
    Stepper(KazgrunProcessor& p, const juce::String& id)
        : proc(p), isRule(id.endsWith("_rule")), prm(param(p, id)), att(prm, [this](float v) { value = juce::roundToInt(v); repaint(); }, nullptr) { att.sendInitialUpdate(); }
    static constexpr int kWidth = 96;
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, 7.f);
        g.setColour(col::border); g.drawRoundedRectangle(r, 7.f, 1.f);
        const float b = r.getHeight();
        g.setColour(col::border.withAlpha(0.6f));
        g.drawVerticalLine((int)(r.getX() + b), r.getY() + 4, r.getBottom() - 4);
        g.drawVerticalLine((int)(r.getRight() - b), r.getY() + 4, r.getBottom() - 4);
        g.setColour(col::text); g.setFont(Fonts::get().label(15.f));
        g.drawText(juce::String::fromUTF8("\xe2\x88\x92"), r.withWidth(b), juce::Justification::centred);
        g.drawText("+", r.withTrimmedLeft(r.getWidth() - b), juce::Justification::centred);
        g.setFont(Fonts::get().value(12.f));
        g.drawText(juce::String(value), r.reduced(b, 0), juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const auto rg = prm.getNormalisableRange();
        const int dir = e.x < getHeight() ? -1 : e.x > getWidth() - getHeight() ? 1 : 0;
        if (dir != 0) stepBy(dir);
    }
    void stepBy(int dir) {
        const auto rg = prm.getNormalisableRange();
        if (isRule) { att.setValueAsCompleteGesture((float)kz::stepRule(value, dir, rawParam(proc, "rule_distinct") > 0.5f)); return; }
        att.setValueAsCompleteGesture((float)juce::jlimit((int)rg.start, (int)rg.end, value + dir));
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        stepBy(w.deltaY > 0 ? 1 : -1);
    }
private:
    KazgrunProcessor& proc;
    bool isRule;
    juce::RangedAudioParameter& prm;
    juce::ParameterAttachment att;
    int value = 0;
};

// ---------------------------------------------------------------- 32 px icon button
class IconButton : public juce::Component, public juce::SettableTooltipClient {
public:
    IconButton(juce::String sigilName, juce::String tip = {}) : sigil(std::move(sigilName)) { setTooltip(tip); setRepaintsOnMouseActivity(true); }
    std::function<void()> onClick;
    juce::Colour colour = col::value;
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(1.f);
        const float d = juce::jmin(r.getWidth(), r.getHeight());
        const auto c = r.withSizeKeepingCentre(d, d);
        g.setColour(col::field); g.fillEllipse(c);
        g.setColour(isMouseOver() ? col::rim : col::border); g.drawEllipse(c, 1.f);
        drawSigil(g, sigil, c.reduced(d * 0.27f), colour);
    }
    void mouseUp(const juce::MouseEvent& e) override { if (onClick && getLocalBounds().contains(e.getPosition())) onClick(); }
private:
    juce::String sigil;
};

// ---------------------------------------------------------------- Mod source chip (drag onto a knob)
class SourceGlyph : public juce::Component, public juce::SettableTooltipClient {
public:
    SourceGlyph(int src, juce::String label) : source(src), text(std::move(label)) {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        setTooltip("Drag onto a knob to modulate it");
    }
    int preferredWidth() const { return (int)juce::GlyphArrangement::getStringWidth(Fonts::get().label(12.f), text) + 40; }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        fillField(g, r, r.getHeight() * 0.5f);
        g.setColour(col::ether.withAlpha(0.6f)); g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.f);
        drawSigil(g, sourceSigil(source), { r.getX() + 8, r.getCentreY() - 8, 16, 16 }, col::ether);
        g.setColour(col::text); g.setFont(Fonts::get().label(12.f));
        g.drawText(text, r.withTrimmedLeft(28).withTrimmedRight(8), juce::Justification::centredLeft, false);
    }
    void mouseDrag(const juce::MouseEvent&) override {
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor(this))
            if (!c->isDragAndDropActive()) c->startDragging("modsrc:" + juce::String(source), this);
    }
private:
    int source;
    juce::String text;
};

} // namespace kzui
