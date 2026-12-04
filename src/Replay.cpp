#include "Replay.hpp"

#include <cmath>
#include <ctime>
#include <utility>

using namespace geode::prelude;

namespace mhr {

namespace {
    std::vector<Input> g_buf;       // stitched recording
    std::vector<Input> g_playback;  // replay being played

    // frame -> level time of the attempt being recorded, used to convert a
    // checkpoint position back into the stitched frame timeline.
    std::vector<std::pair<int, double>> g_hist;

    int g_frame = 0;
    size_t g_cursor = 0;
    bool g_recording = false;
    bool g_playing = false;

    // Last dispatched state per button, so a replay never repeats a press.
    bool g_state[3] = { false, false, false };

    auto replayDir() {
        auto dir = Mod::get()->getSaveDir() / "replays";
        (void)utils::file::createDirectoryAll(dir);
        return dir;
    }

    auto lastReplayPath() {
        return replayDir() / "last.mhr";
    }

    double nowTime() {
        if (auto playLayer = PlayLayer::get()) {
            return playLayer->m_gameState.m_levelTime;
        }
        return 0.0;
    }

    bool playerDead() {
        if (auto playLayer = PlayLayer::get()) {
            return playLayer->m_player1 && playLayer->m_player1->m_isDead;
        }
        return false;
    }

    std::string serialize(std::vector<Input> const& inputs) {
        std::string out = "mhr3\n";
        for (auto const& in : inputs) {
            out += fmt::format("{};{:.3f};{};{}\n", in.frame, in.t, in.button, in.down ? 1 : 0);
        }
        return out;
    }

    std::vector<Input> parse(std::string const& text) {
        std::vector<Input> inputs;
        std::stringstream ss(text);
        std::string line;
        int header = 3;

        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;

            if (line.rfind("mhr", 0) == 0) {
                if (line.rfind("mhr1", 0) == 0) header = 1;
                else if (line.rfind("mhr2", 0) == 0) header = 2;
                else header = 3;
                continue;
            }

            std::vector<std::string> parts;
            std::stringstream ls(line);
            std::string part;
            while (std::getline(ls, part, ';')) parts.push_back(part);

            Input in{ 0, 0.0, 0, false };
            try {
                if (header == 3) {
                    if (parts.size() < 4) continue;
                    in.frame = std::stoi(parts[0]);
                    in.t = std::stod(parts[1]);
                    in.button = std::stoi(parts[2]);
                    in.down = parts[3] != "0";
                } else if (header == 2) {
                    if (parts.size() < 3) continue;
                    in.t = std::stod(parts[0]);
                    in.frame = static_cast<int>(std::lround(in.t * 60.0));
                    in.button = std::stoi(parts[1]);
                    in.down = parts[2] != "0";
                } else {
                    if (parts.size() < 3) continue;
                    in.frame = std::stoi(parts[0]);
                    in.t = in.frame / 60.0;
                    in.button = std::stoi(parts[1]);
                    in.down = parts[2] != "0";
                }
            } catch (...) {
                continue;
            }
            inputs.push_back(in);
        }
        return inputs;
    }

    void saveTo(std::string const& fileName) {
        auto path = replayDir() / fileName;
        auto res = utils::file::writeString(path, serialize(g_buf));
        if (!res.isOk()) {
            log::warn("[replay] failed to write {}", fileName);
            Notification::create("Replay save failed", NotificationIcon::Error)->show();
        }
    }

    // Frame of the stitched timeline that corresponds to level time `t`.
    int frameAtTime(double t) {
        int best = 0;
        double bestDiff = 1e9;
        for (auto const& entry : g_hist) {
            double diff = std::abs(entry.second - t);
            if (diff < bestDiff) {
                bestDiff = diff;
                best = entry.first;
            }
            if (entry.second > t) break;
        }
        return best;
    }

