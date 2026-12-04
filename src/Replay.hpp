#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace mhr {

// One input event, positioned by level time (seconds) so that attempts
// started from a practice checkpoint can be stitched into a single run.
struct Input {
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

// Dispatches the recorded inputs that are due at the current level time.
void tick();
// Called whenever a new attempt starts (retry, checkpoint respawn).
void onAttemptReset();
// Called from the input hooks.
void capture(PlayerButton button, bool down);

std::string statusText();

} // namespace mhr
