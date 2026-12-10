#include "popup.hpp"

#include "analysis.hpp"
#include "session.hpp"

using namespace geode::prelude;
using namespace magical;

namespace {
    constexpr int kTabCount = 5;
    const char* const kTabNames[kTabCount] = {"Counter", "Analyze", "Counts", "Edit", "Settings"};
}

MagicalCounterPopup* MagicalCounterPopup::create() {
    auto ret = new MagicalCounterPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool MagicalCounterPopup::init() {
    if (!Popup::init(420.f, 280.f)) return false;
    this->setTitle("Magical Counter");

    auto size = m_mainLayer->getContentSize();

    auto menu = CCMenu::create();
    menu->setPosition({70.f, size.height - 70.f});
    for (int i = 0; i < kTabCount; ++i) {
        auto item = CCMenuItemSpriteExtra::create(
            ButtonSprite::create(kTabNames[i]), this, menu_selector(MagicalCounterPopup::onTab)
        );
        item->setTag(i);
        item->setPosition({0.f, -i * 36.f});
        menu->addChild(item);
    }
    m_mainLayer->addChild(menu);

    m_content = CCLabelBMFont::create("", "chatFont.fnt");
    m_content->setAnchorPoint({0.f, 1.f});
    m_content->setPosition({150.f, size.height - 60.f});
    m_content->setScale(0.8f);
    m_mainLayer->addChild(m_content);

    showTab(0);
    return true;
}

void MagicalCounterPopup::onTab(CCObject* sender) {
    showTab(static_cast<CCNode*>(sender)->getTag());
}

void MagicalCounterPopup::showTab(int index) {
    m_tab = index;
    auto& session = CounterSession::get();
    std::string text;

    switch (index) {
        case 0:
            text = fmt::format(
                "Recording: {}\nRecorded clicks: {}",
                session.isRecording() ? "on" : "off",
                session.clicks().size()
            );
            break;
        case 1: {
            auto res = session.analyze(ScanMode::Classic, AnalysisMode::Balanced);
            text = fmt::format("Presses analyzed: {}", res.clickFrames.size());
            break;
        }
        case 2: {
            auto res = session.analyze(ScanMode::Classic, AnalysisMode::Balanced);
            for (auto const& line : formatCounts(res)) {
                text += line + "\n";
            }
            break;
        }
        case 3:
            text = fmt::format(
                "Clicks recorded: {}\nEdit Clicks will be added in the next version.",
                session.clicks().size()
            );
            break;
        default:
            text = "Settings are in the Geode launcher:\nInstalled > Magical Counter.";
            break;
    }

    m_content->setString(text.c_str());
}
