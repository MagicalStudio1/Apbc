#include "popup.hpp"

#include "analysis.hpp"
#include "session.hpp"

using namespace geode::prelude;
using namespace magical;

namespace {
    constexpr int kTabCount = 4;
    const char* const kTabNames[kTabCount] = {"Counter", "Macro", "HUD", "Settings"};

    constexpr int kScanCount = 2;
    const char* const kScanNames[kScanCount] = {"Classic", "Fast"};

    constexpr int kAnalysisCount = 3;
    const char* const kAnalysisNames[kAnalysisCount] = {"Balanced", "Precise", "Loose"};

    constexpr int kHudCount = 3;
    const char* const kHudKeys[kHudCount] = {"counters", "markers", "hide-other-labels"};
    const char* const kHudNames[kHudCount] = {"Frame counters", "Click markers", "Hide other labels"};

    CCLabelBMFont* makeLabel(const std::string& text, float scale, CCPoint pos, CCPoint anchor = {0.f, 0.5f}) {
        auto label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
        label->setScale(scale);
        label->setAnchorPoint(anchor);
        label->setPosition(pos);
        return label;
    }

    CCMenuItemSpriteExtra* makeButton(
        const char* caption, CCObject* target, SEL_MenuHandler handler,
        CCPoint pos, int tag = 0, float scale = 0.75f
    ) {
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create(caption), target, handler);
        item->setPosition(pos);
        item->setTag(tag);
        item->setScale(scale);
        return item;
    }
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
    if (!Popup::init(480.f, 300.f)) return false;
    this->setTitle("Magical Counter");

    auto size = m_mainLayer->getContentSize();

    // Tab column across the top.
    auto tabMenu = CCMenu::create();
    tabMenu->setPosition({0.f, 0.f});
    for (int i = 0; i < kTabCount; ++i) {
        tabMenu->addChild(makeButton(
            kTabNames[i], this, menu_selector(MagicalCounterPopup::onTab),
            {98.f + i * 95.f, size.height - 60.f}, i, 0.7f
        ));
    }
    m_mainLayer->addChild(tabMenu);

    for (int i = 0; i < kPageCount; ++i) {
        m_pages[i] = CCNode::create();
        m_mainLayer->addChild(m_pages[i]);
    }

    buildCounterPage(size);
    buildMacroPage(size);
    buildHudPage(size);
    buildSettingsPage(size);

    showTab(0);
    return true;
}

void MagicalCounterPopup::buildCounterPage(CCSize size) {
    auto page = m_pages[0];
    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    page->addChild(menu);

    const float top = size.height;

    page->addChild(makeLabel("Counts", 0.6f, {30.f, top - 95.f}));
    for (size_t i = 0; i < makeBuckets().size(); ++i) {
        const auto bucket = makeBuckets()[i];
        const float y = top - 115.f - i * 17.f;
        page->addChild(makeLabel(bucket.label, 0.5f, {30.f, y}));
        auto value = makeLabel("0", 0.5f, {140.f, y});
        page->addChild(value);
        m_bucketValues.push_back(value);
    }

    menu->addChild(makeButton("Analyze", this, menu_selector(MagicalCounterPopup::onAnalyze), {345.f, top - 100.f}, 0, 0.85f));
    menu->addChild(makeButton("Watch", this, menu_selector(MagicalCounterPopup::onWatch), {250.f, top - 150.f}));
    menu->addChild(makeButton("Edit", this, menu_selector(MagicalCounterPopup::onEdit), {345.f, top - 150.f}));
    menu->addChild(makeButton("Counts", this, menu_selector(MagicalCounterPopup::onAnalyze), {440.f, top - 150.f}));

    page->addChild(makeLabel("Scan", 0.6f, {230.f, top - 200.f}));
    menu->addChild(makeButton("<", this, menu_selector(MagicalCounterPopup::onScanArrow), {315.f, top - 200.f}, 0, 0.6f));
    m_scanLabel = makeLabel(kScanNames[0], 0.6f, {370.f, top - 200.f}, {0.5f, 0.5f});
    page->addChild(m_scanLabel);
    menu->addChild(makeButton(">", this, menu_selector(MagicalCounterPopup::onScanArrow), {425.f, top - 200.f}, 1, 0.6f));

    page->addChild(makeLabel("Analysis", 0.6f, {230.f, top - 230.f}));
    menu->addChild(makeButton("<", this, menu_selector(MagicalCounterPopup::onAnalysisArrow), {315.f, top - 230.f}, 0, 0.6f));
    m_analysisLabel = makeLabel(kAnalysisNames[0], 0.6f, {370.f, top - 230.f}, {0.5f, 0.5f});
    page->addChild(m_analysisLabel);
    menu->addChild(makeButton(">", this, menu_selector(MagicalCounterPopup::onAnalysisArrow), {425.f, top - 230.f}, 1, 0.6f));

    m_counterStatus = makeLabel("", 0.5f, {230.f, 40.f});
    page->addChild(m_counterStatus);
}

void MagicalCounterPopup::buildMacroPage(CCSize size) {
    auto page = m_pages[1];
    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    page->addChild(menu);

    const float top = size.height;
    menu->addChild(makeButton("Record", this, menu_selector(MagicalCounterPopup::onRecord), {130.f, top - 120.f}, 0, 0.8f));
    menu->addChild(makeButton("Import", this, menu_selector(MagicalCounterPopup::onImportExport), {240.f, top - 120.f}, 0, 0.8f));
    menu->addChild(makeButton("Export", this, menu_selector(MagicalCounterPopup::onImportExport), {350.f, top - 120.f}, 1, 0.8f));

    m_recordStatus = makeLabel("", 0.6f, {40.f, top - 180.f});
    page->addChild(m_recordStatus);
}

