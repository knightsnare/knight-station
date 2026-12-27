// Knight Station KNS 282 — Knightsnare
#include "PresetMenu.h"
#include "Vfd5x7.h"

using namespace ks282;

namespace
{
    const juce::Colour kLit  = juce::Colour::fromFloatRGBA (0.42f, 1.0f, 0.88f, 1.0f);
    const juce::Colour kGhost = juce::Colour::fromFloatRGBA (0.20f, 0.55f, 0.50f, 0.07f);
    double nowSec() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    struct Action { const char* id; const char* label; int c0; };
    const Action kActions[] = { { "load", "LOAD", 2 }, { "save", "SAVE", 9 }, { "saveas", "SAVE AS", 16 },
                                { "rename", "RENAME", 26 }, { "delete", "DELETE", 35 }, { "init", "INIT", 44 } };
}

PresetMenu::PresetMenu (KnightStationProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    setInterceptsMouseClicks (true, true);
}

juce::Rectangle<float> PresetMenu::panelArea()
{
    const float w = kCols * 6 * kPitch + 2 * 34.0f, h = kRows * kRowDots * kPitch + 2 * 30.0f;
    return { ((float) ui::kW - w) * 0.5f, 352.0f, w, h };
}

juce::Rectangle<float> PresetMenu::cellRect (int c0, int c1, int row) const
{
    const auto a = panelArea();
    const float x0 = a.getX() + 34.0f, y0 = a.getY() + 30.0f;
    return { x0 + (float) c0 * 6 * kPitch - kPitch * 0.9f, y0 + (float) row * kRowDots * kPitch - kPitch * 1.3f,
             (float) (c1 - c0) * 6 * kPitch + kPitch * 0.8f, 7 * kPitch + kPitch * 2.4f };
}

bool PresetMenu::cellAt (juce::Point<float> p, int& cell, int& row) const
{
    const auto a = panelArea();
    if (! a.contains (p)) return false;
    const float x0 = a.getX() + 34.0f, y0 = a.getY() + 30.0f;
    cell = (int) std::floor ((p.x - x0 + kPitch) / (6 * kPitch));
    row = (int) std::floor ((p.y - y0 + kPitch * 1.5f) / (kRowDots * kPitch));
    return true;
}

// ---------------- data ----------------
std::vector<int> PresetMenu::presetsIn (int c) const
{
    std::vector<int> v;
    if (c < 0 || c >= numCategories()) return v;
    const auto& all = proc.presets.all();
    const bool user = cats[(size_t) c] == PresetManager::kUserCategory;
    for (int i = 0; i < (int) all.size(); ++i)
        if (user ? ! all[(size_t) i].factory : (all[(size_t) i].factory && all[(size_t) i].category == cats[(size_t) c])) v.push_back (i);
    return v;
}

int PresetMenu::categoryOf (int idx) const
{
    const auto& all = proc.presets.all();
    if (idx < 0 || idx >= (int) all.size()) return -1;
    for (int c = 0; c < numCategories(); ++c)
    {
        const auto v = presetsIn (c);
        if (std::find (v.begin(), v.end(), idx) != v.end()) return c;
    }
    return -1;
}

void PresetMenu::open (Mode m)
{
    const juce::ScopedLock sl (proc.presetLock);
    cats = proc.presets.categories();
    mode = Mode::browse;
    note.clear();
    scrollToCurrent();
    setVisible (true);
    toFront (true);
    grabKeyboardFocus();
    startTimerHz (8);                       // cursor blink
    if (m != Mode::browse) action (m == Mode::saveAs ? "saveas" : m == Mode::rename ? "rename" : "delete");
    repaint();
}

void PresetMenu::close()
{
    stopTimer();
    mode = Mode::browse;
    setVisible (false);
    if (onClose) onClose();
}

