#include "Hacks.hpp"
#include "ui/HackMenu.hpp"
#include "Replay.hpp"
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>

#include <chrono>
#include <string>
#include <unordered_map>

using namespace geode::prelude;

// -------------------------------------------------------------------- pause

class $modify(MHPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        this->addHackButton();
    }

    void addHackButton() {
        auto menu = this->getChildByID("right-button-menu");
        if (!menu) menu = this->getChildByID("left-button-menu");
        if (!menu) return;

        auto spr = ButtonSprite::create("HACKS", "bigFont.fnt", "GJ_button_04.png", 0.6f);
        spr->setScale(0.75f);
        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(MHPauseLayer::onHackMenu)
        );
        btn->setID("mh-open-button"_spr);
        menu->addChild(btn);
        menu->updateLayout();
    }

    void onHackMenu(CCObject*) {
        mh::HackMenu::open();
    }
};

// --------------------------------------------------------------------- menu

class $modify(MHMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = this->getChildByID("bottom-menu");
        if (!menu) return true;

        auto icon = CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png");
        auto btn = CCMenuItemSpriteExtra::create(
            icon, this, menu_selector(MHMenuLayer::onHackMenu)
        );
        btn->setID("mh-menu-button"_spr);
        menu->addChild(btn);
        menu->updateLayout();
        return true;
    }

    void onHackMenu(CCObject*) {
        mh::HackMenu::open();
    }
};

// -------------------------------------------------------------------- entry

$on_mod(Loaded) {
    mh::initSettings();

    // GD can deliver the same physical key press more than once per frame
    // (dispatcher + raw input), so toggles need a small debounce or a single
    // F1 tap starts and immediately stops the recording.
    auto debounced = [](char const* id) {
        static std::unordered_map<std::string, std::chrono::steady_clock::time_point> last;
        auto now = std::chrono::steady_clock::now();
        auto it = last.find(id);
        if (it != last.end() && now - it->second < std::chrono::milliseconds(300)) {
            return false;
        }
        last[id] = now;
        return true;
    };

    listenForKeybindSettingPresses("open-menu", [debounced](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        if (!debounced("open-menu")) return;
        mh::HackMenu::open();
    });

    listenForKeybindSettingPresses("record-key", [debounced](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        if (!debounced("record-key")) return;
        if (!PlayLayer::get()) {
            Notification::create("Start a level first", NotificationIcon::Warning)->show();
            return;
        }
        if (mhr::recording()) mhr::endRecording(true);
        else mhr::beginRecording();
    });

    listenForKeybindSettingPresses("replay-key", [debounced](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        if (!debounced("replay-key")) return;
        if (!PlayLayer::get()) {
            Notification::create("Start a level first", NotificationIcon::Warning)->show();
            return;
        }
        mhr::beginPlayback();
    });

    log::info("MegaHack (Geode) loaded");
}
