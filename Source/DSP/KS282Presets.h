// Knight Station KNS 282 — preset system (factory bank + user presets)
// Knightsnare. All code original. Plain C++17, no JUCE dependency.
//
// Preset bar (above the panel):  [CATEGORY v] [<] [ screen: 001 HALLS  Name *] [>]  [SAVE] [SAVE AS] [RENAME] [DELETE] [INIT]   DIRECT LOCK   OUTPUT   J1
//   * = edited since load.  DIRECT LOCK keeps your DIRECT knob when browsing (for send use).
#pragma once
#include "KS282Engine.h"
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cstdio>
#include <cctype>
#include <map>

namespace ks282
{

struct Preset
{
    std::string name, category;
    Params p;
    bool factory = true;
    std::string file;              // user presets: full path
};

struct FactoryPreset { const char* name; const char* category; Params p; };

// ---------------- JSON (flat, our own format) ----------------
inline std::string jsonEscape (const std::string& s)
{
    std::string o;
    for (char c : s)
    {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if ((unsigned char) c < 0x20) { char b[8]; std::snprintf (b, sizeof b, "\\u%04x", c); o += b; }
        else o += c;
    }
    return o;
}

inline std::string toJson (const Preset& pr)
{
    const Params& p = pr.p;
    std::ostringstream o;
    o.precision (6);
    o << "{\n  \"format\": \"KnightStation-KNS282-preset\",\n  \"version\": 3,\n"
      << "  \"name\": \"" << jsonEscape (pr.name) << "\",\n"
      << "  \"category\": \"" << jsonEscape (pr.category) << "\",\n"
      << "  \"params\": {\n"
      << "    \"inputLevel\": " << p.inputLevel << ",\n"
      << "    \"lfEqDb\": " << p.lfEqDb << ",\n"
      << "    \"hfEqDb\": " << p.hfEqDb << ",\n"
      << "    \"direct\": " << p.directDial << ",\n"
      << "    \"taps12\": " << p.tapDial[0] << ",\n"
      << "    \"taps34\": " << p.tapDial[1] << ",\n"
      << "    \"taps56\": " << p.tapDial[2] << ",\n"
      << "    \"taps78\": " << p.tapDial[3] << ",\n"
      << "    \"feedback\": " << p.feedback << ",\n"
      << "    \"mixed\": " << (p.mixed ? "true" : "false") << ",\n"
      << "    \"reverb\": " << (p.reverb ? "true" : "false") << ",\n"
      << "    \"longProgram\": " << (p.longProg ? "true" : "false") << ",\n"
      << "    \"audition\": " << p.audition << ",\n"
      << "    \"echoMs\": " << p.echoKnob << ",\n"
      << "    \"outputDb\": " << p.outputDb << ",\n"
      << "    \"modOff\": " << (p.modOff ? "true" : "false") << ",\n"
      << "    \"modernClock\": " << (p.modernClock ? "true" : "false") << ",\n"
      << "    \"delay10x\": " << (p.x10 ? "true" : "false") << ",\n"
      << "    \"audition2\": " << p.audition2 << "\n"
      << "  }\n}\n";
    return o.str();
}

// Minimal tolerant parser for the format above: collects "key": value pairs at any depth.
inline bool fromJson (const std::string& text, Preset& out)
{
    std::map<std::string, std::string> kv;
    size_t i = 0, n = text.size();
    auto skipWs = [&] { while (i < n && std::isspace ((unsigned char) text[i])) ++i; };
    auto readString = [&] (std::string& s) -> bool
    {
        if (i >= n || text[i] != '"') return false;
        ++i; s.clear();
        while (i < n && text[i] != '"')
        {
            if (text[i] == '\\' && i + 1 < n)
            {
                ++i;
                if (text[i] == 'u' && i + 4 < n) { s += (char) std::stoi (text.substr (i + 1, 4), nullptr, 16); i += 4; }
                else if (text[i] == 'n') s += '\n';
                else s += text[i];
            }
            else s += text[i];
            ++i;
        }
        if (i >= n) return false;
        ++i; return true;
    };
    while (i < n)
    {
        skipWs();
        if (i < n && text[i] == '"')
        {
            std::string key; if (! readString (key)) return false;
            skipWs();
            if (i < n && text[i] == ':')
            {
                ++i; skipWs();
                if (i < n && text[i] == '"') { std::string v; if (! readString (v)) return false; kv[key] = v; }
                else if (i < n && text[i] == '{') { ++i; }
                else
                {
                    size_t j = i;
                    while (j < n && text[j] != ',' && text[j] != '}' && ! std::isspace ((unsigned char) text[j])) ++j;
                    kv[key] = text.substr (i, j - i); i = j;
                }
            }
        }
        else ++i;
    }
    if (kv.count ("format") == 0 || kv["format"] != "KnightStation-KNS282-preset") return false;
    auto num = [&] (const char* k, float d) { auto it = kv.find (k); if (it == kv.end()) return d; try { return std::stof (it->second); } catch (...) { return d; } };
    auto bl  = [&] (const char* k, bool d)  { auto it = kv.find (k); return it == kv.end() ? d : it->second == "true"; };
    Params p;
    p.inputLevel = std::clamp (num ("inputLevel", 5.0f), 0.0f, 10.0f);
    // version 1 files stored the 1978 cut-only scale (0..10 dB of cut)
    p.lfEqDb     = kv.count ("lfEqDb") ? std::clamp (num ("lfEqDb", 0.0f), -15.0f, 6.0f) : -std::clamp (num ("lfCutDb", 0.0f), 0.0f, 10.0f);
    p.hfEqDb     = kv.count ("hfEqDb") ? std::clamp (num ("hfEqDb", 0.0f), -15.0f, 6.0f) : -std::clamp (num ("hfCutDb", 0.0f), 0.0f, 10.0f);
    p.directDial = std::clamp (num ("direct", 1.0f), 0.0f, 1.0f);
    p.tapDial[0] = std::clamp (num ("taps12", 1.0f), 0.0f, 1.0f);
    p.tapDial[1] = std::clamp (num ("taps34", 1.0f), 0.0f, 1.0f);
    p.tapDial[2] = std::clamp (num ("taps56", 1.0f), 0.0f, 1.0f);
    p.tapDial[3] = std::clamp (num ("taps78", 1.0f), 0.0f, 1.0f);
    p.feedback   = std::clamp (num ("feedback", 0.0f), 0.0f, 10.0f);
    p.mixed      = bl ("mixed", true);
    p.reverb     = bl ("reverb", true);
    p.longProg   = bl ("longProgram", true);
    p.audition   = std::clamp ((int) num ("audition", 0.0f), 0, 15);
    p.echoKnob   = std::clamp ((int) num ("echoMs", 120.0f), 1, 255);
    p.outputDb   = std::clamp (num ("outputDb", 0.0f), -24.0f, 12.0f);
    p.modOff     = bl ("modOff", false);
    p.modernClock = bl ("modernClock", false);
    p.x10        = bl ("delay10x", false);
    p.audition2  = kv.count ("audition2") ? std::clamp ((int) num ("audition2", -1.0f), -1, 15) : -1;
    if (p.audition2 >= 0 && ((p.audition2 >> 3) != (p.audition >> 3) || p.audition2 == p.audition)) p.audition2 = -1;
    out.p = p;
    out.name = kv.count ("name") ? kv["name"] : "Untitled";
    out.category = kv.count ("category") ? kv["category"] : "User";
    return true;
}

inline bool sameParams (const Params& a, const Params& b, bool ignoreDirect = false)
{
    auto eq = [] (float x, float y) { return std::abs (x - y) < 1e-3f; };
    for (int i = 0; i < 4; ++i) if (! eq (a.tapDial[i], b.tapDial[i])) return false;
    return eq (a.inputLevel, b.inputLevel) && eq (a.lfEqDb, b.lfEqDb) && eq (a.hfEqDb, b.hfEqDb)
        && (ignoreDirect || eq (a.directDial, b.directDial)) && eq (a.feedback, b.feedback)
        && a.mixed == b.mixed && a.reverb == b.reverb && a.longProg == b.longProg
        && a.audition == b.audition && a.echoKnob == b.echoKnob && eq (a.outputDb, b.outputDb) && a.modOff == b.modOff && a.modernClock == b.modernClock && a.x10 == b.x10 && a.audition2 == b.audition2;
}

// ---------------- manager ----------------
class PresetManager
{
public:
    static constexpr const char* kUserCategory = "User";
    static constexpr const char* kExt = ".kspreset";

