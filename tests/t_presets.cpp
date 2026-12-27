// Preset system tests: bank integrity, JSON round trip, browsing, user save/rename/delete, direct lock.
#include "../Source/DSP/KS282FactoryPresets.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace ks282;
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)
int main()
{
    PresetManager pm; pm.setFactory (kFactoryPresets, kNumFactoryPresets);
    CHECK (pm.size() == 406, "406 factory presets");
    std::set<std::string> names; for (auto& p : pm.all()) names.insert (p.name);
    CHECK (names.size() == 406, "unique names");
    CHECK ((int) pm.categories().size() == 19, "18 categories + User");
    // JSON round trip for every factory preset
    int rt = 0;
    for (auto& p : pm.all()) { Preset q; if (fromJson (toJson (p), q) && sameParams (p.p, q.p) && q.name == p.name && q.category == p.category) ++rt; }
    CHECK (rt == 406, "JSON round trip all 406");
    // browsing within a category wraps
    Params live = PresetManager::initParams();
    pm.setCategoryFilter ("Slapback (1978)");
    auto v = pm.visible(); CHECK (v.size() == 22, "Slapback has 22");
    pm.load (v[0], live, false);
    for (int i = 0; i < 22; ++i) pm.step (+1, live, false);
    CHECK (pm.currentIndex() == v[0], "next wraps around category");
    pm.step (-1, live, false); CHECK (pm.currentIndex() == v.back(), "prev wraps");
    CHECK (! pm.isModified (live, false), "fresh load not modified");
    live.feedback += 1.0f; CHECK (pm.isModified (live, false), "edit marks modified");
    // direct lock keeps the live DIRECT knob
    pm.setCategoryFilter ("");
    live.directDial = 0.0f; pm.load (pm.findByName ("Studio A 1978"), live, true);
    CHECK (live.directDial == 0.0f, "direct lock keeps DIRECT");
    CHECK (! pm.isModified (live, true), "direct lock: not modified");
    pm.load (pm.findByName ("Studio A 1978"), live, false);
    CHECK (live.directDial == pm.all()[(size_t) pm.findByName ("Studio A 1978")].p.directDial, "without lock DIRECT comes from preset");
    // power is never switched off by a preset
    live.power = true; pm.load (0, live, false); CHECK (live.power, "power stays on");
    // user presets
    const std::string dir = "/tmp/ks_user_presets"; std::filesystem::remove_all (dir);
    pm.setUserFolder (dir);
    live.feedback = 7.25f; live.audition = 13;
    CHECK (pm.saveUser ("My Big Room", live), "save user");
    CHECK (! pm.saveUser ("Cathedral", live), "cannot overwrite a factory preset");
    CHECK (pm.size() == 407, "407 after save");
    int u = pm.findByName ("My Big Room"); CHECK (u == pm.currentIndex(), "saved preset becomes current");
    PresetManager pm2; pm2.setFactory (kFactoryPresets, kNumFactoryPresets); pm2.setUserFolder (dir);
    int u2 = pm2.findByName ("My Big Room"); CHECK (u2 >= 0 && sameParams (pm2.all()[(size_t) u2].p, live), "user preset reloads identically");
    CHECK (pm.renameUser (u, "My Bigger Room"), "rename");
    CHECK (pm.findByName ("My Big Room") < 0 && pm.findByName ("My Bigger Room") >= 0, "rename applied on disk");
    CHECK (! pm.deleteUser (0), "cannot delete factory");
    CHECK (pm.deleteUser (pm.findByName ("My Bigger Room")) && pm.size() == 406, "delete user");
    CHECK (PresetManager::cleanName ("  a/b:c\"d  ") == "abcd", "name cleaning");
    // version 1 preset files (cut-only EQ scale) load as cuts; MODERN CLOCK round-trips
    {
        Preset old; const std::string v1 = "{ \"format\": \"KnightStation-KNS282-preset\", \"version\": 1, \"name\": \"Old\", \"params\": { \"lfCutDb\": 4, \"hfCutDb\": 2.5 } }";
        CHECK (fromJson (v1, old) && old.p.lfEqDb == -4.0f && old.p.hfEqDb == -2.5f && ! old.p.modernClock, "v1 EQ converted to cuts");
        Preset m; m.name = "M"; m.category = "User"; m.p = PresetManager::initParams(); m.p.modernClock = true; m.p.hfEqDb = 4.5f;
        Preset back; CHECK (fromJson (toJson (m), back) && back.p.modernClock && back.p.hfEqDb == 4.5f, "modern clock + boost round trip");
    }
    {
        int mc = 0; for (auto& p : pm.all()) if (p.p.modernClock) ++mc;
        CHECK (mc >= 80, "modern-clock presets present");
        int x = 0, dual = 0; for (auto& p : pm.all()) { if (p.p.x10) ++x; if (p.p.audition2 >= 0) ++dual; }
        CHECK (x >= 40 && dual >= 80, "10x and two-program presets present");
        // no two factory presets have the same panel
        bool dup = false; const auto& all = pm.all();
        for (size_t i = 0; i < all.size() && ! dup; ++i) for (size_t j = i + 1; j < all.size(); ++j)
            if (all[i].factory && all[j].factory && sameParams (all[i].p, all[j].p)) { dup = true; break; }
        CHECK (! dup, "no duplicate factory panels");
    }
    std::printf (fails ? "%d preset test(s) FAILED\n" : "preset tests: all passed\n", fails);
    return fails ? 1 : 0;
}
