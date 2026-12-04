#include "Replay.hpp"

#include <cmath>

using namespace geode::prelude;

namespace mhr {

namespace {
    // Inputs of the current recording. In practice this buffer is stitched:
    // every retry drops the failed part after the checkpoint and keeps the
    // part that was already proven, so the result is one clean pass.
    std::vector<Input> g_buf;
    std::vector<Input> g_playback;

    size_t g_cursor = 0;
    bool g_recording = false;
    bool g_playing = false;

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

    std::string serialize(std::vector<Input> const& inputs) {
        std::string out = "mhr2\n";
        for (auto const& in : inputs) {
            out += fmt::format("{:.3f};{};{}\n", in.t, in.button, in.down ? 1 : 0);
        }
        return out;
    }

    std::vector<Input> parse(std::string const& text) {
        std::vector<Input> inputs;
        std::stringstream ss(text);
        std::string line;
        bool first = true;
        bool legacy = false;

        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();

            if (first) {
                first = false;
                if (line.rfind("mhr2", 0) == 0) continue;
                if (line.rfind("mhr1", 0) == 0) {
                    legacy = true;
                    continue;
                }
            }
            if (line.empty()) continue;

            std::stringstream ls(line);
            std::string a, b, c;
            if (!std::getline(ls, a, ';')) continue;
            if (!std::getline(ls, b, ';')) continue;
            if (!std::getline(ls, c, ';')) continue;

            Input in;
            try {
                in.t = std::stod(a);
            } catch (...) {
                continue;
            }
            // Old files counted frames; convert them to seconds.
            if (legacy) in.t /= 60.0;

            try {
                in.button = std::stoi(b);
            } catch (...) {
                continue;
            }
            in.down = c != "0";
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

    // Keeps the buffer monotonic in time.
    void trimTail(double from) {
        while (!g_buf.empty() && g_buf.back().t >= from - 1e-6) {
            g_buf.pop_back();
        }
    }
}

bool recording() { return g_recording; }
bool playing() { return g_playing; }

bool hasReplay() {
    return utils::file::readString(lastReplayPath()).isOk();
}

void beginRecording() {
    g_buf.clear();
    g_cursor = 0;
    g_playing = false;
    g_recording = true;

    double start = nowTime();
    log::info("[replay] recording started at {:.2f}s", start);
    Notification::create("Recording inputs", NotificationIcon::Info)->show();

    if (start > 0.5) {
        Notification::create(
            fmt::format("Recording from {:.1f}s", start),
            NotificationIcon::Warning
        )->show();
    }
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

    if (auto playLayer = PlayLayer::get()) {
        playLayer->resetLevel();
    }

    double start = nowTime();
    g_cursor = 0;
    while (g_cursor < g_playback.size() && g_playback[g_cursor].t < start - 1e-6) {
        ++g_cursor;
    }

    log::info("[replay] playback started: {} inputs from {:.2f}s", g_playback.size(), start);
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
        trimTail(t);
        log::info("[replay] attempt reset at {:.2f}s, stitched inputs: {}", t, g_buf.size());
    }

    if (g_playing) {
        g_cursor = 0;
        while (g_cursor < g_playback.size() && g_playback[g_cursor].t < t - 1e-6) {
            ++g_cursor;
        }
        log::info("[replay] playback rewound to {:.2f}s (cursor {}/{})", t, g_cursor, g_playback.size());
    }
}

void capture(PlayerButton button, bool down) {
    if (!g_recording || g_playing) return;

    double t = nowTime();

    // GD can report the same key twice in one frame; keep only real changes.
    if (!g_buf.empty()) {
        auto const& last = g_buf.back();
        if (last.button == static_cast<int>(button) && last.down == down && std::abs(last.t - t) < 1e-6) {
            return;
        }
    }

    g_buf.push_back({ t, static_cast<int>(button), down });

    if (g_buf.size() % 100 == 0) {
        log::info("[replay] captured {} inputs (t={:.2f}s)", g_buf.size(), t);
    }
}

void tick() {
    auto playLayer = PlayLayer::get();
    if (!playLayer) return;

    double t = playLayer->m_gameState.m_levelTime;

    if (g_playing && playLayer->m_player1) {
        while (g_cursor < g_playback.size() && g_playback[g_cursor].t <= t) {
            auto const& in = g_playback[g_cursor];
            auto button = static_cast<PlayerButton>(in.button);
            if (in.down) {
                playLayer->m_player1->pushButton(button);
            } else {
                playLayer->m_player1->releaseButton(button);
            }
            ++g_cursor;
        }

        if (g_cursor >= g_playback.size()) {
            g_playing = false;
            log::info("[replay] playback finished at {:.2f}s", t);
        }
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
