#include "HackMenu.hpp"
#include "../Hacks.hpp"
#include "../Replay.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace mh {

namespace {
    constexpr float kMinRowHeight = 19.f;

    int s_page = 0;

    float clampf(float v, float lo, float hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    // Keeps a label inside the panel: shrinks the scale until it fits.
    void fitLabel(CCLabelBMFont* label, float baseScale, float maxWidth) {
        if (!label) return;
        float width = label->getContentSize().width * baseScale;
        float scale = baseScale;
        if (width > maxWidth && width > 0.f) {
            scale = baseScale * (maxWidth / width);
        }
        label->setScale(scale);
    }
}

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

    auto dim = CCLayerColor::create({0, 0, 0, 110});
    dim->setContentSize(winSize);
    this->addChild(dim);

    const float margin = 8.f;
    const float maxPanelW = winSize.width - margin * 2.f;
    const float maxPanelH = winSize.height - margin * 2.f;
    const float panelW = std::min(maxPanelW, clampf(winSize.width * 0.42f, 190.f, 240.f));

    const float headerH = 42.f;
    const float footerH = 66.f;

    // Collect the hacks that belong to the current page.
    std::vector<int> rows;
    int pages = mh::pageCount();
    if (s_page < 0) s_page = 0;
    if (s_page >= pages) s_page = pages - 1;

    for (int i = 0; i < static_cast<int>(Hack::_Count); ++i) {
        if (mh::info(static_cast<Hack>(i))->page == s_page) rows.push_back(i);
    }

    float available = maxPanelH;
    int count = rows.empty() ? 1 : static_cast<int>(rows.size());
    float rowH = (available - headerH - footerH) / static_cast<float>(count);
    rowH = clampf(rowH, kMinRowHeight, 30.f);

    float contentH = headerH + footerH + rowH * static_cast<float>(count);
    float panelH = clampf(contentH, 120.f, available);

    float px = (winSize.width - panelW) / 2.f;
    float py = (winSize.height - panelH) / 2.f;
    px = clampf(px, margin, std::max(margin, winSize.width - panelW - margin));
    py = clampf(py, margin, std::max(margin, winSize.height - panelH - margin));

    log::info("[menu] win {}x{} panel {}x{} at {},{} page {}", winSize.width, winSize.height, panelW, panelH, px, py, s_page);

    m_panel = CCLayerColor::create({18, 20, 28, 240});
    m_panel->setContentSize({panelW, panelH});
    m_panel->setPosition({px, py});
    m_panel->setID("mh-panel"_spr);
    this->addChild(m_panel);

    auto title = CCLabelBMFont::create("MegaHack", "bigFont.fnt");
    title->setScale(0.5f);
    title->setPosition({panelW / 2.f, panelH - 13.f});
    title->setID("mh-title"_spr);
    m_panel->addChild(title);

    auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
    closeSpr->setScale(0.5f);
    auto closeBtn = CCMenuItemSpriteExtra::create(
        closeSpr, this, menu_selector(HackMenu::onClose)
    );
    closeBtn->setPosition({panelW - 12.f, panelH - 12.f});
    closeBtn->setID("mh-close"_spr);

    auto closeMenu = CCMenu::create();
    closeMenu->addChild(closeBtn);
    closeMenu->setPosition({0.f, 0.f});
    m_panel->addChild(closeMenu);

    // Page switcher
    auto pageMenu = CCMenu::create();
    pageMenu->setPosition({0.f, 0.f});
    pageMenu->setID("mh-page-menu"_spr);
    m_panel->addChild(pageMenu);

