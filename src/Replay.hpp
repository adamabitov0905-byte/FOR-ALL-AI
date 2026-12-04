#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace mhr {

struct Frame {
    int frame;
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

// Dispatches recorded inputs for the current frame and advances the counter.
void tick();
// Called whenever a new attempt starts.
void onAttemptReset();
// Called from the input hooks.
void capture(PlayerButton button, bool down);

std::string statusText();

} // namespace mhr