void PresetMenu::scrollToCurrent()
{
    const juce::ScopedLock sl (proc.presetLock);
    const int cur = proc.showingInit ? -1 : proc.presets.currentIndex();
    const int c = categoryOf (cur);
    if (c >= 0) selCat = c;
    selCat = juce::jlimit (0, juce::jmax (0, numCategories() - 1), selCat);
    const auto v = presetsIn (selCat);
    const int pos = (int) (std::find (v.begin(), v.end(), cur) - v.begin());
    if (pos >= (int) v.size()) { firstRow = 0; return; }
    if (pos < firstRow) firstRow = pos;
    if (pos >= firstRow + kVisible) firstRow = pos - kVisible + 1;
    firstRow = juce::jlimit (0, juce::jmax (0, (int) v.size() - kVisible), firstRow);
}

void PresetMenu::scrollBy (int rows)
{
    const int n = (int) presetsIn (selCat).size();
    firstRow = juce::jlimit (0, juce::jmax (0, n - kVisible), firstRow + rows);
}

void PresetMenu::say (const juce::String& t) { note = t; noteUntil = nowSec() + 2.5; repaint(); }

// ---------------- drawing ----------------
void PresetMenu::paint (juce::Graphics& g)
{
    const juce::ScopedLock sl (proc.presetLock);
    g.fillAll (juce::Colours::black.withAlpha (0.22f));      // the panel behind dims a little
    g.addTransform (toScreen());
    g.beginTransparencyLayer (0.92f);                         // slightly see-through glass: the knobs show moving behind it
    const auto a = panelArea();

    // aluminium bezel, drop shadow, smoked glass
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (a.translated (6, 16).expanded (10), 14.0f);
    juce::ColourGradient alu (juce::Colour (196, 198, 202), a.getX(), a.getY(), juce::Colour (104, 106, 112), a.getX(), a.getBottom(), false);
    g.setGradientFill (alu); g.fillRoundedRectangle (a.expanded (7), 11.0f);
    juce::ColourGradient glass (juce::Colour (10, 26, 28), a.getX(), a.getY(), juce::Colour (3, 9, 10), a.getX(), a.getBottom(), false);
    g.setGradientFill (glass); g.fillRoundedRectangle (a, 6.0f);
    g.endTransparencyLayer();                                 // the lettering on the glass stays fully lit

    // build the text grid
    std::vector<juce::String> text ((size_t) kRows, juce::String::repeatedString (" ", kCols));
    std::vector<std::vector<float>> lv ((size_t) kRows, std::vector<float> ((size_t) kCols, 0.6f));
    auto put = [&] (int row, int c, const juce::String& s, float level)
    {
        for (int i = 0; i < s.length(); ++i)
        {
            const int cc = c + i;
            if (cc < 0 || cc >= kCols) continue;
            auto& t = text[(size_t) row];
            t = t.substring (0, cc) + s.substring (i, i + 1) + t.substring (cc + 1);
            lv[(size_t) row][(size_t) cc] = level;
        }
    };
    juce::RectangleList<float> boxes, filled;
    auto line = [&] (float y) { g.setColour (kLit.withAlpha (0.22f)); g.fillRect (a.getX() + 24.0f, y, a.getWidth() - 48.0f, 2.0f); };

    const int cur = proc.showingInit ? -1 : proc.presets.currentIndex();
    const auto* cp = proc.presets.currentPreset();

    // row 0: the current preset, with the step arrows right beside its name
    {
        juce::String nm = proc.showingInit || cp == nullptr ? juce::String ("INIT")
                                                          : juce::String (cur + 1).paddedLeft ('0', 3) + "  " + juce::String (cp->name).toUpperCase() + (proc.isModified() ? "*" : "");
        const int x = (kCols - nm.length()) / 2;
        put (0, x, nm, 1.0f);
        put (0, x - 4, juce::String::charToString ((juce_wchar) 0x25c0), 1.0f);
        put (0, x + nm.length() + 3, juce::String::charToString ((juce_wchar) 0x25b6), 1.0f);
        boxes.add (cellRect (x - 5, x - 2, 0)); boxes.add (cellRect (x + nm.length() + 2, x + nm.length() + 5, 0));
    }
    // row 2: actions / naming / confirmation / note
    const bool blink = std::fmod (nowSec(), 1.0) < 0.55;
    if (mode == Mode::saveAs || mode == Mode::rename)
    {
        const juce::String label = mode == Mode::saveAs ? "SAVE AS: " : "RENAME: ";
        put (2, 2, label + nameText.toUpperCase() + (blink ? "_" : " "), 1.0f);
        boxes.add (cellRect (1, kCols - 1, 2));
    }
    else if (mode == Mode::confirmDelete && cp != nullptr)
    {
        const juce::String q = "DELETE " + juce::String (cp->name).toUpperCase().substring (0, 24) + "?";
        put (2, 2, q, 1.0f);
        put (2, kCols - 16, "YES", 1.0f); put (2, kCols - 8, "NO", 1.0f);
        boxes.add (cellRect (kCols - 17, kCols - 12, 2)); boxes.add (cellRect (kCols - 9, kCols - 5, 2));
    }
    else if (note.isNotEmpty() && nowSec() < noteUntil)
        put (2, (kCols - note.length()) / 2, note.substring (0, kCols), 1.0f);
    else
    {
        for (auto& ac : kActions)
        {
            const juce::String l (ac.label);
            const bool hot = hoverRow == 2 && hoverCell >= ac.c0 - 1 && hoverCell < ac.c0 + l.length() + 1;
            put (2, ac.c0, l, hot ? 1.0f : 0.85f);
            boxes.add (cellRect (ac.c0 - 1, ac.c0 + l.length() + 1, 2));
        }
    }
    // row 4: headings
    const auto list = presetsIn (selCat);
    put (4, 1, "CATEGORIES " + juce::String (numCategories()), 0.72f);
    if (mode == Mode::saveAs || mode == Mode::rename) put (4, kColA, "RETURN=OK ESC=CANCEL", 0.5f);
    else
    {
        const juce::String t = juce::String (cats[(size_t) selCat]).toUpperCase().substring (0, kNameW + 1);
        put (4, kColA, t, 1.0f);
    }
    // left: every category; the chosen one is lit, the one holding the current preset is marked
    const int curCat = categoryOf (cur);
    for (int k = 0; k < numCategories() && k < kVisible; ++k)
    {
        const bool sel = k == selCat, hot = hoverRow == kListRow + k && hoverCell < kCatW;
        const juce::String t = juce::String (cats[(size_t) k]).toUpperCase().substring (0, kCatW - 4);
        put (kListRow + k, 1, t, sel ? 1.0f : (hot ? 0.95f : 0.62f));
        const juce::String n = juce::String ((int) presetsIn (k).size());
        put (kListRow + k, kCatW - 1 - n.length(), n, sel ? 0.8f : 0.4f);
        if (k == curCat) put (kListRow + k, 0, juce::String::charToString ((juce_wchar) 0x25b6), sel ? 1.0f : 0.7f);
        if (sel) filled.add (cellRect (1, kCatW - 1, kListRow + k));
    }
    // right: the chosen category's presets, one column; scrolls when there are more than fit
    firstRow = juce::jlimit (0, juce::jmax (0, (int) list.size() - kVisible), firstRow);
    for (int r = 0; r < kVisible; ++r)
    {
        const int i = firstRow + r;
        if (i >= (int) list.size()) break;
        const int idx = list[(size_t) i];
        const bool isCur = idx == cur;
        const bool hot = hoverRow == kListRow + r && hoverCell >= kColA - 1 && hoverCell < kColA + kNameW + 1;
        put (kListRow + r, kColA, juce::String (proc.presets.all()[(size_t) idx].name).toUpperCase().substring (0, kNameW),
             isCur ? 1.0f : (hot ? 0.95f : 0.62f));
        if (isCur) boxes.add (cellRect (kColA - 1, kColA + kNameW, kListRow + r));
    }
    if (list.empty()) put (kListRow + 1, kColA, "NONE YET: SAVE AS", 0.5f);
    if ((int) list.size() > kVisible)
    {
        // scroll bar with arrows at both ends (click the arrows or the bar, or use the mouse wheel)
        put (kListRow, kBarCol, juce::String::charToString ((juce_wchar) 0x25b2), firstRow > 0 ? 1.0f : 0.3f);
        put (kListRow + kVisible - 1, kBarCol, juce::String::charToString ((juce_wchar) 0x25bc),
             firstRow + kVisible < (int) list.size() ? 1.0f : 0.3f);
        const auto top = cellRect (kBarCol, kBarCol + 1, kListRow + 1), bot = cellRect (kBarCol, kBarCol + 1, kListRow + kVisible - 2);
        const float x = top.getCentreX(), h = bot.getBottom() - top.getY();
        const int range = (int) list.size() - kVisible;
        g.setColour (kLit.withAlpha (0.12f)); g.fillRect (x - 2.0f, top.getY(), 4.0f, h);
        const float th = h * (float) kVisible / (float) list.size(), ty = top.getY() + (h - th) * (float) firstRow / (float) juce::jmax (1, range);
        g.setColour (kLit.withAlpha (0.75f)); g.fillRect (x - 3.0f, ty, 6.0f, th);
    }
    // rules and the divider between categories and presets
    line (cellRect (0, 1, 1).getCentreY()); line (cellRect (0, 1, 3).getCentreY()); line (cellRect (0, 1, 5).getCentreY());
    {
        const float x = cellRect (kCatW, kCatW + 1, 0).getCentreX();
        g.setColour (kLit.withAlpha (0.2f)); g.fillRect (x, cellRect (0, 1, 4).getY(), 2.0f, cellRect (0, 1, kRows - 1).getBottom() - cellRect (0, 1, 4).getY());
    }
    // boxes (drawn as thin lit outlines; the current category's tab is filled)
    for (auto& r : filled) { g.setColour (kLit.withAlpha (0.16f)); g.fillRoundedRectangle (r, 3.0f); g.setColour (kLit.withAlpha (0.85f)); g.drawRoundedRectangle (r, 3.0f, 2.2f); }
    for (auto& r : boxes) { g.setColour (kLit.withAlpha (0.55f)); g.drawRoundedRectangle (r, 3.0f, 2.0f); }

    // the dots
    const auto a0 = panelArea();
    const float x0 = a0.getX() + 34.0f, y0 = a0.getY() + 30.0f, d = kPitch * 0.74f;
    juce::RectangleList<float> ghost;
    for (int row = 0; row < kRows; ++row)
    {
        const auto& t = text[(size_t) row];
        for (int c = 0; c < kCols; ++c)
        {
            const uint8_t* rows = vfd::glyph ((char32_t) t[c]);
            const float level = lv[(size_t) row][(size_t) c];
            juce::RectangleList<float> lit;
            for (int r = 0; r < 7; ++r)
                for (int b = 0; b < 5; ++b)
                {
                    const juce::Rectangle<float> dot (x0 + (float) (c * 6 + b) * kPitch, y0 + (float) (row * kRowDots + r) * kPitch, d, d);
                    if ((rows[r] >> (4 - b)) & 1) lit.addWithoutMerging (dot); else ghost.addWithoutMerging (dot);
                }
            if (lit.isEmpty()) continue;
            const auto col = kLit.withMultipliedBrightness (0.45f + 0.55f * level);
            for (auto& r : lit) { g.setColour (col.withAlpha (0.09f * level)); g.fillRect (r.expanded (kPitch * 0.55f)); }
            g.setColour (col.withAlpha (0.55f + 0.45f * level)); g.fillRectList (lit);
        }
    }
    g.setColour (kGhost); g.fillRectList (ghost);
    // top-edge shade of the glass
    juce::ColourGradient sh (juce::Colours::black.withAlpha (0.45f), a.getX(), a.getY(), juce::Colours::transparentBlack, a.getX(), a.getY() + 60.0f, false);
    g.setGradientFill (sh); g.fillRoundedRectangle (a.withHeight (60.0f), 6.0f);
}

