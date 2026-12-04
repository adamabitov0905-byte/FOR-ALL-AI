#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace mh {

class HackMenu : public CCLayer {
public:
    static HackMenu* create();
    static void open();

protected:
    bool init();

    void makeSmallButton(CCMenu* menu, char const* caption, float x, float y, SEL_MenuHandler sel, char const* id);
    void switchPage(int delta);

    void onToggle(CCObject* sender);
    void onRecord(CCObject* sender);
    void onPlay(CCObject* sender);
    void onSave(CCObject* sender);
    void onClose(CCObject* sender);
    void onOffset(CCObject* sender);
    void onPrevPage(CCObject* sender);
    void onNextPage(CCObject* sender);
    void refreshOffset();

    CCLayerColor* m_panel = nullptr;
    CCLabelBMFont* m_offsetLabel = nullptr;
};

} // namespace mh
