// Knight Station host test: loads the built VST3 the way a DAW does and tries to break it.
//   KSHostTest <plugin.vst3> [--audio] [--ui]
// --audio : host bypass, Power, reset / reactivation, NaN / infinity input, odd / empty blocks, mono and stereo
//           layouts, sample rates 44.1 - 192 kHz, fast preset (program) changes, automation and session saves from
//           other threads while audio runs, and a session save / restore into a fresh instance.
// --ui    : opens the editor, steps presets, resizes, and removes the instance with the editor never opened /
//           opened then closed / still open, then unloads the module. Every step is timed; a watchdog fails with
//           "HANG" if one takes more than 20 s.
// Exit code 0 only if every check passed.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <thread>
#include <cmath>
using namespace juce;

static int failures = 0;
static void check (bool ok, const String& what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! ok) ++failures; }

// ---------------------------------------------------------------- watchdog
static std::atomic<double> stepStarted { 0.0 };
static std::atomic<const char*> stepName { "start" };
static void beginStep (const char* n) { stepName = n; stepStarted = Time::getMillisecondCounterHiRes(); }
static void endStep() { std::printf ("    %-44s %8.1f ms\n", stepName.load(), Time::getMillisecondCounterHiRes() - stepStarted.load()); std::fflush (stdout); stepStarted = 0.0; }
static void startWatchdog()
{
    std::thread ([] {
        for (;;)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (250));
            const double t0 = stepStarted.load();
            if (t0 > 0.0 && Time::getMillisecondCounterHiRes() - t0 > 20000.0)
            {
                std::printf ("  FAIL  HANG: '%s' did not finish in 20 s\n", stepName.load()); std::fflush (stdout);
                std::_Exit (3);
            }
        }
    }).detach();
}

// ---------------------------------------------------------------- audio
struct Runner
{
    AudioPluginInstance& p;
    double sr, phase = 0.0;
    AudioBuffer<float> buf;
    Runner (AudioPluginInstance& pl, double rate) : p (pl), sr (rate) { buf.setSize (2, 8192); }
    // `seconds` of a 220 Hz tone; returns output RMS (dB) over the last `measure` seconds, +300 if any output is not finite
    double run (double seconds, int block = 512, double measure = 0.5, bool nanBurst = false, int channels = 2)
    {
        MidiBuffer midi; double acc = 0.0; long cnt = 0; bool bad = false, nanDone = false;
        const long total = (long) (seconds * sr), measFrom = total - (long) (measure * sr);
        long done = 0;
        while (done < total)
        {
            const int n = (int) jmin ((long) block, total - done);
            AudioBuffer<float> b (buf.getArrayOfWritePointers(), channels, 0, n);
            for (int i = 0; i < n; ++i)
            {
                const float x = 0.3f * (float) std::sin (phase); phase += 2.0 * MathConstants<double>::pi * 220.0 / sr;
                for (int c = 0; c < channels; ++c) b.setSample (c, i, x);
            }
            if (nanBurst && ! nanDone && done > total / 4 && n > 2)
            {
                b.setSample (0, n / 2, std::numeric_limits<float>::quiet_NaN());
                b.setSample (channels - 1, n / 3, std::numeric_limits<float>::infinity());
                b.setSample (0, n - 1, -std::numeric_limits<float>::infinity());
                nanDone = true;
            }
            p.processBlock (b, midi);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const double y = b.getSample (c, i);
                    if (! std::isfinite (y)) bad = true;
                    else if (done + i >= measFrom) { acc += y * y; ++cnt; }
                }
            done += n;
        }
        return bad ? 300.0 : 10.0 * std::log10 (acc / jmax (1L, cnt) + 1.0e-30);
    }
};

static AudioProcessorParameter* findParam (AudioPluginInstance& p, const String& name)
{
    for (auto* prm : p.getParameters()) if (prm->getName (64).equalsIgnoreCase (name)) return prm;
    return nullptr;
}