// ---------------- mouse & keys ----------------
void PresetMenu::mouseMove (const juce::MouseEvent& e)
{
    const juce::ScopedLock sl (proc.presetLock);
    int c, r;
    if (! cellAt (to2x (e.position), c, r)) c = r = -1;
    if (c != hoverCell || r != hoverRow) { hoverCell = c; hoverRow = r; repaint(); }
}

void PresetMenu::mouseDown (const juce::MouseEvent& e)
{
    const juce::ScopedLock sl (proc.presetLock);
    int c, r;
    if (! cellAt (to2x (e.position), c, r))
    {
        if (mode == Mode::browse) close(); else { mode = Mode::browse; repaint(); }
        return;
    }
    grabKeyboardFocus();
    if (r == 0)
    {
        if (c < kCols / 2 - 6) { proc.stepPreset (-1); scrollToCurrent(); }       // the arrows sit beside the name;
        else if (c > kCols / 2 + 6) { proc.stepPreset (1); scrollToCurrent(); }   // either half of the row works
    }
    else if (r == 2)
    {
        if (mode == Mode::confirmDelete)
        {
            if (c >= kCols - 17 && c < kCols - 12)
            {
                const int idx = proc.presets.currentIndex();
                mode = Mode::browse;
                if (proc.presets.deleteUser (idx)) { if (proc.presets.currentPreset() != nullptr) proc.loadPreset (proc.presets.currentIndex()); say ("PRESET DELETED"); }
                else say ("COULDN'T DELETE THAT PRESET");
                cats = proc.presets.categories();
            }
            else if (c >= kCols - 9 && c < kCols - 5) mode = Mode::browse;
        }
        else if (mode == Mode::browse)
            for (auto& ac : kActions)
                if (c >= ac.c0 - 1 && c < ac.c0 + juce::String (ac.label).length() + 1) { action (ac.id); break; }
    }
    else if (r >= kListRow && r < kListRow + kVisible && mode == Mode::browse)
    {
        if (c < kCatW)
        {
            const int k = r - kListRow;
            if (k < numCategories()) { selCat = k; firstRow = 0; }
        }
        else if (c >= kBarCol - 1)
        {
            // scroll bar: the arrows step one row, the bar above / below the thumb pages
            const int k = r - kListRow;
            if (k == 0) scrollBy (-1);
            else if (k == kVisible - 1) scrollBy (1);
            else
            {
                const int n = (int) presetsIn (selCat).size();
                const int thumb = 1 + (int) std::lround ((float) firstRow / (float) juce::jmax (1, n - kVisible) * (float) (kVisible - 3));
                scrollBy (k < thumb ? -(kVisible - 1) : kVisible - 1);
            }
        }
        else if (c >= kColA - 1)
        {
            const auto list = presetsIn (selCat);
            const int i = firstRow + (r - kListRow);
            if (i >= 0 && i < (int) list.size()) proc.loadPreset (list[(size_t) i]);
        }
    }
    repaint();
}

