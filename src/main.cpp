#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include "analysis.hpp"
#include "assets.hpp"
#include "popup.hpp"
#include "session.hpp"

using namespace geode::prelude;
using namespace magical;

namespace settings {
    inline int64_t recordingTPS() {
        return clampRecordingTPS(Mod::get()->getSettingValue<int64_t>("fps"));
    }
    inline bool legacyCountFps()  { return Mod::get()->getSettingValue<bool>("legacy-count-fps"); }
    inline bool markers()         { return Mod::get()->getSettingValue<bool>("markers"); }
    inline bool counters()        { return Mod::get()->getSettingValue<bool>("counters"); }
}

// Dots drawn at each recorded click position (only while recording).
static CCDrawNode* g_markers = nullptr;

class $modify(MagicalCounterPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* counterLabel = nullptr;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        g_markers = nullptr;
        if (settings::markers() && m_objectLayer) {
            auto node = CCDrawNode::create();
            m_objectLayer->addChild(node, 1000);
            g_markers = node;
        }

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

        if (session.isWatching() && m_player1) {
            for (auto const& c : session.advanceWatch()) {
                if (c.pressed) {
                    m_player1->pushButton(PlayerButton::Jump);
                } else {
                    m_player1->releaseButton(PlayerButton::Jump);
                }
            }
        }

        if (m_fields->counterLabel) {
            if (session.isWatching()) {
                m_fields->counterLabel->setString(fmt::format("Watch frame: {}", session.watchFrame()).c_str());
            } else {
                if (session.isRecording()) {
                    m_fields->counterLabel->setString(fmt::format("REC  Clicks: {}", session.clicks().size()).c_str());
                } else {
                    auto res = session.analyze(ScanMode::Classic, AnalysisMode::Balanced, settings::legacyCountFps());
                    m_fields->counterLabel->setString(fmt::format("Clicks: {}", res.clickFrames.size()).c_str());
                }
            }
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (g_markers) g_markers->clear();
        auto& session = CounterSession::get();
        if (session.isRecording()) {
            session.startRecording(settings::recordingTPS());
        }
        session.restartWatch();
    }
};

// Record presses and releases, with the player position for markers.
class $modify(MagicalCounterPlayerObject, PlayerObject) {
    bool pushButton(PlayerButton button) {
        auto result = PlayerObject::pushButton(button);
        auto& session = CounterSession::get();
        if (session.isRecording()) {
            float x = this->getPositionX();
            float y = this->getPositionY();
            session.recordClick(true, x, y);
            if (g_markers) g_markers->drawDot({x, y}, 4.f, cocos2d::ccColor4F{1.f, 0.8f, 0.2f, 1.f});
        }
        return result;
    }

    bool releaseButton(PlayerButton button) {
        auto result = PlayerObject::releaseButton(button);
        auto& session = CounterSession::get();
        if (session.isRecording()) {
            session.recordClick(false, this->getPositionX(), this->getPositionY());
        }
        return result;
    }
};

namespace {
    void addOpenButton(CCNode* parent, CCObject* target, SEL_MenuHandler handler, CCPoint pos) {
        auto item = CCMenuItemSpriteExtra::create(magical::magicalSprite("magical_open.png"), target, handler);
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