    void setFactory (const FactoryPreset* src, int count)
    {
        factory.clear();
        for (int i = 0; i < count; ++i) factory.push_back ({ src[i].name, src[i].category, src[i].p, true, {} });
        rebuild();
    }

    void setUserFolder (const std::string& folder) { userFolder = folder; scanUser(); }

    // Paths are kept as UTF-8 and converted with u8path, so a Windows user folder with accents or Asian
    // characters works. Nothing here may throw into the host: every file-system call is guarded.
    static std::filesystem::path toPath (const std::string& utf8) { return std::filesystem::u8path (utf8); }

    void scanUser()
    {
        user.clear();
        namespace fs = std::filesystem;
        try
        {
            std::error_code ec;
            const fs::path dir = toPath (userFolder);
            if (! userFolder.empty() && fs::is_directory (dir, ec))
            {
                fs::directory_iterator it (dir, ec), end;
                for (int guard = 0; ! ec && it != end && guard < 5000; it.increment (ec), ++guard)
                {
                    const auto& e = *it;
                    std::error_code fe;
                    if (! e.is_regular_file (fe) || fe || e.path().extension() != kExt) continue;
                    std::ifstream f (e.path(), std::ios::binary);
                    if (! f) continue;
                    std::stringstream ss; ss << f.rdbuf();
                    Preset pr;
                    if (fromJson (ss.str(), pr)) { pr.factory = false; pr.file = e.path().u8string(); user.push_back (pr); }
                }
                std::sort (user.begin(), user.end(), [] (const Preset& a, const Preset& b) { return a.name < b.name; });
            }
        }
        catch (...) {}   // an unreadable folder or file just means no user presets
        rebuild();
    }

