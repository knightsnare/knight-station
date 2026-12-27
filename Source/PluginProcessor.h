// Knight Station KNS 282 — Knightsnare
#pragma once
#include <JuceHeader.h>
#include "DSP/KS282FactoryPresets.h"

class KnightStationProcessor : public juce::AudioProcessor
{
public:
    KnightStationProcessor();
    ~KnightStationProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Knight Station"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    // Host programs = the 300 factory presets
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the editor ----
    juce::AudioProcessorValueTreeState apvts;
    ks282::PresetManager presets;

    ks282::Params currentParams() const;          // panel state as the engine sees it
    void applyParams (const ks282::Params& p);    // set every parameter (notifies the host)
    bool loadPreset (int index);                  // index into presets.all()
    bool stepPreset (int dir);
    void initPanel();
    bool isModified() const;
    void requestPushToSet() { pushRequest.store (true); }
    bool echoPending() const { return engine.echoPending(); }
    float getPeakDb() const { return engine.getPeakDb(); }

    // Preset data is touched by the panel (message thread) and by the host (state save/restore, programs),
    // which some DAWs call from their own threads. Every preset read/write holds this lock; the audio thread never does.
    juce::CriticalSection presetLock;
    std::atomic<int> uiWidth { 0 };               // editor size, saved with the session (0 = default)

    bool directLock = false;
    bool showingInit = false;                     // INIT pressed: the screen shows INIT until a preset is loaded
    juce::String userPresetFolder() const;

    // knob <-> panel scale (the printed marks). Angles in degrees, -135 .. +135.
    static float valueToAngle (const juce::String& id, float value);
    static float angleToValue (const juce::String& id, float angleDeg);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    ks282::Engine engine;
    std::atomic<bool> pushRequest { false }, latchOnNextBlock { true };
    juce::AudioBuffer<float> scratch;

    struct P { std::atomic<float>* input, *lfcut, *hfcut, *direct, *taps[4], *feedback, *dry, *echomode, *medium,
                                    *program, *echotime, *power, *output, *modoff, *clock, *x10, *program2; } p {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnightStationProcessor)
};
