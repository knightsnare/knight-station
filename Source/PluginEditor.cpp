// Knight Station KNS 282 — Knightsnare
// Photographic panel: one rendered base image; buttons and LEDs swap to their rendered pressed / lit
// versions; on the dials only the cream pointer turns — the dial body and its light from above stay put
// (the light sprite is drawn over the pointer). The preset screen is drawn live as a 5x7 dot display.
#include "PluginEditor.h"
#include "Vfd5x7.h"

using namespace ks282;

namespace
{
    juce::Image loadImage (const juce::String& file)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (file == BinaryData::originalFilenames[i])
            {
                int size = 0;
                if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    return juce::ImageFileFormat::loadFrom (data, (size_t) size);   // owned by this editor, not a global cache
            }
        jassertfalse;
        return {};
    }
    constexpr int kNumKnobs = (int) std::size (ui::kKnobs);
    constexpr int kNumButtons = (int) std::size (ui::kButtons);
    constexpr int kNumLeds = (int) std::size (ui::kLeds);

    const char* kMomentary[] = { "pushset", "category", "prev", "next", "save", "rename", "delete", "init" };
    bool isMomentary (const juce::String& id)
    {
        for (auto* m : kMomentary) if (id == m) return true;
        return false;
    }
    juce::String fmt1 (float v) { return juce::String (v, 1); }
}

bool KnightStationEditor::View::operator== (const View& o) const
{
    for (int i = 0; i < kNumKnobs; ++i) if (std::abs (angle[i] - o.angle[i]) > 0.05f) return false;
    for (int i = 0; i < kNumButtons; ++i) if (pressed[i] != o.pressed[i]) return false;
    for (int i = 0; i < kNumLeds; ++i) if (lit[i] != o.lit[i]) return false;
    return line1 == o.line1 && name == o.name && line3 == o.line3 && screenOn == o.screenOn;
}

KnightStationEditor::KnightStationEditor (KnightStationProcessor& p)
    : AudioProcessorEditor (&p), proc (p), menu (p)
{
    base = loadImage ("base.jpg");
    glassShadow = loadImage ("glass_shadow.png");
    for (auto& k : ui::kKnobs)
    {
        collarImg.push_back (loadImage (juce::String ("collar_") + k.id + ".png"));
        topImg.push_back (loadImage (juce::String ("top_") + k.id + ".png"));
        rimImg.push_back (loadImage (juce::String ("rim_") + k.id + ".png"));
        glossImg.push_back (loadImage (juce::String ("gloss_") + k.id + ".png"));
    }
    addChildComponent (menu);
    menu.onClose = [this] { timerCallback(); repaint(); };
    for (auto& b : ui::kButtons) btnImg.push_back (loadImage (juce::String ("btn_") + b.id + ".png"));
    for (auto& l : ui::kLeds) ledImg.push_back (loadImage (juce::String ("led_") + l.id + ".png"));

    setOpaque (true);
    // read the saved size first: setting the resize limits below resizes the (still empty) editor to the
    // minimum, and resized() would otherwise store that minimum as the size to open at next time
    const int w = juce::jlimit (869, 2172, proc.uiWidth.load() > 0 ? proc.uiWidth.load() : kDefaultWidth);
    constructing = true;
    setResizable (true, true);
    const double aspect = (double) ui::kW / (double) ui::kH;
    setResizeLimits (869, (int) std::lround (869 / aspect), 2172, (int) std::lround (2172 / aspect));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (aspect);
    constructing = false;
    setSize (w, (int) std::lround (w / aspect));
    shown = computeView();
    startTimerHz (60);
}

KnightStationEditor::~KnightStationEditor()
{
    stopTimer();
    menu.onClose = nullptr;
}

void KnightStationEditor::resized()
{
    if (! constructing) proc.uiWidth.store (getWidth());
    menu.setBounds (getLocalBounds());
}