void PresetMenu::mouseDoubleClick (const juce::MouseEvent& e)
{
    const juce::ScopedLock sl (proc.presetLock);
    int c, r;
    if (cellAt (to2x (e.position), c, r) && r >= kListRow && r < kListRow + kVisible && c >= kColA - 1 && c < kBarCol - 1 && mode == Mode::browse) close();
}

void PresetMenu::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const juce::ScopedLock sl (proc.presetLock);
    int c, r;
    if (! cellAt (to2x (e.position), c, r)) return;
    const int dir = w.deltaY < 0 ? 1 : -1;
    if (c < kCatW) { selCat = juce::jlimit (0, numCategories() - 1, selCat + dir); firstRow = 0; }
    else scrollBy (dir);
    repaint();
}

bool PresetMenu::keyPressed (const juce::KeyPress& k)
{
    const juce::ScopedLock sl (proc.presetLock);
    if (mode == Mode::saveAs || mode == Mode::rename)
    {
        if (k == juce::KeyPress::escapeKey) { mode = Mode::browse; repaint(); return true; }
        if (k == juce::KeyPress::returnKey) { commitName(); return true; }
        if (k == juce::KeyPress::backspaceKey) { nameText = nameText.dropLastCharacters (1); repaint(); return true; }
        const auto ch = k.getTextCharacter();
        if (ch >= 32 && ch < 127 && nameText.length() < 28 && juce::String ("/\\:\"").indexOfChar (ch) < 0) { nameText << juce::String::charToString (ch); repaint(); }
        return true;
    }
    if (mode == Mode::confirmDelete)
    {
        if (k == juce::KeyPress::escapeKey || k.getTextCharacter() == 'n') { mode = Mode::browse; repaint(); return true; }
        return true;
    }
    if (k == juce::KeyPress::escapeKey || k == juce::KeyPress::returnKey) { close(); return true; }
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::leftKey) { proc.stepPreset (-1); scrollToCurrent(); repaint(); return true; }
    if (k == juce::KeyPress::downKey || k == juce::KeyPress::rightKey) { proc.stepPreset (1); scrollToCurrent(); repaint(); return true; }
    return false;
}