    void cutAfter(double t) {
        while (!g_buf.empty() && g_buf.back().t >= t - 1e-6) {
            g_buf.pop_back();
        }
        int keep = frameAtTime(t);
        while (!g_hist.empty() && g_hist.back().first > keep) {
            g_hist.pop_back();
        }
        g_frame = keep + 1;
    }

    int buttonSlot(PlayerButton button) {
        int slot = static_cast<int>(button);
        return (slot >= 0 && slot < 3) ? slot : -1;
    }

    // Frame of a timeline where a given level time happens (inputs carry both,
    // so the mapping is exact between two neighbouring events).
    int frameForTime(std::vector<Input> const& inputs, double t) {
        if (inputs.empty()) return 0;
        if (t <= inputs.front().t) return inputs.front().frame;

        for (size_t i = 1; i < inputs.size(); ++i) {
            if (inputs[i].t >= t) {
                auto const& a = inputs[i - 1];
                auto const& b = inputs[i];
                double span = b.t - a.t;
                if (span < 1e-9) return b.frame;
                double k = (t - a.t) / span;
                return static_cast<int>(std::lround(a.frame + k * (b.frame - a.frame)));
            }
        }
        return inputs.back().frame;
    }

    int replayOffset() {
        auto mod = Mod::get();
        if (!mod->hasSetting("replay-offset")) return 0;
        return mod->getSettingValue<int>("replay-offset");
    }
}

bool recording() { return g_recording; }
bool playing() { return g_playing; }

bool hasReplay() {
    return utils::file::readString(lastReplayPath()).isOk();
}

void beginRecording() {
    g_buf.clear();
    g_hist.clear();
    g_cursor = 0;
    g_frame = 0;
    g_playing = false;
    g_recording = true;
    g_hist.emplace_back(0, nowTime());

    log::info("[replay] recording started at {:.2f}s", nowTime());
    Notification::create("Recording inputs", NotificationIcon::Info)->show();
}

void endRecording(bool save) {
    if (!g_recording) return;
    g_recording = false;

    log::info("[replay] recording stopped: {} inputs over {:.2f}s", g_buf.size(), g_buf.empty() ? 0.0 : g_buf.back().t);

    if (!save) return;

    if (g_buf.size() < 2) {
        log::warn("[replay] recording too short, keeping the previous replay");
        Notification::create("Recording too short", NotificationIcon::Warning)->show();
        return;
    }

    saveTo("last.mhr");
    saveTo(fmt::format("replay-{}.mhr", static_cast<long long>(std::time(nullptr))));

    Notification::create(
        fmt::format("Replay saved: {} inputs, {:.1f}s", g_buf.size(), g_buf.back().t),
        NotificationIcon::Success
    )->show();
}

bool beginPlayback() {
    auto txt = utils::file::readString(lastReplayPath());
    if (!txt.isOk()) {
        log::warn("[replay] no replay file");
        Notification::create("No replay found", NotificationIcon::Warning)->show();
        return false;
    }

    g_playback = parse(txt.unwrap());
    if (g_playback.empty()) {
        log::warn("[replay] replay file is empty");
        Notification::create("Replay is empty", NotificationIcon::Warning)->show();
        return false;
    }

    g_recording = false;
    g_playing = true;
    g_cursor = 0;
    g_frame = 0;
    for (auto& state : g_state) state = false;

    if (auto playLayer = PlayLayer::get()) {
        playLayer->resetLevel();
    }

    double start = nowTime();
    size_t cursor = 0;
    while (cursor < g_playback.size() && g_playback[cursor].t < start - 1e-6) {
        ++cursor;
    }

    g_cursor = cursor;
    // The first update after the reset is frame 0 of the level, exactly like
    // it was on the recording side - do not jump ahead to the first input.
    g_frame = start > 0.5 ? frameForTime(g_playback, start) : 0;

    log::info("[replay] playback started: {} inputs, from frame {} ({:.2f}s, offset {})", g_playback.size(), g_frame, start, replayOffset());
    Notification::create(
        fmt::format("Replaying {} inputs", g_playback.size()),
        NotificationIcon::Info
    )->show();
    return true;
}