// ---------------- what the panel shows ----------------
KnightStationEditor::View KnightStationEditor::computeView() const
{
    const juce::ScopedLock sl (proc.presetLock);
    View v;
    const Params q = proc.currentParams();
    for (int i = 0; i < kNumKnobs; ++i)
    {
        const juce::String id (ui::kKnobs[i].id);
        float value = 0.0f;
        if (auto* prm = proc.apvts.getRawParameterValue (id)) value = prm->load();
        v.angle[i] = KnightStationProcessor::valueToAngle (id, value);
    }
    const int prog = q.audition;
    for (int i = 0; i < kNumButtons; ++i)
    {
        const juce::String id (ui::kButtons[i].id);
        bool on = false;
        if (id == "bank") on = prog < 8;                 // panel legend: pushed in = upper row
        else if (id.startsWith ("p") && id.length() == 2)
            on = (prog % 8) == id.getTrailingIntValue() - 1 || (q.audition2 >= 0 && (q.audition2 % 8) == id.getTrailingIntValue() - 1);
        else if (id == "longmed") on = q.longProg;       // pushed in = LONG
        else if (id == "mixeddry") on = q.mixed;         // pushed in = MIXED, out = DRY
        else if (id == "reverbecho") on = q.reverb;      // pushed in = REVERB, out = ECHO
        else if (id == "power") on = q.power;
        else if (id == "dlock") on = proc.directLock;
        else if (id == "j1") on = q.modOff;
        else if (id == "clock") on = q.modernClock;
        else if (id == "x10") on = q.x10;
        if (isMomentary (id)) on = (heldButton == i);
        v.pressed[i] = on;
    }
    const float pk = q.power ? proc.getPeakDb() : -120.0f;
    for (int i = 0; i < kNumLeds; ++i)
    {
        const juce::String id (ui::kLeds[i].id);
        bool on = false;
        if (id == "m30") on = pk >= -30.0f;
        else if (id == "m15") on = pk >= -15.0f;
        else if (id == "m6") on = pk >= -6.0f;
        else if (id == "m0") on = pk >= 0.0f;        // clip
        else if (id == "pwr") on = q.power;
        else if (id == "dlock_led") on = proc.directLock;
        else if (id == "j1_led") on = q.modOff;
        else if (id == "clock_led") on = q.modernClock;
        else if (id == "x10_led") on = q.x10;
        v.lit[i] = on;
    }
    // screen
    v.screenOn = q.power;
    const auto* cur = proc.presets.currentPreset();
    if (proc.showingInit || cur == nullptr)
    {
        v.line1 = juce::String::fromUTF8 (proc.showingInit ? "INIT \xc2\xb7 PANEL DEFAULT" : "KNIGHT STATION \xc2\xb7 KNS 282");
        v.name = proc.showingInit ? "INIT" : "NO PRESET";
    }
    else
    {
        const juce::String dot = juce::String::fromUTF8 (" \xc2\xb7 ");
        const juce::String num = juce::String (proc.presets.currentIndex() + 1).paddedLeft ('0', 3);
        v.line1 = num + dot + juce::String (cur->category).toUpperCase();
        const juce::String kind = dot + (cur->factory ? "FACTORY" : "USER");
        if ((v.line1 + kind).length() <= 34) v.line1 += kind;
        v.name = juce::String (cur->name).toUpperCase() + (proc.isModified() ? "*" : "");
    }
    {
        const juce::String dot = juce::String::fromUTF8 (" \xc2\xb7 ");
        juce::String mode = q.reverb ? juce::String (q.longProg ? "LONG" : "MEDIUM")
                                     : "ECHO " + juce::String (std::max (1, q.echoKnob) * (q.x10 ? 10 : 1)) + "MS";
        if (! q.mixed) mode << dot << "DRY";
        juce::String progName (kAudition[q.audition].name);
        if (q.audition2 >= 0) progName << "+" << kAudition[q.audition2].name;
        juce::String s = progName + dot + mode + dot + "FB " + fmt1 (q.feedback);
        if (s.length() > 34) s = progName + dot + mode;
        // extras only when they fit whole: the clock first, then the output trim
        const juce::String clk = dot + "32K";
        const juce::String out = dot + "OUT " + (q.outputDb > 0.05f ? "+" : "") + juce::String (juce::roundToInt (q.outputDb));
        if (q.modernClock && (s + clk).length() <= 34) s += clk;
        if ((s + out).length() <= 34) s += out;
        v.line3 = s.substring (0, 34);
    }
    v.line1 = v.line1.substring (0, 34);
    v.name = v.name.substring (0, 21);
    return v;
}

void KnightStationEditor::timerCallback()
{
    View v = computeView();
    // dials sweep to a new setting (preset changes, automation) instead of jumping; the one being dragged follows the mouse
    for (int i = 0; i < kNumKnobs; ++i)
    {
        const float target = v.angle[i], d = target - shown.angle[i];
        if (i != dragKnob && std::abs (d) > 0.4f) v.angle[i] = shown.angle[i] + d * 0.28f;
    }
    if (v == shown) return;
    for (int i = 0; i < kNumKnobs; ++i)
        if (std::abs (v.angle[i] - shown.angle[i]) > 0.05f)
        {
            repaint (screenRect (ui::kKnobs[i].collar, 4));
        }
    for (int i = 0; i < kNumButtons; ++i) if (v.pressed[i] != shown.pressed[i]) repaint (screenRect (ui::kButtons[i].r));
    for (int i = 0; i < kNumLeds; ++i) if (v.lit[i] != shown.lit[i]) repaint (screenRect (ui::kLeds[i].r));
    if (v.line1 != shown.line1 || v.name != shown.name || v.line3 != shown.line3 || v.screenOn != shown.screenOn)
        repaint (screenRect (ui::kScreen, 12));
    shown = v;
}