// ---------------- actions ----------------
void PresetMenu::action (const juce::String& id)
{
    const auto* cp = proc.presets.currentPreset();
    const bool userCur = cp != nullptr && ! cp->factory && ! proc.showingInit;
    if (id == "load") loadFile();
    else if (id == "save")
    {
        if (userCur)
        {
            const auto nm = cp->name, cat = cp->category;   // copies: saving can reorder the preset list
            if (proc.presets.saveUser (nm, proc.currentParams(), cat)) say ("SAVED " + juce::String (nm).toUpperCase());
            else say ("COULDN'T SAVE");
        }
        else action ("saveas");
    }
    else if (id == "saveas")
    {
        mode = Mode::saveAs;
        nameText = cp != nullptr && ! proc.showingInit ? juce::String (cp->name) + " 2" : juce::String ("My Preset");
    }
    else if (id == "rename")
    {
        if (! userCur) { say ("ONLY YOUR OWN PRESETS CAN BE RENAMED"); return; }
        mode = Mode::rename; nameText = cp->name;
    }
    else if (id == "delete")
    {
        if (! userCur) { say ("FACTORY PRESETS CAN'T BE DELETED"); return; }
        mode = Mode::confirmDelete;
    }
    else if (id == "init") { proc.initPanel(); say ("PANEL SET TO INIT"); }
    grabKeyboardFocus();
    repaint();
}