static std::unique_ptr<AudioPluginInstance> load (AudioPluginFormatManager& fm, const String& path, double sr = 48000.0, int block = 512,
                                                  AudioChannelSet set = AudioChannelSet::stereo())
{
    OwnedArray<PluginDescription> types; VST3PluginFormat fmt;
    fmt.findAllTypesForFile (types, path);
    if (types.isEmpty()) { check (false, "plugin found in " + path); return {}; }
    String err;
    auto inst = fm.createPluginInstance (*types[0], sr, block, err);
    if (inst == nullptr) { check (false, "instance created " + err); return {}; }
    auto layout = inst->getBusesLayout();
    if (layout.inputBuses.size() > 0) layout.inputBuses.getReference (0) = set;
    if (layout.outputBuses.size() > 0) layout.outputBuses.getReference (0) = set;
    if (! inst->setBusesLayout (layout)) { check (false, "layout accepted: " + set.getDescription()); return {}; }
    inst->setRateAndBufferSizeDetails (sr, block);
    inst->prepareToPlay (sr, block);
    return inst;
}

static bool near (double a, double b, double tol = 1.5) { return a < 200.0 && b < 200.0 && std::abs (a - b) < tol; }

static void audioTests (AudioPluginFormatManager& fm, const String& path)
{
    std::printf ("== audio\n");
    auto inst = load (fm, path); if (! inst) return;
    check (true, "loaded: " + inst->getName() + ", " + String (inst->getParameters().size()) + " parameters, "
                 + String (inst->getNumPrograms()) + " programs");
    Runner r (*inst, 48000.0);
    const double base = r.run (6.0, 512, 1.0);
    std::printf ("    processed level %.2f dB\n", base);
    check (base > -60.0 && base < 200.0, "processes audio, all output finite");

    if (auto* power = findParam (*inst, "Power"))
    {
        power->setValueNotifyingHost (0.0f); const double off = r.run (2.0);
        power->setValueNotifyingHost (1.0f); const double on = r.run (6.0, 512, 1.0);
        std::printf ("    power off %.2f dB, back on %.2f dB\n", off, on);
        check (near (on, base), "Power off/on: same level again");
        for (int k = 0; k < 10; ++k) { power->setValueNotifyingHost (0.0f); r.run (0.1); power->setValueNotifyingHost (1.0f); r.run (0.1); }
        check (near (r.run (6.0, 512, 1.0), base), "10 fast Power cycles: processing resumes");
    }
    else check (false, "Power parameter found");

    if (auto* byp = inst->getBypassParameter())
    {
        for (int k = 0; k < 20; ++k) { byp->setValueNotifyingHost (1.0f); r.run (0.15); byp->setValueNotifyingHost (0.0f); r.run (0.15); }
        check (near (r.run (6.0, 512, 1.0), base), "20 host bypass cycles: processing resumes at the same level");
    }
    else check (false, "host bypass parameter exposed");

    for (int k = 0; k < 5; ++k) { inst->reset(); r.run (0.2); inst->releaseResources(); inst->prepareToPlay (48000.0, 512); r.run (0.2); }
    check (near (r.run (6.0, 512, 1.0), base), "5 reset + deactivate/reactivate cycles: processing resumes");

    r.run (2.0, 512, 0.5, true);
    const double afterNan = r.run (6.0, 512, 1.0);
    std::printf ("    after NaN/inf input %.2f dB\n", afterNan);
    check (near (afterNan, base), "NaN / infinity input: output stays finite and recovers");

    check (near (r.run (4.0, 37, 1.0), base), "37-sample blocks: same level");
    check (near (r.run (4.0, 1, 1.0), base), "1-sample blocks: same level");
    { AudioBuffer<float> z (2, 0); MidiBuffer m; inst->processBlock (z, m); check (true, "zero-length block accepted"); }

    // fast program changes while playing (FL Studio and Reaper send these from their own threads)
    {
        const int np = inst->getNumPrograms();
        for (int k = 0; k < 200; ++k) { inst->setCurrentProgram ((k * 37) % jmax (1, np)); r.run (0.01, 128, 0.005); }
        const double lvl = r.run (2.0);
        check (lvl < 200.0, "200 fast program changes while playing: output finite");
        for (int i = 0; i < np; i += jmax (1, np / 40)) { const auto nm = inst->getProgramName (i); ignoreUnused (nm); }
        check (true, "program names readable");
    }

    // automation + session saves from other threads while the audio runs
    {
        std::atomic<bool> stop { false };
        std::atomic<int> finished { 0 };
        auto params = inst->getParameters();
        std::thread automation ([&] {
            Random rnd (1);
            while (! stop) { for (auto* prm : params) if (prm != inst->getBypassParameter()) prm->setValueNotifyingHost (rnd.nextFloat()); std::this_thread::sleep_for (std::chrono::milliseconds (2)); }
            ++finished;
        });
        std::thread saver ([&] {
            while (! stop) { MemoryBlock mb; inst->getStateInformation (mb); std::this_thread::sleep_for (std::chrono::milliseconds (3)); }
            ++finished;
        });
        std::thread programs ([&] {
            int k = 0; while (! stop) { inst->setCurrentProgram ((k++ * 13) % jmax (1, inst->getNumPrograms())); std::this_thread::sleep_for (std::chrono::milliseconds (7)); }
            ++finished;
        });
        // audio on its own thread while this (message) thread keeps running, as in a DAW
        std::atomic<bool> audioDone { false }; double lvl = 0.0;
        std::thread audioThread ([&] { lvl = r.run (8.0, 256, 2.0); audioDone = true; });
        while (! audioDone) MessageManager::getInstance()->runDispatchLoopUntil (20);
        audioThread.join();
        stop = true;
        while (finished.load() < 3) MessageManager::getInstance()->runDispatchLoopUntil (20);   // keep the message thread free until all three are out
        automation.join(); saver.join(); programs.join();
        std::printf ("    under random automation %.2f dB\n", lvl);
        check (lvl < 200.0, "8 s of random automation + state saves + program changes from other threads: output finite");
        if (auto* power = findParam (*inst, "Power")) power->setValueNotifyingHost (1.0f);
    }

    // session save / restore into a fresh instance (what every DAW does when a project is reopened)
    {
        inst->setCurrentProgram (7); r.run (0.5);
        MemoryBlock mb; inst->getStateInformation (mb);
        auto fresh = load (fm, path);
        if (fresh)
        {
            fresh->setStateInformation (mb.getData(), (int) mb.getSize());
            bool same = true;
            auto a = inst->getParameters(), b = fresh->getParameters();
            same = a.size() == b.size();
            for (int i = 0; same && i < a.size(); ++i) same = std::abs (a[i]->getValue() - b[i]->getValue()) < 1.0e-4f;
            check (same, "session restore: every parameter comes back");
            MemoryBlock junk; junk.setSize (777); Random rnd (3); for (size_t i = 0; i < junk.getSize(); ++i) static_cast<char*> (junk.getData())[i] = (char) rnd.nextInt (256);
            fresh->setStateInformation (junk.getData(), (int) junk.getSize());
            fresh->setStateInformation (nullptr, 0);
            Runner rf (*fresh, 48000.0);
            check (rf.run (2.0) < 200.0, "corrupt / empty session data: ignored, plugin keeps running");
            fresh->releaseResources();
        }
    }
    inst->releaseResources();

    // mono track, other sample rates and block sizes
    {
        auto mono = load (fm, path, 48000.0, 512, AudioChannelSet::mono());
        if (mono) { Runner rm (*mono, 48000.0); check (rm.run (4.0, 512, 1.0, true, 1) < 200.0, "mono in / mono out (with a NaN burst): output finite"); mono->releaseResources(); }
    }
    for (double sr : { 44100.0, 88200.0, 96000.0, 192000.0 })
        for (int blk : { 64, 2048 })
        {
            auto i2 = load (fm, path, sr, blk); if (! i2) continue;
            Runner r2 (*i2, sr);
            const double lvl = r2.run (3.0, blk, 1.0);
            check (lvl > -60.0 && lvl < 200.0, String (sr / 1000.0, 1) + " kHz, " + String (blk) + "-sample blocks: processes, output finite");
            i2->releaseResources();
        }
}

