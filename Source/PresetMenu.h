// Knight Station KNS 282 — Knightsnare
// Preset menu: a large smoked-glass dot-matrix display (same dots as the preset screen) that opens over the panel.
// Three category columns at a time, the actions on top, and naming / delete confirmation right in the display.
#pragma once
#include "UiLayout.h"
#include <JuceHeader.h>
#include "PluginProcessor.h"

class PresetMenu : public juce::Component, private juce::Timer
{
public:
    enum class Mode { browse, saveAs, rename, confirmDelete };
    explicit PresetMenu (KnightStationProcessor&);

    void open (Mode m = Mode::browse);               // shows the current preset's category
    void close();
    void showCategory (int c) { selCat = juce::jlimit (0, juce::jmax (0, numCategories() - 1), c); firstRow = 0; repaint(); }   // list a category (keeps the current preset)
    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // grid
    // left: every category (18 + User fit); right: the chosen category's presets in one column that
    // scrolls when the category has more than fit
    static constexpr int kCols = 52, kRows = 25, kListRow = 6, kVisible = 19;
    static constexpr int kCatW = 27, kColA = 29, kNameW = 21, kBarCol = 51;
    static constexpr float kPitch = 4.0f, kRowDots = 11.0f;      // 2x panel pixels
    static juce::Rectangle<float> panelArea();                    // in 2x panel pixels

private:
    void timerCallback() override { repaint(); }
    juce::AffineTransform toScreen() const { return juce::AffineTransform::scale ((float) getWidth() / (float) ui::kW); }
    juce::Point<float> to2x (juce::Point<float> p) const { return p * ((float) ui::kW / (float) getWidth()); }
    bool cellAt (juce::Point<float> p2x, int& cell, int& row) const;
    juce::Rectangle<float> cellRect (int c0, int c1, int row) const;

    std::vector<int> presetsIn (int category) const;   // indices into presets.all()
    int categoryOf (int presetIndex) const;
    int numCategories() const { return (int) cats.size(); }
    void scrollToCurrent();
    void say (const juce::String& text);
    void action (const juce::String& id);
    void commitName();
    void loadFile();

    KnightStationProcessor& proc;
    std::vector<std::string> cats;
    Mode mode = Mode::browse;
    int selCat = 0;               // category shown on the right
    int firstRow = 0;             // scroll position of the preset column
    void scrollBy (int rows);
    int hoverRow = -1, hoverCell = -1;
    juce::String nameText, note;
    double noteUntil = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};