void MagicalCounterPopup::buildHudPage(CCSize size) {
    auto page = m_pages[2];
    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    page->addChild(menu);

    const float top = size.height;
    for (int i = 0; i < kHudCount; ++i) {
        const float y = top - 120.f - i * 40.f;
        page->addChild(makeLabel(kHudNames[i], 0.6f, {60.f, y}));
        auto value = makeLabel("", 0.6f, {330.f, y});
        page->addChild(value);
        m_hudValues.push_back(value);
        menu->addChild(makeButton("Toggle", this, menu_selector(MagicalCounterPopup::onToggleSetting), {420.f, y}, i, 0.7f));
    }
}

void MagicalCounterPopup::buildSettingsPage(CCSize size) {
    auto page = m_pages[3];
    m_settingsLabel = makeLabel("", 0.55f, {40.f, size.height - 120.f}, {0.f, 1.f});
    page->addChild(m_settingsLabel);
}

void MagicalCounterPopup::showTab(int index) {
    for (int i = 0; i < kPageCount; ++i) {
        m_pages[i]->setVisible(i == index);
    }
    switch (index) {
        case 0: refreshCounts(); break;
        case 1: refreshRecord(); break;
        case 2: refreshHud(); break;
        case 3: refreshSettings(); break;
    }
}

ScanMode MagicalCounterPopup::currentScan() const {
    return m_scanIdx == 1 ? ScanMode::Fast : ScanMode::Classic;
}

AnalysisMode MagicalCounterPopup::currentAnalysis() const {
    switch (m_analysisIdx) {
        case 1: return AnalysisMode::Precise;
        case 2: return AnalysisMode::Loose;
        default: return AnalysisMode::Balanced;
    }
}

void MagicalCounterPopup::refreshCounts() {
    auto& session = CounterSession::get();
    auto buckets = makeBuckets();
    for (size_t i = 0; i < m_bucketValues.size() && i < buckets.size(); ++i) {
        auto it = m_result.countsPerBucket.find(buckets[i].label);
        int n = it == m_result.countsPerBucket.end() ? 0 : it->second;
        m_bucketValues[i]->setString(std::to_string(n).c_str());
    }
    m_counterStatus->setString(fmt::format(
        "Recorded clicks: {}   Presses analyzed: {}",
        session.clicks().size(), m_result.clickFrames.size()
    ).c_str());
}

void MagicalCounterPopup::refreshRecord() {
    auto& session = CounterSession::get();
    m_recordStatus->setString(fmt::format(
        "Recording: {}   Clicks: {}",
        session.isRecording() ? "on" : "off", session.clicks().size()
    ).c_str());
}

void MagicalCounterPopup::refreshHud() {
    for (int i = 0; i < kHudCount && i < static_cast<int>(m_hudValues.size()); ++i) {
        bool on = Mod::get()->getSettingValue<bool>(kHudKeys[i]);
        m_hudValues[i]->setString(on ? "ON" : "OFF");
    }
}

void MagicalCounterPopup::refreshSettings() {
    auto fps = Mod::get()->getSettingValue<int64_t>("fps");
    m_settingsLabel->setString(fmt::format(
        "Recording TPS: {}\n"
        "(Change values in the Geode launcher: Installed > Magical Counter)\n\n"
        "Legacy count at 60/120 TPS: not implemented yet\n"
        "GD 2.1 physics: not implemented yet\n"
        "Markers: not implemented yet",
        fps
    ).c_str());
}

void MagicalCounterPopup::onTab(CCObject* sender) {
    showTab(static_cast<CCNode*>(sender)->getTag());
}

void MagicalCounterPopup::onAnalyze(CCObject*) {
    m_result = CounterSession::get().analyze(currentScan(), currentAnalysis());
    refreshCounts();
}

void MagicalCounterPopup::onScanArrow(CCObject* sender) {
    int dir = static_cast<CCNode*>(sender)->getTag() == 0 ? -1 : 1;
    m_scanIdx = (m_scanIdx + kScanCount + dir) % kScanCount;
    m_scanLabel->setString(kScanNames[m_scanIdx]);
}

void MagicalCounterPopup::onAnalysisArrow(CCObject* sender) {
    int dir = static_cast<CCNode*>(sender)->getTag() == 0 ? -1 : 1;
    m_analysisIdx = (m_analysisIdx + kAnalysisCount + dir) % kAnalysisCount;
    m_analysisLabel->setString(kAnalysisNames[m_analysisIdx]);
}

void MagicalCounterPopup::onWatch(CCObject*) {
    m_counterStatus->setString("Watch: not implemented yet");
}

void MagicalCounterPopup::onEdit(CCObject*) {
    m_counterStatus->setString("Edit Clicks: not implemented yet");
}

void MagicalCounterPopup::onRecord(CCObject*) {
    auto& session = CounterSession::get();
    if (session.isRecording()) {
        session.stopRecording();
    } else {
        session.startRecording();
    }
    refreshRecord();
}

void MagicalCounterPopup::onImportExport(CCObject*) {
    m_recordStatus->setString("Import / Export: not implemented yet");
}

void MagicalCounterPopup::onToggleSetting(CCObject* sender) {
    int idx = static_cast<CCNode*>(sender)->getTag();
    if (idx < 0 || idx >= kHudCount) return;
    bool current = Mod::get()->getSettingValue<bool>(kHudKeys[idx]);
    Mod::get()->setSettingValue<bool>(kHudKeys[idx], !current);
    refreshHud();
}