// ---------------------------------------------------------------- editor and removal
static void uiTests (AudioPluginFormatManager& fm, const String& path)
{
    std::printf ("== editor and removal\n");
    auto keeper = load (fm, path);   // keeps the module loaded, so each removal below times only the instance
    for (int mode = 0; mode < 3; ++mode)
    {
        const char* names[] = { "editor never opened", "editor opened then closed", "editor open at removal" };
        std::printf ("  -- %s\n", names[mode]);
        beginStep ("load + prepare"); auto inst = load (fm, path); endStep(); if (! inst) return;
        Runner r (*inst, 48000.0); r.run (0.5);
        std::unique_ptr<Component> win;
        AudioProcessorEditor* ed = nullptr;
        if (mode > 0)
        {
            beginStep ("open editor + paint 1.5 s");
            ed = inst->createEditorIfNeeded();
            check (ed != nullptr, "editor created");
            if (ed == nullptr) return;
            win = std::make_unique<Component>();
            win->setSize (ed->getWidth(), ed->getHeight());
            win->addAndMakeVisible (ed);
            win->addToDesktop (0);
            win->setVisible (true);
            MessageManager::getInstance()->runDispatchLoopUntil (1500);
            endStep();

            beginStep ("preset changes + resize with editor open");
            for (int k = 0; k < 30; ++k) { inst->setCurrentProgram ((k * 11) % jmax (1, inst->getNumPrograms())); r.run (0.02, 256, 0.01); MessageManager::getInstance()->runDispatchLoopUntil (20); }
            for (int w : { 900, 2100, 1300 }) { ed->setSize (w, (int) (w * ed->getHeight() / jmax (1, ed->getWidth()))); win->setSize (ed->getWidth(), ed->getHeight()); MessageManager::getInstance()->runDispatchLoopUntil (150); }
            endStep();
            check (true, "editor survives preset changes and resizing");
        }
        if (mode == 1)
        {
            beginStep ("close editor");
            win->removeChildComponent (ed); delete ed; ed = nullptr; win.reset();
            MessageManager::getInstance()->runDispatchLoopUntil (300);
            endStep();
            beginStep ("open + close editor 5 more times");
            for (int k = 0; k < 5; ++k)
            {
                auto* e2 = inst->createEditorIfNeeded(); Component w2; w2.setSize (e2->getWidth(), e2->getHeight()); w2.addAndMakeVisible (e2);
                w2.addToDesktop (0); w2.setVisible (true); MessageManager::getInstance()->runDispatchLoopUntil (200);
                w2.removeChildComponent (e2); delete e2; MessageManager::getInstance()->runDispatchLoopUntil (50);
            }
            endStep();
        }
        beginStep (mode == 2 ? "remove instance (editor open)" : "remove instance");
        if (mode == 2) { win->removeChildComponent (ed); delete ed; ed = nullptr; win.reset(); }
        inst->releaseResources(); inst.reset();
        MessageManager::getInstance()->runDispatchLoopUntil (300);
        endStep();
        check (true, String ("removed: ") + names[mode]);
    }
    beginStep ("remove last instance");
    keeper->releaseResources(); keeper.reset();
    MessageManager::getInstance()->runDispatchLoopUntil (300);
    endStep();
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: KSHostTest <plugin.vst3> [--audio] [--ui]\n"); return 2; }
    const String path (argv[1]);
    bool audio = false, ui = false;
    for (int i = 2; i < argc; ++i) { audio |= String (argv[i]) == "--audio"; ui |= String (argv[i]) == "--ui"; }
    if (! audio && ! ui) audio = ui = true;
    startWatchdog();
    {
        ScopedJuceInitialiser_GUI gui;
        {
            AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat());
            if (audio) audioTests (fm, path);
            if (ui) uiTests (fm, path);
            beginStep ("unload plugin module");
        }
    }
    endStep();
    std::printf ("%s: %d failure(s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
