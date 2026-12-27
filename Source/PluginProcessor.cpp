// Knight Station KNS 282 — Knightsnare
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace ks282;

static const char* kTapIds[4] = { "taps12", "taps34", "taps56", "taps78" };
static const char* kStartupPreset = "Space Station Hall";

juce::AudioProcessorValueTreeState::ParameterLayout KnightStationProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    auto fl = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit, int dec)
    {
        v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.0f), def,
            AudioParameterFloatAttributes().withLabel (unit)
                .withStringFromValueFunction ([dec] (float x, int) { return String (x, dec); })));
    };
    auto bl = [&] (const char* id, const char* name, bool def, const char* off, const char* on)
    {
        v.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def,
            AudioParameterBoolAttributes().withStringFromValueFunction ([off, on] (bool b, int) { return String (b ? on : off); })));
    };
    fl ("input",    "Input Level", 0.0f, 10.0f, 5.0f, "", 1);
    // EQ dials: 15 dB cut .. 0 (flat) .. +6 dB boost (ids kept from v1.x; old sessions are converted on load)
    fl ("lfcut",    "LF EQ",     -15.0f, 6.0f, 0.0f, "dB", 1);
    fl ("hfcut",    "HF EQ",     -15.0f, 6.0f, 0.0f, "dB", 1);
    fl ("direct",   "Direct",      0.0f, 1.0f,  1.0f, "", 3);
    fl ("taps12",   "Taps 1 & 2",  0.0f, 1.0f,  4.0f / 6.0f, "", 3);
    fl ("taps34",   "Taps 3 & 4",  0.0f, 1.0f,  4.0f / 6.0f, "", 3);
    fl ("taps56",   "Taps 5 & 6",  0.0f, 1.0f,  4.0f / 6.0f, "", 3);
    fl ("taps78",   "Taps 7 & 8",  0.0f, 1.0f,  4.0f / 6.0f, "", 3);
    fl ("feedback", "Reverb/Echo Feedback", 0.0f, 10.0f, 5.0f, "", 2);
    bl ("dry",      "Mixed / Dry",   false, "Mixed", "Dry");
    bl ("echomode", "Reverb / Echo", false, "Reverb", "Echo");
    bl ("medium",   "Reverb Program", true, "Long", "Medium");
    {
        StringArray names; for (auto& a : kAudition) names.add (a.name);
        v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "program", 1 }, "Audition Program", names, 1));
    }
    v.push_back (std::make_unique<AudioParameterInt> (ParameterID { "echotime", 1 }, "Echo Delay Time", 0, 255, 120,
                                                      AudioParameterIntAttributes().withLabel ("ms")));
    bl ("power",    "Power", true, "Off", "On");
    fl ("output",   "Output", -12.0f, 12.0f, 0.0f, "dB", 1);
    bl ("modoff",   "J1 Mod Off", false, "Off", "On");
    bl ("clock",    "Modern Clock", false, "1978 (16 kHz)", "Modern (32 kHz)");
    bl ("x10",      "Delay 10x", false, "Off", "On");
    {
        StringArray names { "None" }; for (auto& a : kAudition) names.add (a.name);
        v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "program2", 1 }, "Audition Program 2", names, 0));
    }
    return { v.begin(), v.end() };
}

KnightStationProcessor::KnightStationProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KnightStation", createLayout())
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    p.input = g ("input"); p.lfcut = g ("lfcut"); p.hfcut = g ("hfcut"); p.direct = g ("direct");
    for (int i = 0; i < 4; ++i) p.taps[i] = g (kTapIds[i]);
    p.feedback = g ("feedback"); p.dry = g ("dry"); p.echomode = g ("echomode"); p.medium = g ("medium");
    p.program = g ("program"); p.echotime = g ("echotime"); p.power = g ("power"); p.output = g ("output"); p.modoff = g ("modoff"); p.clock = g ("clock"); p.x10 = g ("x10"); p.program2 = g ("program2");

    presets.setFactory (kFactoryPresets, (int) (sizeof (kFactoryPresets) / sizeof (kFactoryPresets[0])));
    presets.setUserFolder (userPresetFolder().toStdString());
    // a fresh instance opens on the flagship preset (a saved session replaces this in setStateInformation)
    const int start = presets.findByName (kStartupPreset);
    loadPreset (start >= 0 ? start : 0);
}

