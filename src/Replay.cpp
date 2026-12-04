#include "Replay.hpp"

using namespace geode::prelude;

namespace mhr {

namespace {
    std::vector<Frame> g_frames;
    std::vector<Frame> g_playback;
    int g_frame = 0;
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

    // A macro always starts from the beginning of an attempt, so every
    // recording/playback restarts the level first.
    void restartAttempt() {
        if (auto pl = PlayLayer::get()) {
            pl->resetLevel();
        }
    }

    std::string serialize(std::vector<Frame> const& frames) {
        std::string out = "mhr1\n";
        for (auto const& f : frames) {
            out += fmt::format("{};{};{}\n", f.frame, f.button, f.down ? 1 : 0);
        }
        return out;
    }

    int safeInt(std::string const& s, int fallback) {
        try {
            return std::stoi(s);
        } catch (...) {
            return fallback;
        }
    }

    std::vector<Frame> parse(std::string const& text) {
        std::vector<Frame> frames;
        std::stringstream ss(text);
        std::string line;
        bool first = true;

        while (std::getline(ss, line)) {
            if (first) {
                first = false;
                if (line.rfind("mhr1", 0) == 0) continue;
            }
            if (line.empty()) continue;

            std::stringstream ls(line);
            std::string a, b, c;
            if (!std::getline(ls, a, ';')) continue;
            if (!std::getline(ls, b, ';')) continue;
            if (!std::getline(ls, c, ';')) continue;

            Frame f;
            f.frame = safeInt(a, 0);
            f.button = safeInt(b, 0);
            f.down = c != "0";
            frames.push_back(f);
        }
        return frames;
    }

    void saveTo(std::string const& fileName) {
        auto path = replayDir() / fileName;
        auto res = utils::file::writeString(path, serialize(g_frames));
        if (!res.isOk()) {
            Notification::create("Replay save failed", NotificationIcon::Error)->show();
        }
    }
}

bool recording() { return g_recording; }
bool playing() { return g_playing; }

bool hasReplay() {
    return utils::file::readString(lastReplayPath()).isOk();
}

void beginRecording() {
    g_frames.clear();
    g_frame = 0;
    g_cursor = 0;
    g_playing = false;
    g_recording = true;

    log::info("[replay] recording started");
    Notification::create("Recording inputs", NotificationIcon::Info)->show();
    restartAttempt();
}

void endRecording(bool save) {
    if (!g_recording) return;
    g_recording = false;

    log::info("[replay] recording stopped: {} inputs", g_frames.size());

    if (!save) return;

    if (g_frames.size() < 2) {
        log::warn("[replay] recording too short, keeping the previous replay");
        Notification::create("Recording too short", NotificationIcon::Warning)->show();
        return;
    }

    saveTo("last.mhr");
    saveTo(fmt::format("replay-{}.mhr", static_cast<long long>(std::time(nullptr))));

    Notification::create(
        fmt::format("Replay saved: {} inputs", g_frames.size()),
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

    log::info("[replay] playback started: {} inputs", g_playback.size());
    Notification::create(
        fmt::format("Replaying {} inputs", g_playback.size()),
        NotificationIcon::Info
    )->show();

    restartAttempt();
    return true;
}

void stopPlayback() {
    g_playing = false;
    g_cursor = 0;
}

void onAttemptReset() {
    g_frame = 0;
    g_cursor = 0;
    if (g_recording) g_frames.clear();
}

void capture(PlayerButton button, bool down) {
    if (!g_recording || g_playing) return;

    // GD can report the same key twice in one frame; keep only real changes.
    if (!g_frames.empty()) {
        auto const& last = g_frames.back();
        if (last.frame == g_frame && last.button == static_cast<int>(button) && last.down == down) {
            return;
        }
    }

    g_frames.push_back({ g_frame, static_cast<int>(button), down });
    if (g_frames.size() % 200 == 0) {
        log::info("[replay] captured {} inputs (frame {})", g_frames.size(), g_frame);
    }
}

void tick() {
    auto playLayer = PlayLayer::get();

    if (g_playing) {
        if (playLayer && playLayer->m_player1) {
            while (g_cursor < g_playback.size() && g_playback[g_cursor].frame <= g_frame) {
                auto const& f = g_playback[g_cursor];
                auto button = static_cast<PlayerButton>(f.button);
                if (f.down) {
                    playLayer->m_player1->pushButton(button);
                } else {
                    playLayer->m_player1->releaseButton(button);
                }
                ++g_cursor;
            }
        }

        if (g_frame % 300 == 0) {
            log::info("[replay] frame {} cursor {}/{}", g_frame, g_cursor, g_playback.size());
        }

        if (g_cursor >= g_playback.size()) {
            g_playing = false;
            log::info("[replay] playback finished at frame {}", g_frame);
        }
    }

    ++g_frame;
}

std::string statusText() {
    if (g_recording) return fmt::format("REC {}", g_frames.size());
    if (g_playing) return fmt::format("PLAY {}/{}", g_cursor, g_playback.size());
    if (hasReplay()) return "replay ready";
    return "no replay";
}

} // namespace mhr
