#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace mh {

enum class Hack {
    Noclip,
    Bot,
    Speedhack,
    Hitbox,
    HitboxPlayer,
    ShowPerms,
    SafeMode,
    _Count
};

struct HackInfo {
    char const* id;
    char const* name;
    char const* note;
};

HackInfo const* info(Hack hack);

bool enabled(Hack hack);
void setEnabled(Hack hack, bool value);

void initSettings();

bool safeModeOn();
bool cheatUsed();
void markCheat();
void markBlocked();

void applySpeed();

void setSandbox(bool active);
bool cheatsAnywhere();
bool sandboxActive();

} // namespace mh