juce::String KnightStationProcessor::userPresetFolder() const
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Knightsnare").getChildFile ("Knight Station").getChildFile ("Presets").getFullPathName();
}

bool KnightStationProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

void KnightStationProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (currentParams());
    engine.prepare (sampleRate);
    engine.setParams (currentParams());
    engine.pushToSet();                      // the echo tap starts at the knob's setting
    scratch.setSize (4, juce::jmax (1, samplesPerBlock), false, false, true);   // 0-1 output, 2-3 cleaned input
    setLatencySamples (0);                   // the direct path is not delayed; the wet taps are compensated inside
}

Params KnightStationProcessor::currentParams() const
{
    Params q;
    q.inputLevel = p.input->load();
    q.lfEqDb = p.lfcut->load(); q.hfEqDb = p.hfcut->load();
    q.directDial = p.direct->load();
    for (int i = 0; i < 4; ++i) q.tapDial[i] = p.taps[i]->load();
    q.feedback = p.feedback->load();
    q.mixed = p.dry->load() < 0.5f;
    q.reverb = p.echomode->load() < 0.5f;
    q.longProg = p.medium->load() < 0.5f;
    q.audition = juce::jlimit (0, 15, (int) std::lround (p.program->load()));
    q.echoKnob = juce::jlimit (0, 255, (int) std::lround (p.echotime->load()));
    q.power = p.power->load() >= 0.5f;
    q.outputDb = p.output->load();
    q.modOff = p.modoff->load() >= 0.5f;
    q.modernClock = p.clock->load() >= 0.5f;
    q.x10 = p.x10->load() >= 0.5f;
    q.audition2 = juce::jlimit (0, 16, (int) std::lround (p.program2->load())) - 1;
    if (q.audition2 >= 0 && ((q.audition2 >> 3) != (q.audition >> 3) || q.audition2 == q.audition)) q.audition2 = -1;
    return q;
}

void KnightStationProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nin = getTotalNumInputChannels(), nout = getTotalNumOutputChannels();
    if (n <= 0 || buffer.getNumChannels() == 0) return;
    if (scratch.getNumSamples() < n) scratch.setSize (4, n, false, false, true);   // only if a host breaks its announced block size

    engine.setParams (currentParams());
    if (latchOnNextBlock.exchange (false) || pushRequest.exchange (false)) engine.pushToSet();

    // clean the input: a NaN / infinity from upstream would otherwise stay in the reverb memory for good,
    // and a wild level is limited to well past the converter's clip point
    float* cL = scratch.getWritePointer (2);
    float* cR = scratch.getWritePointer (3);
    const float* srcL = buffer.getReadPointer (0);
    const float* srcR = buffer.getReadPointer (nin > 1 && buffer.getNumChannels() > 1 ? 1 : 0);
    for (int i = 0; i < n; ++i)
    {
        const float a = srcL[i], b = srcR[i];
        cL[i] = std::isfinite (a) ? juce::jlimit (-64.0f, 64.0f, a) : 0.0f;
        cR[i] = std::isfinite (b) ? juce::jlimit (-64.0f, 64.0f, b) : 0.0f;
    }
    const float* inL = cL;
    const float* inR = cR;
    float* oL = scratch.getWritePointer (0);
    float* oR = scratch.getWritePointer (1);
    engine.process (inL, inR, oL, oR, n);

    if (nout >= 2 && buffer.getNumChannels() >= 2)
    {
        buffer.copyFrom (0, 0, scratch, 0, 0, n);
        buffer.copyFrom (1, 0, scratch, 1, 0, n);
        for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    }
    else
    {
        buffer.copyFrom (0, 0, scratch, 0, 0, n);
        buffer.addFrom (0, 0, scratch, 1, 0, n);
        buffer.applyGain (0, 0, n, 0.5f);
    }
}

void KnightStationProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // no latency, so bypass is the dry signal (mono input is sent to both outputs)
    if (getTotalNumInputChannels() == 1 && getTotalNumOutputChannels() > 1 && buffer.getNumChannels() > 1 && buffer.getNumSamples() > 0)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
}

// ---------------- panel <-> parameters ----------------
void KnightStationProcessor::applyParams (const Params& q)
{
    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    };
    set ("input", q.inputLevel); set ("lfcut", q.lfEqDb); set ("hfcut", q.hfEqDb); set ("direct", q.directDial);
    for (int i = 0; i < 4; ++i) set (kTapIds[i], q.tapDial[i]);
    set ("feedback", q.feedback);
    set ("dry", q.mixed ? 0.0f : 1.0f); set ("echomode", q.reverb ? 0.0f : 1.0f); set ("medium", q.longProg ? 0.0f : 1.0f);
    set ("program", (float) q.audition); set ("echotime", (float) q.echoKnob);
    set ("power", q.power ? 1.0f : 0.0f);
    set ("output", juce::jlimit (-12.0f, 12.0f, q.outputDb));
    set ("modoff", q.modOff ? 1.0f : 0.0f);
    set ("clock", q.modernClock ? 1.0f : 0.0f);
    set ("x10", q.x10 ? 1.0f : 0.0f);
    set ("program2", (float) (q.audition2 + 1));
    latchOnNextBlock.store (true);     // a recalled setting takes its echo time straight away
}

bool KnightStationProcessor::loadPreset (int index)
{
    Params live = currentParams();
    {
        const juce::ScopedLock sl (presetLock);
        if (! presets.load (index, live, directLock)) return false;
        showingInit = false;
    }
    applyParams (live);
    return true;
}

bool KnightStationProcessor::stepPreset (int dir)
{
    Params live = currentParams();
    {
        const juce::ScopedLock sl (presetLock);
        if (! presets.step (dir, live, directLock)) return false;
        showingInit = false;
    }
    applyParams (live);
    return true;
}

void KnightStationProcessor::initPanel()
{
    Params q = PresetManager::initParams();
    const Params live = currentParams();
    q.power = live.power;
    {
        const juce::ScopedLock sl (presetLock);
        if (directLock) q.directDial = live.directDial;
        showingInit = true;
    }
    applyParams (q);
}

bool KnightStationProcessor::isModified() const
{
    const juce::ScopedLock sl (presetLock);
    if (presets.currentPreset() == nullptr) return false;
    Params live = currentParams();
    Params ref = presets.currentPreset()->p;
    ref.power = live.power;
    ref.outputDb = juce::jlimit (-12.0f, 12.0f, ref.outputDb);
    return ! sameParams (ref, live, directLock);
}

// ---------------- host programs ----------------
int KnightStationProcessor::getNumPrograms() { return (int) (sizeof (kFactoryPresets) / sizeof (kFactoryPresets[0])); }
int KnightStationProcessor::getCurrentProgram()
{
    const juce::ScopedLock sl (presetLock);
    const int i = presets.currentIndex();
    return i >= 0 && i < getNumPrograms() ? i : 0;
}
void KnightStationProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < getNumPrograms() && index != getCurrentProgram()) loadPreset (index);
}
const juce::String KnightStationProcessor::getProgramName (int index)
{
    return index >= 0 && index < getNumPrograms() ? juce::String (kFactoryPresets[index].name) : juce::String();
}

