#include "Hacks.hpp"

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
        // page 2 - level / misc
        { "auto-retry",     "Auto retry",       "Restarts instantly after death.",     2 },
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
    };

    State& state() {
        static State s;
        return s;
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
    return settingBool(info(hack)->id);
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
    if (settingBool("speedhack")) {
        speed = static_cast<float>(Mod::get()->getSettingValue<double>("speed-value"));
    }
    dir->getScheduler()->setTimeScale(speed);
}

void setEnabled(Hack hack, bool value) {
    Mod::get()->setSettingValue(info(hack)->id, value);
    if (hack == Hack::Speedhack) applySpeed();
}

void initSettings() {
    listenForSettingChanges<bool>("speedhack", [](bool) {
        applySpeed();
    });
    listenForSettingChanges<double>("speed-value", [](double) {
        applySpeed();
    });
}

} // namespace mh
