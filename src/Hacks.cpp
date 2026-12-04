#include "Hacks.hpp"

using namespace geode::prelude;

namespace mh {

namespace {
    HackInfo const kInfo[] = {
        { "noclip",        "Noclip",           "Ignore death. Sandbox only." },
        { "bot",           "Bot (auto jump)",  "Jumps on ground contact. Sandbox only." },
        { "speedhack",     "Speed",            "Game speed multiplier. Sandbox only." },
        { "hitbox",        "Hitboxes",         "Draw collision boxes on the player." },
        { "hitbox-player", "Player hitbox",    "Box around the player." },
        { "show-perms",    "Show permissions", "Print the loaded mod list to the console." },
        { "safe-mode",     "Safe Mode",        "Cheat runs are never recorded." },
    };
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