    auto prevSpr = ButtonSprite::create("<", "bigFont.fnt", "GJ_button_04.png", 0.3f);
    auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(HackMenu::onPrevPage));
    prevBtn->setPosition({13.f, panelH - 30.f});
    prevBtn->setID("mh-page-prev"_spr);
    pageMenu->addChild(prevBtn);

    auto nextSpr = ButtonSprite::create(">", "bigFont.fnt", "GJ_button_04.png", 0.3f);
    auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(HackMenu::onNextPage));
    nextBtn->setPosition({panelW - 13.f, panelH - 30.f});
    nextBtn->setID("mh-page-next"_spr);
    pageMenu->addChild(nextBtn);

    auto pageLabel = CCLabelBMFont::create(
        fmt::format("{} {}/{}", mh::pageName(s_page), s_page + 1, pages).c_str(),
        "chatFont.fnt"
    );
    pageLabel->setScale(0.5f);
    pageLabel->setPosition({panelW / 2.f, panelH - 30.f});
    pageLabel->setID("mh-page-label"_spr);
    m_panel->addChild(pageLabel);

    auto rowMenu = CCMenu::create();
    rowMenu->setPosition({0.f, 0.f});
    rowMenu->setID("mh-rows"_spr);
    m_panel->addChild(rowMenu);

    float listTop = panelH - headerH;
    float listBottom = footerH;
    float usable = listTop - listBottom;
    float step = usable / static_cast<float>(count);

    for (size_t index = 0; index < rows.size(); ++index) {
        int hackIndex = rows[index];
        auto hack = static_cast<Hack>(hackIndex);
        auto meta = mh::info(hack);
        float y = listTop - step * (static_cast<float>(index) + 0.5f);

        auto label = CCLabelBMFont::create(meta->name, "bigFont.fnt");
        label->setScale(0.36f);
        label->setAnchorPoint({0.f, 0.5f});
        label->setPosition({8.f, y + (step > 23.f ? 4.f : 0.f)});
        label->setID(fmt::format("mh-label-{}", meta->id));
        fitLabel(label, 0.36f, panelW - 34.f);
        m_panel->addChild(label);

        if (step > 23.f) {
            auto note = CCLabelBMFont::create(meta->note, "chatFont.fnt");
            note->setScale(0.38f);
            note->setAnchorPoint({0.f, 0.5f});
            note->setOpacity(115);
            note->setPosition({8.f, y - 7.f});
            fitLabel(note, 0.38f, panelW - 16.f);
            m_panel->addChild(note);
        }

        auto off = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto on = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        auto toggle = CCMenuItemToggler::create(
            off, on, this, menu_selector(HackMenu::onToggle)
        );
        toggle->toggle(mh::enabled(hack));
        toggle->setScale(0.7f);
        toggle->setTag(hackIndex);
        toggle->setPosition({panelW - 20.f, y});
        toggle->setID(fmt::format("mh-toggle-{}", meta->id));
        rowMenu->addChild(toggle);
    }

    auto btnMenu = CCMenu::create();
    btnMenu->setPosition({0.f, 0.f});
    btnMenu->setID("mh-replay-menu"_spr);
    m_panel->addChild(btnMenu);

    float btnY = footerH - 22.f;
    makeSmallButton(btnMenu, "REC", panelW * 0.18f, btnY, menu_selector(HackMenu::onRecord), "mh-rec-btn"_spr);
    makeSmallButton(btnMenu, "PLAY", panelW * 0.5f, btnY, menu_selector(HackMenu::onPlay), "mh-play-btn"_spr);
    makeSmallButton(btnMenu, "SAVE", panelW * 0.82f, btnY, menu_selector(HackMenu::onSave), "mh-save-btn"_spr);

    // Replay frame offset, adjustable right here.
    auto offsetMenu = CCMenu::create();
    offsetMenu->setPosition({0.f, 0.f});
    offsetMenu->setID("mh-offset-menu"_spr);
    m_panel->addChild(offsetMenu);

    auto minusSpr = ButtonSprite::create("-", "bigFont.fnt", "GJ_button_04.png", 0.28f);
    auto minusBtn = CCMenuItemSpriteExtra::create(minusSpr, this, menu_selector(HackMenu::onOffset));
    minusBtn->setTag(-1);
    minusBtn->setPosition({12.f, 20.f});
    minusBtn->setID("mh-offset-minus"_spr);
    offsetMenu->addChild(minusBtn);

    auto plusSpr = ButtonSprite::create("+", "bigFont.fnt", "GJ_button_04.png", 0.28f);
    auto plusBtn = CCMenuItemSpriteExtra::create(plusSpr, this, menu_selector(HackMenu::onOffset));
    plusBtn->setTag(1);
    plusBtn->setPosition({panelW - 12.f, 20.f});
    plusBtn->setID("mh-offset-plus"_spr);
    offsetMenu->addChild(plusBtn);

    m_offsetLabel = CCLabelBMFont::create("OFFSET +0", "chatFont.fnt");
    m_offsetLabel->setScale(0.45f);
    m_offsetLabel->setPosition({panelW / 2.f, 20.f});
    m_offsetLabel->setID("mh-offset-label"_spr);
    m_panel->addChild(m_offsetLabel);
    this->refreshOffset();

    auto status = CCLabelBMFont::create(mhr::statusText().c_str(), "chatFont.fnt");
    status->setScale(0.45f);
    status->setOpacity(150);
    status->setPosition({panelW / 2.f, 7.f});
    status->setID("mh-replay-status"_spr);
    m_panel->addChild(status);

    return true;
}

void HackMenu::refreshOffset() {
    if (!m_offsetLabel) return;
    int value = Mod::get()->getSettingValue<int>("replay-offset");
    m_offsetLabel->setString(fmt::format("OFFSET {:+d}", value).c_str());
}

void HackMenu::onOffset(CCObject* sender) {
    int delta = static_cast<CCNode*>(sender)->getTag();
    int value = Mod::get()->getSettingValue<int>("replay-offset") + delta;
    if (value < -10) value = -10;
    if (value > 10) value = 10;

    Mod::get()->setSettingValue<int>("replay-offset", value);
    this->refreshOffset();
}

void HackMenu::switchPage(int delta) {
    int pages = mh::pageCount();
    s_page += delta;
    if (s_page < 0) s_page = pages - 1;
    if (s_page >= pages) s_page = 0;

    this->removeFromParent();
    HackMenu::open();
}

void HackMenu::onPrevPage(CCObject*) {
    this->switchPage(-1);
}

void HackMenu::onNextPage(CCObject*) {
    this->switchPage(1);
}

void HackMenu::makeSmallButton(CCMenu* menu, char const* caption, float x, float y, SEL_MenuHandler sel, char const* id) {
    auto spr = ButtonSprite::create(caption, "bigFont.fnt", "GJ_button_04.png", 0.35f);
    auto btn = CCMenuItemSpriteExtra::create(spr, this, sel);
    btn->setPosition({x, y});
    btn->setID(id);
    menu->addChild(btn);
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
        Notification::create("Cheats anywhere is off: editor only", NotificationIcon::Info)->show();
    }
}

void HackMenu::onClose(CCObject*) {
    this->removeFromParent();
}

} // namespace mh