juce::Rectangle<int> KnightStationEditor::screenRect (ui::R r, int pad) const
{
    return juce::Rectangle<float> ((float) (r.x - pad), (float) (r.y - pad), (float) (r.w + 2 * pad), (float) (r.h + 2 * pad))
               .transformedBy (toScreen()).getSmallestIntegerContainer();
}

// ---------------- drawing ----------------
void KnightStationEditor::paint (juce::Graphics& g)
{
    const View& v = shown;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const auto t = toScreen();
    g.drawImageTransformed (base, t);
    for (int i = 0; i < kNumButtons; ++i)
        if (v.pressed[i]) g.drawImageTransformed (btnImg[(size_t) i], juce::AffineTransform::translation ((float) ui::kButtons[i].r.x, (float) ui::kButtons[i].r.y).followedBy (t));
    for (int i = 0; i < kNumLeds; ++i)
        if (v.lit[i]) g.drawImageTransformed (ledImg[(size_t) i], juce::AffineTransform::translation ((float) ui::kLeds[i].r.x, (float) ui::kLeds[i].r.y).followedBy (t));
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (t);
        if (v.screenOn) drawScreen (g, v);
        g.drawImageAt (glassShadow, ui::kScreen.x, ui::kScreen.y);
    }
    for (int i = 0; i < kNumKnobs; ++i)
    {
        // The collar turns with the dial. It has one lobe every k.period degrees, so it is drawn turned by the
        // angle within one lobe (blending the two equivalent positions): its light always stays on top.
        const auto& k = ui::kKnobs[i];
        auto turned = [&] (ui::R r, float deg)
        {
            return juce::AffineTransform::translation ((float) r.x, (float) r.y).rotated (juce::degreesToRadians (deg), k.px, k.py).followedBy (t);
        };
        float within = std::fmod (v.angle[i] + 135.0f, k.period);
        if (within < 0) within += k.period;
        const float w = within / k.period;
        g.setOpacity (1.0f);
        g.drawImageTransformed (collarImg[(size_t) i], turned (k.collar, within));
        g.setOpacity (w);
        g.drawImageTransformed (collarImg[(size_t) i], turned (k.collar, within - k.period));
        g.setOpacity (1.0f);
        g.drawImageTransformed (topImg[(size_t) i], turned (k.top, v.angle[i]));
        g.drawImageTransformed (rimImg[(size_t) i], juce::AffineTransform::translation ((float) k.rim.x, (float) k.rim.y).followedBy (t));
        g.drawImageTransformed (glossImg[(size_t) i], juce::AffineTransform::translation ((float) k.gloss.x, (float) k.gloss.y).followedBy (t));
    }
}

