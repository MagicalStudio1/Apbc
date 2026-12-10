#pragma once

#include <Geode/Geode.hpp>

// Popup opened from the menu or pause screen. Layout follows the GDH-style
// panel: a tab column on the left and content on the right.
class MagicalCounterPopup : public geode::Popup {
public:
    static MagicalCounterPopup* create();
    bool init();
    void onTab(cocos2d::CCObject* sender);

private:
    void showTab(int index);

    cocos2d::CCLabelBMFont* m_content = nullptr;
    int m_tab = 0;
};
