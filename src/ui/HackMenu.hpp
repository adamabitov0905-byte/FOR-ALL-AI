#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace mh {

// Floating cheat menu: a scrollable list of toggles, opened from the
// pause menu button, the main menu button or a keybind.
class HackMenu : public CCLayer {
public:
    static HackMenu* create();
    static void open();

protected:
    bool init();
    void rebuild();

    void onToggle(CCObject* sender);
    void onClose(CCObject* sender);

    CCLayerColor* m_panel = nullptr;
};

} // namespace mh