void stopPlayback() {
    g_playing = false;
    g_cursor = 0;
}

void onAttemptReset() {
    double t = nowTime();

    if (g_recording) {
        // Practice respawns at the checkpoint: everything recorded after it
        // belongs to the failed attempt and must not reach the replay.
        cutAfter(t);
        log::info("[replay] attempt reset at {:.2f}s -> frame {}, stitched inputs: {}", t, g_frame, g_buf.size());
    }

    if (g_playing) {
        size_t cursor = 0;
        while (cursor < g_playback.size() && g_playback[cursor].t < t - 1e-6) {
            ++cursor;
        }
        g_cursor = cursor;
        g_frame = frameForTime(g_playback, t);
        for (auto& state : g_state) state = false;

        log::info("[replay] playback rewound to {:.2f}s (frame {}, cursor {}/{})", t, g_frame, g_cursor, g_playback.size());
    }
}

void capture(PlayerButton button, bool down) {
    if (!g_recording || g_playing) return;
    // Presses during the death animation are not part of a successful run.
    if (playerDead()) return;

    double t = nowTime();

    if (!g_buf.empty()) {
        auto const& last = g_buf.back();
        if (last.frame == g_frame && last.button == static_cast<int>(button) && last.down == down) {
            return;
        }
    }

    g_buf.push_back({ g_frame, t, static_cast<int>(button), down });

    if (g_buf.size() % 100 == 0) {
        log::info("[replay] captured {} inputs (frame {}, t={:.2f}s)", g_buf.size(), g_frame, t);
    }
}

void tick() {
    auto playLayer = PlayLayer::get();
    if (!playLayer) return;

    double t = playLayer->m_gameState.m_levelTime;

    if (g_recording) {
        g_hist.emplace_back(g_frame, t);
        if (g_hist.size() > 120000) {
            g_hist.erase(g_hist.begin(), g_hist.begin() + 60000);
        }
    }

    if (g_playing && playLayer->m_player1) {
        int offset = replayOffset();
        while (g_cursor < g_playback.size() && g_playback[g_cursor].frame <= g_frame + offset) {
            auto const& in = g_playback[g_cursor];
            auto button = static_cast<PlayerButton>(in.button);
            int slot = buttonSlot(button);

            if (slot < 0 || g_state[slot] != in.down) {
                if (in.down) {
                    playLayer->m_player1->pushButton(button);
                } else {
                    playLayer->m_player1->releaseButton(button);
                }
                if (slot >= 0) g_state[slot] = in.down;
            }

            if (g_cursor < 8) {
                log::info("[replay] in #{} rec t={:.3f} now t={:.3f} lag {} frames",
                    g_cursor, in.t, t, g_frame - in.frame);
            }
            ++g_cursor;
        }

        if (g_cursor >= g_playback.size()) {
            g_playing = false;
            log::info("[replay] playback finished at frame {} ({:.2f}s)", g_frame, t);
        }
    }

    ++g_frame;
}

void logDeath() {
    if (!g_playing) return;

    double t = nowTime();
    log::info("[replay] death during playback at frame {} ({:.2f}s), cursor {}/{}", g_frame, t, g_cursor, g_playback.size());

    if (g_cursor > 0 && g_cursor <= g_playback.size()) {
        auto const& in = g_playback[g_cursor - 1];
        log::info("[replay] last dispatched #{} frame {} rec t={:.3f}", g_cursor - 1, in.frame, in.t);
    }
    if (g_cursor < g_playback.size()) {
        auto const& in = g_playback[g_cursor];
        log::info("[replay] next queued #{} frame {} rec t={:.3f}", g_cursor, in.frame, in.t);
    }
}

std::string statusText() {
    if (g_recording) {
        return fmt::format("REC {:.1f}s {}", nowTime(), g_buf.size());
    }
    if (g_playing) {
        return fmt::format("PLAY {}/{}", g_cursor, g_playback.size());
    }
    if (hasReplay()) return "replay ready";
    return "no replay";
}

} // namespace mhr