    // ---- listing / filtering ----
    const std::vector<Preset>& all() const { return list; }
    int size() const { return (int) list.size(); }
    std::vector<std::string> categories() const
    {
        std::vector<std::string> c;
        for (auto& p : factory) if (std::find (c.begin(), c.end(), p.category) == c.end()) c.push_back (p.category);
        c.push_back (kUserCategory);
        return c;
    }
    void setCategoryFilter (const std::string& cat) { filter = cat; }       // "" = all
    const std::string& categoryFilter() const { return filter; }
    std::vector<int> visible() const
    {
        std::vector<int> v;
        for (int i = 0; i < (int) list.size(); ++i)
            if (filter.empty() || list[(size_t) i].category == filter || (filter == kUserCategory && ! list[(size_t) i].factory))
                v.push_back (i);
        return v;
    }

    // ---- browsing ----
    int currentIndex() const { return current; }
    const Preset* currentPreset() const { return current >= 0 && current < size() ? &list[(size_t) current] : nullptr; }

    // Load preset idx into 'live'. With lockDirect the live DIRECT setting is kept.
    bool load (int idx, Params& live, bool lockDirect)
    {
        if (idx < 0 || idx >= size()) return false;
        const float keep = live.directDial;
        const bool power = live.power;
        live = list[(size_t) idx].p;
        live.power = power;                         // browsing never switches the unit off
        if (lockDirect) live.directDial = keep;
        current = idx;
        return true;
    }
    bool step (int dir, Params& live, bool lockDirect)
    {
        auto v = visible(); if (v.empty()) return false;
        int pos = (int) (std::find (v.begin(), v.end(), current) - v.begin());
        if (pos >= (int) v.size()) pos = dir > 0 ? -1 : 0;
        pos = (pos + dir + (int) v.size()) % (int) v.size();
        return load (v[(size_t) pos], live, lockDirect);
    }
    bool isModified (const Params& live, bool lockDirect) const
    {
        auto* p = currentPreset();
        return p == nullptr || ! sameParams (p->p, live, lockDirect);
    }
    int findByName (const std::string& name) const
    {
        for (int i = 0; i < size(); ++i) if (list[(size_t) i].name == name) return i;
        return -1;
    }