// ---------------- state ----------------
void KnightStationProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (presetLock);
        state.setProperty ("presetName", presets.currentPreset() ? juce::String (presets.currentPreset()->name) : juce::String(), nullptr);
        state.setProperty ("category", juce::String (presets.categoryFilter()), nullptr);
        state.setProperty ("directLock", directLock, nullptr);
        state.setProperty ("showingInit", showingInit, nullptr);
    }
    if (const int w = uiWidth.load(); w > 0) state.setProperty ("uiWidth", w, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

static bool isLegacyState (const juce::ValueTree& state)
{
    const auto v = juce::StringArray::fromTokens (state.getProperty ("version", "1.0.0").toString(), ".", "");
    return v[0].getIntValue() < 1 || (v[0].getIntValue() == 1 && v[1].getIntValue() < 2);
}

void KnightStationProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);
    // re-apply every stored value exactly (a switch nudged to an in-between value would otherwise keep it)
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            const auto child = state.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid() && child.hasProperty ("value"))
            {
                float val = (float) child.getProperty ("value");
                // sessions saved before 1.2.0 stored the EQ dials as 0..10 dB of cut
                if ((rp->getParameterID() == "lfcut" || rp->getParameterID() == "hfcut") && isLegacyState (state))
                    val = -juce::jlimit (0.0f, 10.0f, val);
                rp->setValueNotifyingHost (rp->convertTo0to1 (val));
            }
        }
    uiWidth.store ((int) state.getProperty ("uiWidth", 0));
    {
        const juce::ScopedLock sl (presetLock);
        directLock = (bool) state.getProperty ("directLock", false);
        showingInit = (bool) state.getProperty ("showingInit", false);
        presets.setCategoryFilter (state.getProperty ("category", "").toString().toStdString());
        presets.scanUser();
        const auto name = state.getProperty ("presetName", "").toString();
        const int idx = name.isEmpty() ? -1 : presets.findByName (name.toStdString());
        if (idx >= 0)
        {
            Params dummy = currentParams();          // select it without changing the restored settings
            presets.load (idx, dummy, true);
        }
    }
    latchOnNextBlock.store (true);
}

// ---------------- knob scales ----------------
namespace
{
    struct Scale { std::vector<float> v, a; };
    const Scale* scaleFor (const juce::String& id)
    {
        static const Scale eq   { { -15, -8, 0, 3, 6 }, { -135, -50, 0, 50, 135 } };
        static const Scale echo { { 0, 30, 60, 90, 120, 150, 180, 240, 255 },
                                  { -135, -101.25f, -67.5f, -33.75f, 0, 33.75f, 67.5f, 101.25f, 135 } };
        if (id == "lfcut" || id == "hfcut") return &eq;
        if (id == "echotime") return &echo;
        return nullptr;
    }
    void rangeFor (const juce::String& id, float& lo, float& hi)
    {
        if (id == "input" || id == "feedback") { lo = 0; hi = 10; }
        else if (id == "output") { lo = -12; hi = 12; }
        else { lo = 0; hi = 1; }   // direct, taps
    }
}

float KnightStationProcessor::valueToAngle (const juce::String& id, float value)
{
    if (auto* s = scaleFor (id))
    {
        const auto& v = s->v; const auto& a = s->a; const bool desc = v.front() > v.back();
        for (size_t i = 0; i + 1 < v.size(); ++i)
        {
            const float v0 = v[i], v1 = v[i + 1];
            const bool inside = desc ? (value <= v0 && value >= v1) : (value >= v0 && value <= v1);
            if (inside) return a[i] + (a[i + 1] - a[i]) * (value - v0) / (v1 - v0);
        }
        return desc ? (value > v.front() ? a.front() : a.back()) : (value < v.front() ? a.front() : a.back());
    }
    float lo, hi; rangeFor (id, lo, hi);
    return -135.0f + 270.0f * juce::jlimit (0.0f, 1.0f, (value - lo) / (hi - lo));
}

float KnightStationProcessor::angleToValue (const juce::String& id, float ang)
{
    ang = juce::jlimit (-135.0f, 135.0f, ang);
    if (auto* s = scaleFor (id))
    {
        const auto& v = s->v; const auto& a = s->a;
        for (size_t i = 0; i + 1 < a.size(); ++i)
            if (ang >= a[i] && ang <= a[i + 1]) return v[i] + (v[i + 1] - v[i]) * (ang - a[i]) / (a[i + 1] - a[i]);
        return v.back();
    }
    float lo, hi; rangeFor (id, lo, hi);
    return lo + (hi - lo) * (ang + 135.0f) / 270.0f;
}

juce::AudioProcessorEditor* KnightStationProcessor::createEditor() { return new KnightStationEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KnightStationProcessor(); }
