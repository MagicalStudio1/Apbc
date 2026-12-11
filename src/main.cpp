#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include "analysis.hpp"
#include "popup.hpp"
#include "session.hpp"

using namespace geode::prelude;
using namespace magical;

// ---------------------------------------------------------------------------
// Settings helpers
// ---------------------------------------------------------------------------

namespace settings {
    inline int64_t recordingTPS() {
        return clampRecordingTPS(Mod::get()->getSettingValue<int64_t>("fps"));
    }
    inline bool legacyCountFps()  { return Mod::get()->getSettingValue<bool>("legacy-count-fps"); }
    inline bool gd21Physics()     { return Mod::get()->getSettingValue<bool>("gd21-physics"); }
    inline bool markers()         { return Mod::get()->getSettingValue<bool>("markers"); }
    inline bool counters()        { return Mod::get()->getSettingValue<bool>("counters"); }
    inline bool hideOtherLabels() { return Mod::get()->getSettingValue<bool>("hide-other-labels"); }
}

// ---------------------------------------------------------------------------
// Hook into PlayLayer to drive recording + on-screen counters
// ---------------------------------------------------------------------------

class $modify(MagicalCounterPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* counterLabel = nullptr;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        if (settings::counters()) {
            auto label = CCLabelBMFont::create("0", "bigFont.fnt");
            label->setPosition({CCDirector::sharedDirector()->getWinSize().width / 2, 30.f});
            label->setZOrder(1000);
            this->addChild(label);
            m_fields->counterLabel = label;
        }
        return true;
    }

    void update(float dt) {
        PlayLayer::update(dt);

        auto& session = CounterSession::get();
        session.tick();

        if (m_fields->counterLabel) {
            auto res = session.analyze(ScanMode::Classic, AnalysisMode::Balanced);
            m_fields->counterLabel->setString(
                fmt::format("Clicks: {}", res.clickFrames.size()).c_str()
            );
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (CounterSession::get().isRecording()) {
            CounterSession::get().startRecording();
        }
    }
};

// Record presses and releases where the player object handles input.
// PlayerButton / pushButton / releaseButton follow the Geode bindings for
// the GD version this SDK targets.
class $modify(MagicalCounterPlayerObject, PlayerObject) {
    bool pushButton(PlayerButton button) {
        auto result = PlayerObject::pushButton(button);
        CounterSession::get().recordClick(true);
        return result;
    }

    bool releaseButton(PlayerButton button) {
        auto result = PlayerObject::releaseButton(button);
        CounterSession::get().recordClick(false);
        return result;
    }
};

// ---------------------------------------------------------------------------
// Entry buttons: open the Magical Counter popup from the menu and pause screens
// ---------------------------------------------------------------------------

namespace {
    void addOpenButton(CCNode* parent, CCObject* target, SEL_MenuHandler handler, CCPoint pos) {
        auto item = CCMenuItemSpriteExtra::create(CCSprite::create("magical_open.png"), target, handler);
        item->setScale(0.9f);
        auto menu = CCMenu::create();
        menu->addChild(item);
        menu->setPosition(pos);
        parent->addChild(menu, 1000);
    }
}

class $modify(MagicalCounterMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        addOpenButton(this, this, menu_selector(MagicalCounterMenuLayer::onOpenCounter), {60.f, 40.f});
        return true;
    }

    void onOpenCounter(CCObject*) {
        MagicalCounterPopup::create()->show();
    }
};

class $modify(MagicalCounterPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto size = CCDirector::sharedDirector()->getWinSize();
        addOpenButton(this, this, menu_selector(MagicalCounterPauseLayer::onOpenCounter), {size.width - 60.f, 40.f});
    }

    void onOpenCounter(CCObject*) {
        MagicalCounterPopup::create()->show();
    }
};