    // ---- user presets ----
    // Saves (or overwrites a user preset with the same name). Factory names can't be overwritten.
    bool saveUser (const std::string& rawName, const Params& p, std::string category = kUserCategory)
    {
        const std::string name = cleanName (rawName);
        if (name.empty() || userFolder.empty()) return false;
        for (auto& f : factory) if (f.name == name) return false;
        namespace fs = std::filesystem; std::error_code ec;
        Preset pr { name, category.empty() ? std::string (kUserCategory) : category, p, false, {} };
        pr.p.power = true;
        try
        {
            fs::create_directories (toPath (userFolder), ec);
            const fs::path path = toPath (userFolder) / (fileStem (name) + kExt);
            std::ofstream f (path, std::ios::binary | std::ios::trunc); if (! f) return false; f << toJson (pr);
            if (! f) return false;
        }
        catch (...) { return false; }
        scanUser();
        current = findByName (name);
        return true;
    }
    bool renameUser (int idx, const std::string& rawName)
    {
        if (idx < 0 || idx >= size() || list[(size_t) idx].factory) return false;
        Preset pr = list[(size_t) idx];
        const std::string name = cleanName (rawName);
        if (name.empty() || findByName (name) >= 0) return false;
        try { std::error_code ec; std::filesystem::remove (toPath (pr.file), ec); } catch (...) {}
        return saveUser (name, pr.p, pr.category);
    }
    bool deleteUser (int idx)
    {
        if (idx < 0 || idx >= size() || list[(size_t) idx].factory) return false;
        bool ok = false;
        try { std::error_code ec; ok = std::filesystem::remove (toPath (list[(size_t) idx].file), ec); } catch (...) {}
        scanUser(); current = std::min (idx, size() - 1);
        return ok;
    }

    // Panel default ("INIT"): a clean medium room, as a starting point.
    static Params initParams()
    {
        Params p;
        p.inputLevel = 5.0f; p.lfEqDb = 0.0f; p.hfEqDb = 0.0f; p.modernClock = false; p.x10 = false; p.audition2 = -1; p.directDial = 1.0f;
        p.tapDial[0] = p.tapDial[1] = p.tapDial[2] = p.tapDial[3] = 4.0f / 6.0f;   // -6 dB
        p.feedback = 5.0f; p.mixed = true; p.reverb = true; p.longProg = false;
        p.audition = 1; p.echoKnob = 120; p.outputDb = 0.0f; p.modOff = false;
        return p;
    }

    static std::string cleanName (std::string s)
    {
        std::string o;
        for (char c : s) if ((unsigned char) c >= 0x20 && c != '/' && c != '\\' && c != ':' && c != '"') o += c;
        while (! o.empty() && o.back() == ' ') o.pop_back();
        while (! o.empty() && o.front() == ' ') o.erase (o.begin());
        if (o.size() > 32) { size_t k = 32; while (k > 0 && ((unsigned char) o[k] & 0xC0) == 0x80) --k; o.resize (k); }   // never cut a UTF-8 letter in half
        return o;
    }

private:
    static std::string fileStem (const std::string& name)
    {
        std::string o;
        for (char c : name) o += (std::isalnum ((unsigned char) c) || c == ' ' || c == '-' || c == '_' || c == '.') ? c : '_';
        return o;
    }
    void rebuild()
    {
        const std::string cur = currentPreset() ? currentPreset()->name : std::string();
        list = factory; list.insert (list.end(), user.begin(), user.end());
        current = cur.empty() ? current : findByName (cur);
    }

    std::vector<Preset> factory, user, list;
    std::string userFolder, filter;
    int current = -1;
};

} // namespace ks282
