#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace mhr {

// One input event. `frame` drives playback (GD physics is frame based, so this
// never drifts), `t` is the level time used to cut failed practice attempts.
struct Input {
    int frame;
    double t;
    int button;
    bool down;
};

bool recording();
bool playing();
bool hasReplay();

void beginRecording();
void endRecording(bool save);

bool beginPlayback();
void stopPlayback();

// Dispatches the recorded inputs that are due on the current frame.
void tick();
// Called whenever a new attempt starts (retry, checkpoint respawn).
void onAttemptReset();
// Called from the input hooks.
void capture(PlayerButton button, bool down);

// Called when the player dies during a playback (desync diagnostics).
void logDeath();

std::string statusText();

} // namespace mhr
