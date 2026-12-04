#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace mh {

enum class Hack {
    // page 0 - player
    Noclip,
    Bot,
    Speedhack,
    HidePlayer,
    // page 1 - visuals
    Hitbox,
    HitboxPlayer,
    HideBackground,
    HideGround,
    HideObjects,
    HideUI,
    NoParticles,
    LayoutMode,
    // page 2 - level / misc
    AutoRetry,
    FreezeTime,
    ShowInfo,
    ShowPerms,
    SafeMode,
    _Count
};

struct HackInfo {
    char const* id;
    char const* name;
    char const* note;
    int page;
};

HackInfo const* info(Hack hack);

int pageCount();
char const* pageName(int page);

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
