#include "../Hacks.hpp"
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

        bool wantsCheats = mh::enabled(mh::Hack::Noclip) || mh::enabled(mh::Hack::Bot);

        if (wantsCheats && !editorRun) {
            FLAlertLayer::create(
                "MegaHack",
                "Cheats are <cr>disabled</c> outside the level editor.\n"
                "Open a level in the editor and press play to use them.",
                "OK"
            )->show();
        }

        if (editorRun && mh::enabled(mh::Hack::Speedhack)) {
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
        if (mh::enabled(mh::Hack::Speedhack) && mh::sandboxActive()) text += "SPD ";
        if (mh::safeModeOn() && !text.empty()) text += "| SAFE";

        m_fields->badge->setString(text.c_str());
        m_fields->badge->setOpacity(text.empty() ? 0 : 210);
        m_fields->badge->setColor({255, 140, 90});
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        bool isMain = player && this->m_player1 == player;

        if (isMain && mh::enabled(mh::Hack::Noclip) && mh::sandboxActive()) {
            mh::markCheat();
            this->updateBadge();
            return;
        }

        PlayLayer::destroyPlayer(player, object);
    }

    void levelComplete() {
        if (mh::safeModeOn() && (mh::sandboxActive() || mh::cheatUsed())) {
            mh::markBlocked();
            Notification::create("Safe Mode: progress was not recorded", NotificationIcon::Warning)->show();
            return;
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        if (auto dir = CCDirector::sharedDirector()) {
            dir->getScheduler()->setTimeScale(1.f);
        }
        mh::setSandbox(false);
        PlayLayer::onQuit();
    }
};

// ---------------------------------------------------- bot + player hitbox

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