void KnightStationEditor::drawScreen (juce::Graphics& g, const View& v) const
{
    // all sizes in 2x panel pixels (as rendered for the approved preview)
    const float x0 = (float) ui::kScreen.x, y0 = (float) ui::kScreen.y, gw = (float) ui::kScreen.w, gh = (float) ui::kScreen.h;
    const float PB = 7.2f, PS = 4.4f, gap = 16.0f;
    auto cols = [] (const juce::String& s) { return s.length() * 6; };                 // 5 dots + 1 space per character
    auto width = [&] (const juce::String& s, float p) { return (float) (cols (s) - 1) * p + p * 0.74f; };
    auto dots = [&] (const juce::String& s, float x, float y, float p, juce::Colour c, bool ghostOnly)
    {
        const float d = p * 0.74f;
        juce::RectangleList<float> lit, ghost;
        int col = 0;
        for (auto ch : s)
        {
            const uint8_t* rows = vfd::glyph ((char32_t) ch);
            for (int r = 0; r < 7; ++r)
                for (int b = 0; b < 5; ++b)
                {
                    const bool on = (rows[r] >> (4 - b)) & 1;
                    const juce::Rectangle<float> dot (x + (float) (col + b) * p, y + (float) r * p, d, d);
                    if (on) lit.addWithoutMerging (dot); else ghost.addWithoutMerging (dot);
                }
            col += 6;
        }
        if (ghostOnly)
        {
            g.setColour (juce::Colour::fromFloatRGBA (0.20f, 0.55f, 0.50f, 0.07f)); g.fillRectList (ghost);
        }
        // soft glow of the lit segments, then the segments
        for (auto& r : lit) { g.setColour (c.withAlpha (0.10f)); g.fillRect (r.expanded (p * 0.55f)); }
        for (auto& r : lit) { g.setColour (c.withAlpha (0.05f)); g.fillRect (r.expanded (p * 1.4f)); }
        g.setColour (c); g.fillRectList (lit);
    };
    juce::String nm = v.name;
    const int N = nm.length() % 2 == 0 ? 20 : 21;
    while (nm.length() < N) nm = (nm.length() % 2 == 0 ? " " + nm : nm + " ");
    const float block = 7 * PS + gap + 7 * PB + gap + 7 * PS;
    const float ty = y0 + (gh - block) / 2;
    const float yl1 = ty, yb = ty + 7 * PS + gap, yl3 = yb + 7 * PB + gap;
    const float bw = (float) (N * 6 - 1) * PB + PB * 0.74f;
    const float bx = x0 + (gw - bw) / 2;
    dots (nm, bx, yb, PB, juce::Colour::fromFloatRGBA (0.42f, 1.0f, 0.88f, 1.0f), true);
    dots (v.line1, x0 + (gw - width (v.line1, PS)) / 2, yl1, PS, juce::Colour::fromFloatRGBA (0.34f, 0.86f, 0.76f, 1.0f), false);
    dots (v.line3, x0 + (gw - width (v.line3, PS)) / 2, yl3, PS, juce::Colour::fromFloatRGBA (0.30f, 0.78f, 0.69f, 1.0f), false);
    g.setColour (juce::Colour::fromFloatRGBA (0.34f, 0.86f, 0.76f, 0.30f));
    g.fillRect (bx, (yl1 + 7 * PS + yb) / 2 - 1.0f, bw, 2.0f);
    g.fillRect (bx, (yb + 7 * PB + yl3) / 2 - 1.0f, bw, 2.0f);
}

// ---------------- mouse ----------------
int KnightStationEditor::knobAt (juce::Point<float> p) const
{
    for (int i = 0; i < kNumKnobs; ++i)
    {
        const auto& k = ui::kKnobs[i];
        if (p.getDistanceFrom ({ k.px, k.py }) <= (float) k.collar.w * 0.5f) return i;
    }
    return -1;
}

int KnightStationEditor::buttonAt (juce::Point<float> p) const
{
    for (int i = 0; i < kNumButtons; ++i)
    {
        const auto& r = ui::kButtons[i].r;
        if (juce::Rectangle<float> ((float) r.x + 6, (float) r.y + 6, (float) r.w - 12, (float) r.h - 12).contains (p)) return i;
    }
    return -1;
}

void KnightStationEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto p = to2x (e.position);
    const bool hit = knobAt (p) >= 0 || buttonAt (p) >= 0
                  || juce::Rectangle<float> ((float) ui::kScreen.x, (float) ui::kScreen.y, (float) ui::kScreen.w, (float) ui::kScreen.h).contains (p);
    setMouseCursor (hit ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void KnightStationEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = to2x (e.position);
    if (e.mods.isPopupMenu()) { showPresetMenu(); return; }
    if ((dragKnob = knobAt (p)) >= 0)
    {
        dragStartAngle = shown.angle[dragKnob];
        dragStart = e.position;
        if (auto* prm = proc.apvts.getParameter (ui::kKnobs[dragKnob].id)) prm->beginChangeGesture();
        return;
    }
    if (const int b = buttonAt (p); b >= 0) { pressButton (b); return; }
    if (juce::Rectangle<float> ((float) ui::kScreen.x, (float) ui::kScreen.y, (float) ui::kScreen.w, (float) ui::kScreen.h).contains (p))
        showPresetMenu();
}

void KnightStationEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragKnob < 0) return;
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const float dy = (dragStart.y - e.position.y) + (e.position.x - dragStart.x) * 0.3f;
    setKnobFromAngle (dragKnob, dragStartAngle + dy * fine * 270.0f / ((float) getHeight() * 0.75f));
}

void KnightStationEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragKnob >= 0)
        if (auto* prm = proc.apvts.getParameter (ui::kKnobs[dragKnob].id)) prm->endChangeGesture();
    dragKnob = -1;
    if (heldButton >= 0) { const int b = heldButton; heldButton = -1; releaseButton (b); }
}

void KnightStationEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int k = knobAt (to2x (e.position));
    if (k < 0) return;
    if (auto* prm = proc.apvts.getParameter (ui::kKnobs[k].id))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture();
    }
}

void KnightStationEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int k = knobAt (to2x (e.position));
    if (k < 0) return;
    const float step = (w.deltaY + w.deltaX) * (e.mods.isShiftDown() ? 10.0f : 45.0f) * (w.isReversed ? -1.0f : 1.0f);
    if (auto* prm = proc.apvts.getParameter (ui::kKnobs[k].id))
    {
        prm->beginChangeGesture(); setKnobFromAngle (k, shown.angle[k] + step); prm->endChangeGesture();
    }
}

void KnightStationEditor::setKnobFromAngle (int k, float angle)
{
    const juce::String id (ui::kKnobs[k].id);
    float value = KnightStationProcessor::angleToValue (id, angle);
    if (id == "echotime") value = (float) juce::roundToInt (value);
    if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    timerCallback();
}

// ---------------- buttons ----------------
void KnightStationEditor::pressButton (int index)
{
    const juce::String id (ui::kButtons[index].id);
    auto toggle = [this] (const char* pid)
    {
        if (auto* prm = proc.apvts.getParameter (pid))
        {
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getValue() >= 0.5f ? 0.0f : 1.0f); prm->endChangeGesture();
        }
    };
    auto setPrograms = [this] (int a, int b)
    {
        if (auto* prm = proc.apvts.getParameter ("program"))
        {
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) juce::jlimit (0, 15, a))); prm->endChangeGesture();
        }
        if (auto* prm = proc.apvts.getParameter ("program2"))
        {
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (juce::jlimit (-1, 15, b) + 1))); prm->endChangeGesture();
        }
    };
    const auto cq = proc.currentParams();
    const int prog = cq.audition, prog2 = cq.audition2;

    if (isMomentary (id)) { heldButton = index; if (id == "pushset") proc.requestPushToSet(); timerCallback(); return; }
    // the row button moves both pressed programs to the other row
    if (id == "bank") setPrograms (prog >= 8 ? prog - 8 : prog + 8, prog2 < 0 ? -1 : (prog2 >= 8 ? prog2 - 8 : prog2 + 8));
    else if (id.startsWith ("p") && id.length() == 2)
    {
        // up to two buttons in the same row: press a lit one to take it out (one always stays in);
        // press a new one to add it; with two in, a new one replaces the one pressed first
        const int idx = (prog >= 8 ? 8 : 0) + id.getTrailingIntValue() - 1;
        if (idx == prog)       { if (prog2 >= 0) setPrograms (prog2, -1); }
        else if (idx == prog2) setPrograms (prog, -1);
        else if (prog2 < 0)    setPrograms (prog, idx);
        else                   setPrograms (prog2, idx);
    }
    else if (id == "longmed") toggle ("medium");
    else if (id == "mixeddry") toggle ("dry");
    else if (id == "reverbecho") toggle ("echomode");
    else if (id == "power") toggle ("power");
    else if (id == "j1") toggle ("modoff");
    else if (id == "clock") toggle ("clock");
    else if (id == "x10") toggle ("x10");
    else if (id == "dlock") proc.directLock = ! proc.directLock;
    timerCallback();
}

void KnightStationEditor::releaseButton (int index)
{
    const juce::String id (ui::kButtons[index].id);
    timerCallback();
    if (id == "prev") proc.stepPreset (-1);
    else if (id == "next") proc.stepPreset (1);
    else if (id == "category") showPresetMenu();
    else if (id == "init") proc.initPanel();
    else if (id == "save")
    {
        bool saved = false;
        {
            const juce::ScopedLock sl (proc.presetLock);
            const auto* cur = proc.presets.currentPreset();
            if (cur != nullptr && ! cur->factory && ! proc.showingInit) { const auto nm = cur->name, cat = cur->category; proc.presets.saveUser (nm, proc.currentParams(), cat); saved = true; }
        }
        if (! saved) showPresetMenu (PresetMenu::Mode::saveAs);
    }
    else if (id == "rename") showPresetMenu (PresetMenu::Mode::rename);
    else if (id == "delete") showPresetMenu (PresetMenu::Mode::confirmDelete);
    timerCallback();
}

// ---------------- preset menu ----------------
void KnightStationEditor::showPresetMenu (PresetMenu::Mode m)
{
    menu.setBounds (getLocalBounds());
    menu.open (m);
}
