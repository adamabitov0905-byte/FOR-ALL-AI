#include "Hacks.hpp"

#include <array>
#include <fstream>

using namespace geode::prelude;

namespace mh {

namespace {
    HackInfo const kInfo[] = {
        // page 0 - player
        { "noclip",         "Noclip",           "Ignore death completely.",            0 },
        { "bot",            "Bot (auto jump)",  "Jumps whenever it touches ground.",   0 },
        { "speedhack",      "Speed",            "Game speed multiplier.",              0 },
        { "hide-player",    "Hide player",      "Player icon is invisible.",           0 },
        // page 1 - visuals
        { "hitbox",         "Hitboxes",         "Draw collision boxes.",               1 },
        { "hitbox-player",  "Player hitbox",    "Box around the player.",              1 },
        { "hide-background","Hide background",  "Removes the level background.",       1 },
        { "hide-ground",    "Hide ground",      "Removes the ground layers.",          1 },
        { "hide-objects",   "Hide objects",     "Hides level objects.",                1 },
        { "hide-ui",        "Hide UI",          "Hides the in-game UI layer.",         1 },
        { "no-particles",   "No particles",     "Disables particle layers.",           1 },
        { "layout-mode",    "Layout mode",      "Hides background, ground and particles.", 1 },
        // page 2 - level / misc
        { "auto-retry",     "Auto retry",       "Restarts instantly after death.",     2 },
        { "freeze-time",    "Freeze time",      "Stops the level clock.",              2 },
        { "show-info",      "Show stats",       "FPS and level time on screen.",       2 },
        { "show-perms",     "Show mods",        "Print loaded mods to the log.",       2 },
        { "safe-mode",      "Safe Mode",        "Cheat runs are never recorded.",      2 },
    };

    char const* const kPageNames[] = { "PLAYER", "VISUALS", "LEVEL" };
    constexpr int kPageCount = sizeof(kPageNames) / sizeof(kPageNames[0]);

    static_assert(sizeof(kInfo) / sizeof(kInfo[0]) == static_cast<size_t>(Hack::_Count));

    struct State {
        bool cheat = false;
        bool blocked = false;
        bool sandbox = false;
        std::array<bool, static_cast<size_t>(Hack::_Count)> flags{};
        bool loaded = false;
    };

    State& state() {
        static State s;
        return s;
    }

    auto flagsPath() {
        return Mod::get()->getSaveDir() / "hacks.txt";
    }

    // Hack states live in their own file and are written synchronously: the
    // Geode settings store is not reliable here (values were lost on restart).
    void saveFlags() {
        std::ofstream out(flagsPath().string(), std::ios::trunc);
        if (!out) return;
        out << "mhflags1\n";
        for (size_t i = 0; i < static_cast<size_t>(Hack::_Count); ++i) {
            out << kInfo[i].id << '=' << (state().flags[i] ? 1 : 0) << '\n';
        }
    }

    void loadFlags() {
        auto& s = state();
        if (s.loaded) return;

        for (size_t i = 0; i < static_cast<size_t>(Hack::_Count); ++i) {
            auto id = std::string(kInfo[i].id);
            bool fallback = false;
            if (Mod::get()->hasSetting(id)) {
                fallback = Mod::get()->getSettingValue<bool>(id);
            }
            s.flags[i] = fallback;
        }

        std::ifstream in(flagsPath().string());
        if (in) {
            std::string line;
            std::getline(in, line);
            while (std::getline(in, line)) {
                auto eq = line.find('=');
                if (eq == std::string::npos) continue;
                auto id = line.substr(0, eq);
                bool value = line.substr(eq + 1) == "1";
                for (size_t i = 0; i < static_cast<size_t>(Hack::_Count); ++i) {
                    if (id == kInfo[i].id) s.flags[i] = value;
                }
            }
        }

        s.loaded = true;
        log::info("[hacks] flags loaded");
    }

    bool settingBool(char const* id) {
        return Mod::get()->getSettingValue<bool>(id);
    }
}

HackInfo const* info(Hack hack) {
    return &kInfo[static_cast<size_t>(hack)];
}

int pageCount() {
    return kPageCount;
}

char const* pageName(int page) {
    if (page < 0 || page >= kPageCount) return kPageNames[0];
    return kPageNames[page];
}

bool enabled(Hack hack) {
    auto& s = state();
    if (!s.loaded) loadFlags();
    return s.flags[static_cast<size_t>(hack)];
}

bool safeModeOn() {
    return settingBool("safe-mode");
}

bool cheatUsed() {
    return state().cheat;
}

void markCheat() {
    state().cheat = true;
    if (safeModeOn()) state().blocked = true;
}

void markBlocked() {
    state().blocked = true;
}

void setSandbox(bool active) {
    state().sandbox = active;
    state().cheat = false;
    state().blocked = false;
}

bool cheatsAnywhere() {
    return settingBool("cheats-anywhere");
}

bool sandboxActive() {
    return cheatsAnywhere() || state().sandbox;
}

void applySpeed() {
    auto dir = CCDirector::sharedDirector();
    if (!dir) return;

    float speed = 1.f;
    if (enabled(Hack::FreezeTime)) {
        speed = 0.f;
    } else if (enabled(Hack::Speedhack)) {
        speed = static_cast<float>(Mod::get()->getSettingValue<double>("speed-value"));
    }
    dir->getScheduler()->setTimeScale(speed);
}

void setEnabled(Hack hack, bool value) {
    auto& s = state();
    if (!s.loaded) loadFlags();
    s.flags[static_cast<size_t>(hack)] = value;
    saveFlags();

    if (hack == Hack::Speedhack || hack == Hack::FreezeTime) {
        applySpeed();
    }
    log::info("[hacks] {} = {}", info(hack)->id, value ? "on" : "off");
}

void initSettings() {
    loadFlags();

    listenForSettingChanges<bool>("speedhack", [](bool) {
        applySpeed();
    });
    listenForSettingChanges<double>("speed-value", [](double) {
        applySpeed();
    });
}

} // namespace mh
