#include "../Hacks.hpp"
#include "../Replay.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

using namespace geode::prelude;

// ------------------------------------------------------------------ PlayLayer

class $modify(MHPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* badge = nullptr;
    };

#if GEODE_COMP_GD_VERSION >= 22091
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
#else
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
#endif

        bool editorRun = level && level->m_levelType == GJLevelType::Editor;
        mh::setSandbox(editorRun);

        // In practice a run is stitched from every attempt, so recording
        // starts on its own as soon as the run begins.
        if (this->m_isPracticeMode && Mod::get()->getSettingValue<bool>("auto-record")) {
            mhr::beginRecording();
        }

        bool wantsCheats = mh::enabled(mh::Hack::Noclip) || mh::enabled(mh::Hack::Bot);

        if (wantsCheats && !editorRun && !mh::cheatsAnywhere()) {
            FLAlertLayer::create(
                "MegaHack",
                "Cheats are <cr>disabled</c> outside the level editor.\n"
                "Enable <cy>Cheats anywhere</c> in the mod settings to change that.",
                "OK"
            )->show();
        }

        if (mh::enabled(mh::Hack::Speedhack)) {
            mh::applySpeed();
        }

        auto badge = CCLabelBMFont::create("", "chatFont.fnt");
        badge->setScale(0.65f);
        badge->setAnchorPoint({0.f, 0.5f});
        badge->setPosition({6.f, 14.f});
        badge->setID("mh-status-badge"_spr);
        badge->setOpacity(0);
        this->addChild(badge, 100);
        m_fields->badge = badge;

        this->updateBadge();
        return true;
    }

    void updateBadge() {
        if (!m_fields->badge) return;

        std::string text;
        if (mh::enabled(mh::Hack::Noclip) && mh::sandboxActive()) text += "NC ";
        if (mh::enabled(mh::Hack::Bot) && mh::sandboxActive()) text += "BOT ";
        if (mh::enabled(mh::Hack::Speedhack)) text += "SPD ";
        if (mh::safeModeOn() && !text.empty()) text += "| SAFE";

        if (mhr::recording()) text += "| " + mhr::statusText();
        if (mhr::playing()) text += "| " + mhr::statusText();

        m_fields->badge->setString(text.c_str());
        m_fields->badge->setOpacity(text.empty() ? 0 : 210);
        m_fields->badge->setColor({255, 140, 90});
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        mhr::onAttemptReset();
        this->updateBadge();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        bool isMain = player && this->m_player1 == player;

        // While replaying, a death means the macro diverged: log where exactly.
        if (isMain && mhr::playing()) {
            mhr::logDeath();
        }

        if (isMain && mh::enabled(mh::Hack::Noclip) && mh::sandboxActive()) {
            mh::markCheat();
            this->updateBadge();
            return;
        }

        PlayLayer::destroyPlayer(player, object);
    }

    void levelComplete() {
        if (mhr::recording()) {
            mhr::endRecording(true);
            this->updateBadge();
        }

        if (mh::safeModeOn() && mh::cheatUsed()) {
            mh::markBlocked();
            Notification::create("Safe Mode: progress was not recorded", NotificationIcon::Warning)->show();
            return;
        }

        PlayLayer::levelComplete();
    }

    void onQuit() {
        if (mhr::recording()) mhr::endRecording(true);
        mhr::stopPlayback();

        if (auto dir = CCDirector::sharedDirector()) {
            dir->getScheduler()->setTimeScale(1.f);
        }
        mh::setSandbox(false);
        PlayLayer::onQuit();
    }
};

// ---------------------------------------------------- bot + hitbox + recording

class $modify(MHPlayer, PlayerObject) {
    struct Fields {
        CCLayerColor* box = nullptr;
    };

    bool init(int player, int ship, GJBaseGameLayer* gameLayer, cocos2d::CCLayer* layer, bool playLayer) {
        if (!PlayerObject::init(player, ship, gameLayer, layer, playLayer)) return false;

        auto box = CCLayerColor::create({255, 51, 153, 90}, 30.f, 30.f);
        box->setPosition({-15.f, -15.f});
        box->setID("mh-player-box"_spr);
        this->addChild(box, 60);
        m_fields->box = box;
        return true;
    }

    bool pushButton(PlayerButton button) {
        mhr::capture(button, true);
        return PlayerObject::pushButton(button);
    }

    bool releaseButton(PlayerButton button) {
        mhr::capture(button, false);
        return PlayerObject::releaseButton(button);
    }

    void update(float dt) {
        PlayerObject::update(dt);

        if (m_fields->box) {
            m_fields->box->setVisible(
                mh::enabled(mh::Hack::Hitbox) && mh::enabled(mh::Hack::HitboxPlayer)
            );
        }

        auto playLayer = PlayLayer::get();
        if (!playLayer || playLayer->m_player1 != this) return;
        if (!mh::enabled(mh::Hack::Bot) || !mh::sandboxActive()) return;
        if (this->m_isDead) return;

        if (this->m_isOnGround) {
            this->pushButton(PlayerButton::Jump);
            mh::markCheat();
        }
    }
};

// -------------------------------------------------------- frame driver (macro)

// PlayLayer has no update(float) in 2.2 - the frame loop lives on GJBaseGameLayer,
// so the replay tick has to be driven from there.
class $modify(MHBaseGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        if (auto playLayer = PlayLayer::get()) {
            mhr::tick();

            static int counter = 0;
            if ((++counter % 15) == 0) {
                static_cast<MHPlayLayer*>(playLayer)->updateBadge();
            }
        }
        GJBaseGameLayer::update(dt);
    }
};
