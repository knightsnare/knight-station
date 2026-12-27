// Knight Station KNS 282 — Knightsnare
#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UiLayout.h"
#include "PresetMenu.h"

class KnightStationEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    void tickForRender() { timerCallback(); }   // offline rendering (walkthrough video, tests): one UI timer tick
    explicit KnightStationEditor (KnightStationProcessor&);
    ~KnightStationEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;

    // panel state the editor shows (also used by the test renderer)
    struct View
    {
        float angle[std::size (ui::kKnobs)] {};
        bool pressed[std::size (ui::kButtons)] {};
        bool lit[std::size (ui::kLeds)] {};
        juce::String line1, name, line3;
        bool screenOn = true;
        bool operator== (const View& o) const;
    };

private:
    void timerCallback() override;
    View computeView() const;
    juce::AffineTransform toScreen() const { return juce::AffineTransform::scale ((float) getWidth() / (float) ui::kW); }
    juce::Rectangle<int> screenRect (ui::R r, int pad = 2) const;
    int knobAt (juce::Point<float> p2x) const;
    int buttonAt (juce::Point<float> p2x) const;
    juce::Point<float> to2x (juce::Point<float> p) const { return p * ((float) ui::kW / (float) getWidth()); }
    void pressButton (int index);
    void releaseButton (int index);
    void setKnobFromAngle (int k, float angle);
    void showPresetMenu (PresetMenu::Mode m = PresetMenu::Mode::browse);
    void drawScreen (juce::Graphics& g, const View& v) const;

    KnightStationProcessor& proc;
    juce::Image base, glassShadow;
    std::vector<juce::Image> collarImg, topImg, rimImg, glossImg, btnImg, ledImg;
    View shown;
    int dragKnob = -1, heldButton = -1;
    float dragStartAngle = 0.0f;
    juce::Point<float> dragStart;
    PresetMenu menu;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnightStationEditor)
    bool constructing = false;
    static constexpr int kDefaultWidth = 1150;   // opens at this width (points) the first time
};
