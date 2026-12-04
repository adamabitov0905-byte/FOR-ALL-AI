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

    void onToggle(CCObject* sender);
    void onRecord(CCObject* sender);
    void onPlay(CCObject* sender);
    void onSave(CCObject* sender);
    void onClose(CCObject* sender);

    CCLayerColor* m_panel = nullptr;
};

} // namespace mh
