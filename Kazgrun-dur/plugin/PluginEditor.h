#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Views.h"
#include "ui/Families.h"

namespace kzui {

// A module card: sigil + title, header widgets, an expand button, a graph
// and three or four front knobs at 40 px. Flat plate field.
class Card : public juce::Component {
public:
    Card(juce::String title, juce::String sigil, juce::Colour colour, bool expandable = true);
    template <class T, class... A> T* add(A&&... a) {
        auto c = std::make_unique<T>(std::forward<A>(a)...);
        T* raw = c.get(); addAndMakeVisible(*raw); owned.push_back(std::move(c)); return raw;
    }
    void paint(juce::Graphics&) override;
    void resized() override;

    std::vector<juce::Component*> header;   // right-aligned, before the expand button
    juce::Component* graph = nullptr;
    int graphWidth = 124;
    std::vector<std::vector<juce::Component*>> knobSets { {} };   // one set is visible
    int visibleSet = 0;
    void showSet(int i);
    std::function<void(juce::Rectangle<int>)> layout;   // replaces the default body layout
    std::function<void(juce::Graphics&)> painter;
    std::function<void()> onExpand;
    juce::String title, sigil;
    juce::Colour colour;
    bool dragHandle = false;
    std::function<void(const juce::MouseEvent&, int)> onHandle;   // 0 down, 1 drag, 2 up
    void mouseDown(const juce::MouseEvent& e) override { if (onHandle && e.x < 40 && e.y < 44) { handleActive = true; onHandle(e, 0); } }
    void mouseDrag(const juce::MouseEvent& e) override { if (handleActive) onHandle(e, 1); }
    void mouseUp(const juce::MouseEvent& e) override { if (handleActive) { handleActive = false; onHandle(e, 2); } }
private:
    bool handleActive = false;
    std::unique_ptr<IconButton> expand;
    std::vector<std::unique_ptr<juce::Component>> owned;
};

// A non-modal, draggable frosted pop-up (88% opaque over a blurred copy of
// the page) that holds a module's whole parameter set under its graph.
class Popup : public juce::Component {
public:
    Popup(KazgrunProcessor&, juce::String key, juce::String title, juce::String sigil);
    template <class T, class... A> T* own(A&&... a) {
        auto c = std::make_unique<T>(std::forward<A>(a)...);
        T* raw = c.get(); addAndMakeVisible(*raw); owned.push_back(std::move(c)); return raw;
    }
    struct Row { juce::String label, sigil; std::vector<juce::Component*> items; juce::Component* mini = nullptr; };
    std::vector<Row> rows;
    std::vector<juce::Component*> header;
    juce::Component* graph = nullptr; int graphH = 150;
    juce::Component* body = nullptr; int bodyW = 0, bodyH = 0;
    int maxW = 512;   // content wraps to stay clear of the XY orb
    void fit();
    void setBackdrop(juce::Image img) { backdrop = std::move(img); repaint(); }
    std::function<void()> onClose, onMoved;
    juce::String key;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    static int itemWidth(juce::Component*);
    int layoutRows(bool apply);   // returns the height used by the rows
    std::vector<int> rowTops, rowHeights;
    int rowsTop = 0;
    KazgrunProcessor& proc;
    juce::String title, sigil;
    std::unique_ptr<IconButton> close;
    juce::Image backdrop;
    juce::ComponentDragger dragger;
    bool draggingHeader = false;
    std::vector<std::unique_ptr<juce::Component>> owned;
};

class HeaderBar;
class FxRack;

// The whole one-page instrument at its design size (1600 x 1000).
class Content : public juce::Component {
public:
    explicit Content(KazgrunProcessor&);
    ~Content() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void tick(int frame);
    void togglePopup(const juce::String& key);
    void setReduceMotion(bool);
    std::function<void(float)> onScale;
private:
    friend class HeaderBar;
    Card* card(juce::String title, juce::String sigil, juce::Colour c, bool expandable = true);
    std::unique_ptr<Popup> build(const juce::String& key);
    void placePopup(Popup&);
    void keepClear(Popup&);
    void refreshBackdrop(Popup&);

    KazgrunProcessor& proc;
    juce::Image background;
    std::vector<std::unique_ptr<Card>> cards;
    Card *gold {}, *lapis {}, *carn {}, *macros {}, *heart {}, *wolfram {}, *vf {}, *env {}, *lfo {}, *arp {};
    std::unique_ptr<HeaderBar> headerBar;
    std::unique_ptr<XYOrb> xy;
    std::unique_ptr<FxRack> fx;
    std::map<juce::String, std::unique_ptr<Popup>> popups;
    std::vector<juce::Component*> live;   // repainted every frame
    WolframTablet* tablets[2] {};
    std::vector<GrainView*> grainViews;
    std::vector<WolframTablet*> popupTablets;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> followAtts; // card follows what is switched on
};

} // namespace kzui

class KazgrunEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer {
public:
    explicit KazgrunEditor(KazgrunProcessor&);
    ~KazgrunEditor() override;
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(kzui::col::voidBg); }
    void openPopup(const juce::String& key) { content.togglePopup(key); }
private:
    void timerCallback() override;
    KazgrunProcessor& proc;
    kzui::LookAndFeel lnf;
    kzui::Content content;
    juce::TooltipWindow tooltips { this, 600 };
    int frame = 0;
    bool iconSet = false;
};