void PresetMenu::commitName()
{
    const juce::String name = nameText.trim();
    if (name.isEmpty()) { mode = Mode::browse; repaint(); return; }
    for (auto& pr : proc.presets.all())
        if (pr.factory && juce::String (pr.name).equalsIgnoreCase (name)) { say ("THAT NAME BELONGS TO A FACTORY PRESET"); mode = Mode::browse; return; }
    bool ok;
    if (mode == Mode::rename) ok = proc.presets.renameUser (proc.presets.currentIndex(), name.toStdString());
    else ok = proc.presets.saveUser (name.toStdString(), proc.currentParams());
    const bool wasRename = mode == Mode::rename;
    mode = Mode::browse;
    if (ok)
    {
        proc.showingInit = false;
        cats = proc.presets.categories();
        scrollToCurrent();
        say ((wasRename ? "RENAMED TO " : "SAVED ") + name.toUpperCase());
    }
    else say (wasRename ? "THAT NAME IS ALREADY TAKEN" : "COULDN'T SAVE");
    repaint();
}

void PresetMenu::loadFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a Knight Station preset", juce::File (proc.userPresetFolder()), "*.kspreset");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<PresetMenu> (this)] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        Preset pr;
        if (! fromJson (f.loadFileAsString().toStdString(), pr)) { safe->say ("NOT A KNIGHT STATION PRESET"); return; }
        auto& pr2 = safe->proc;
        const juce::ScopedLock sl (pr2.presetLock);
        if (pr2.presets.saveUser (pr.name, pr.p))          // copies it into your presets folder
        {
            pr2.loadPreset (pr2.presets.currentIndex());
            safe->cats = pr2.presets.categories();
            safe->scrollToCurrent();
            safe->say ("LOADED " + juce::String (pr.name).toUpperCase());
        }
        else safe->say ("COULDN'T LOAD THAT FILE");
    });
}
