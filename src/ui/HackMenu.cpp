#include "HackMenu.hpp"
#include "../Hacks.hpp"
#include "../Replay.hpp"

using namespace geode::prelude;

namespace mh {

HackMenu* HackMenu::create() {
    auto ret = new HackMenu();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void HackMenu::open() {
    if (mh::enabled(mh::Hack::ShowPerms)) {
        for (auto mod : Loader::get()->getAllMods()) {
            log::info("[mods] {} {}", mod->getID(), mod->getVersion().toNonVString());
        }
    }

    auto scene = CCDirector::sharedDirector()->getRunningScene();
    if (!scene) return;
    if (scene->getChildByID("mh-hack-menu"_spr)) return;

    auto menu = HackMenu::create();
    menu->setID("mh-hack-menu"_spr);
    scene->addChild(menu, 1000);
}

bool HackMenu::init() {
    if (!CCLayer::init()) return false;

    auto winSize = CCDirector::sharedDirector()->getWinSize();

    auto dim = CCLayerColor::create({0, 0, 0, 120});
    dim->setContentSize(winSize);
    this->addChild(dim);

    constexpr float panelW = 340.f;
    constexpr float panelH = 430.f;
    constexpr float rowH = 38.f;

    m_panel = CCLayerColor::create({20, 22, 30, 235});
    m_panel->setContentSize({panelW, panelH});
    m_panel->setPosition({winSize.width / 2 - panelW / 2, winSize.height / 2 - panelH / 2});
    m_panel->setID("mh-panel"_spr);
    this->addChild(m_panel);

    auto title = CCLabelBMFont::create("MegaHack", "bigFont.fnt");
    title->setScale(0.6f);
    title->setPosition({panelW / 2, panelH - 20.f});
    title->setID("mh-title"_spr);
    m_panel->addChild(title);

    auto hint = CCLabelBMFont::create("sandbox: editor playtest only", "chatFont.fnt");
    hint->setScale(0.55f);
    hint->setOpacity(140);
    hint->setPosition({panelW / 2, panelH - 36.f});
    hint->setID("mh-hint"_spr);
    m_panel->addChild(hint);

    auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
    closeSpr->setScale(0.65f);
    auto closeBtn = CCMenuItemSpriteExtra::create(
        closeSpr, this, menu_selector(HackMenu::onClose)
    );
    closeBtn->setPosition({panelW - 18.f, panelH - 18.f});
    closeBtn->setID("mh-close"_spr);

    auto closeMenu = CCMenu::create();
    closeMenu->addChild(closeBtn);
    closeMenu->setPosition({0.f, 0.f});
    m_panel->addChild(closeMenu);

    auto rowMenu = CCMenu::create();
    rowMenu->setPosition({0.f, 0.f});
    rowMenu->setID("mh-rows"_spr);
    m_panel->addChild(rowMenu);

    auto count = static_cast<int>(Hack::_Count);
    float top = panelH - 58.f;

    for (int i = 0; i < count; ++i) {
        auto hack = static_cast<Hack>(i);
        auto meta = mh::info(hack);
        float y = top - rowH * static_cast<float>(i) - rowH / 2.f;

        auto label = CCLabelBMFont::create(meta->name, "bigFont.fnt");
        label->setScale(0.4f);
        label->setAnchorPoint({0.f, 0.5f});
        label->setPosition({14.f, y + 5.f});
        label->setID(fmt::format("mh-label-{}", meta->id));
        m_panel->addChild(label);

        auto note = CCLabelBMFont::create(meta->note, "chatFont.fnt");
        note->setScale(0.45f);
        note->setAnchorPoint({0.f, 0.5f});
        note->setOpacity(130);
        note->setPosition({14.f, y - 8.f});
        m_panel->addChild(note);

        auto off = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto on = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        auto toggle = CCMenuItemToggler::create(
            off, on, this, menu_selector(HackMenu::onToggle)
        );
        toggle->toggle(mh::enabled(hack));
        toggle->setTag(i);
        toggle->setPosition({panelW - 30.f, y});
        toggle->setID(fmt::format("mh-toggle-{}", meta->id));
        rowMenu->addChild(toggle);
    }

    auto btnMenu = CCMenu::create();
    btnMenu->setPosition({0.f, 0.f});
    btnMenu->setID("mh-replay-menu"_spr);
    m_panel->addChild(btnMenu);

    auto makeBtn = [&](char const* caption, float x, SEL_MenuHandler sel, char const* id) {
        auto spr = ButtonSprite::create(caption, "bigFont.fnt", "GJ_button_04.png", 0.45f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, sel);
        btn->setPosition({x, 34.f});
        btn->setID(id);
        btnMenu->addChild(btn);
    };

    makeBtn("REC", 62.f, menu_selector(HackMenu::onRecord), "mh-rec-btn"_spr);
    makeBtn("PLAY", 170.f, menu_selector(HackMenu::onPlay), "mh-play-btn"_spr);
    makeBtn("SAVE", 278.f, menu_selector(HackMenu::onSave), "mh-save-btn"_spr);

    auto status = CCLabelBMFont::create(mhr::statusText().c_str(), "chatFont.fnt");
    status->setScale(0.55f);
    status->setOpacity(160);
    status->setPosition({panelW / 2, 12.f});
    status->setID("mh-replay-status"_spr);
    m_panel->addChild(status);

    return true;
}

void HackMenu::onRecord(CCObject*) {
    if (mhr::recording()) {
        mhr::endRecording(true);
    } else {
        mhr::beginRecording();
    }
    this->removeFromParent();
}

void HackMenu::onPlay(CCObject*) {
    mhr::beginPlayback();
    this->removeFromParent();
}

void HackMenu::onSave(CCObject*) {
    if (mhr::recording()) mhr::endRecording(true);
    Notification::create("Replay saved", NotificationIcon::Success)->show();
}

void HackMenu::onToggle(CCObject* sender) {
    auto toggle = static_cast<CCMenuItemToggler*>(sender);
    auto hack = static_cast<Hack>(toggle->getTag());

    bool nowOn = toggle->isToggled();
    mh::setEnabled(hack, nowOn);

    if ((hack == Hack::Noclip || hack == Hack::Bot) && nowOn && !mh::sandboxActive()) {
        Notification::create("Applies only in an editor playtest", NotificationIcon::Info)->show();
    }
}

void HackMenu::onClose(CCObject*) {
    this->removeFromParent();
}

} // namespace mh
