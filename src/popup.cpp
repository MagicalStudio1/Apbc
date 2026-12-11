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

    // Button drawn from a sprite; the caption is a child of the sprite so the
    // menu item gets the sprite's size and stays clickable.
    CCMenuItemSpriteExtra* makeImageButton(
        const char* texture, const char* caption, CCObject* target,
        SEL_MenuHandler handler, CCPoint pos, int tag = 0, float scale = 1.f
    ) {
        auto spr = CCSprite::create(texture);
        auto size = spr->getContentSize();
        spr->addChild(makeLabel(caption, 0.6f, {size.width / 2, size.height / 2}, {0.5f, 0.5f}));
        auto item = CCMenuItemSpriteExtra::create(spr, target, handler);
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
    if (!Popup::init(480.f, 300.f, "magical_panel.png", CCRect{20.f, 20.f, 56.f, 56.f})) return false;
    this->setTitle("Magical Counter");

    auto size = m_mainLayer->getContentSize();

    // Tab row across the top. Each tab has an "on" overlay shown when active.
    auto tabMenu = CCMenu::create();
    tabMenu->setPosition({0.f, 0.f});
    for (int i = 0; i < kTabCount; ++i) {
        auto base = CCSprite::create("magical_tab_off.png");
        auto on = CCSprite::create("magical_tab_on.png");
        on->setPosition({base->getContentSize().width / 2, base->getContentSize().height / 2});
        on->setVisible(i == 0);
        base->addChild(on, -1);
        base->addChild(makeLabel(kTabNames[i], 0.55f,
            {base->getContentSize().width / 2, base->getContentSize().height / 2}, {0.5f, 0.5f}), 1);
        m_tabOn[i] = on;

        auto item = CCMenuItemSpriteExtra::create(base, this, menu_selector(MagicalCounterPopup::onTab));
        item->setTag(i);
        item->setScale(0.8f);
        item->setPosition({90.f + i * 100.f, size.height - 58.f});
        tabMenu->addChild(item);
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
    m_menus[0] = menu;

    const float top = size.height;

    page->addChild(makeLabel("Counts", 0.6f, {30.f, top - 95.f}));
    auto buckets = makeBuckets();
    for (size_t i = 0; i < buckets.size(); ++i) {
        const float y = top - 115.f - i * 17.f;
        auto row = CCSprite::create("magical_row.png");
        row->setScaleX(0.5f);
        row->setAnchorPoint({0.f, 0.5f});
        row->setPosition({25.f, y});
        row->setOpacity(160);
        page->addChild(row);
        page->addChild(makeLabel(buckets[i].label, 0.5f, {30.f, y}));
        auto value = makeLabel("0", 0.5f, {140.f, y});
        page->addChild(value);
        m_bucketValues.push_back(value);
    }

    menu->addChild(makeImageButton("magical_btn.png", "Analyze", this,
        menu_selector(MagicalCounterPopup::onAnalyze), {345.f, top - 100.f}, 0, 0.85f));
    menu->addChild(makeImageButton("magical_btn.png", "Watch", this,
        menu_selector(MagicalCounterPopup::onWatch), {250.f, top - 150.f}, 0, 0.65f));
    menu->addChild(makeImageButton("magical_btn.png", "Edit", this,
        menu_selector(MagicalCounterPopup::onEdit), {345.f, top - 150.f}, 0, 0.65f));
    menu->addChild(makeImageButton("magical_btn.png", "Counts", this,
        menu_selector(MagicalCounterPopup::onAnalyze), {440.f, top - 150.f}, 0, 0.65f));

    page->addChild(makeLabel("Scan", 0.6f, {230.f, top - 200.f}));
    menu->addChild(makeImageButton("magical_btn.png", "<", this,
        menu_selector(MagicalCounterPopup::onScanArrow), {315.f, top - 200.f}, 0, 0.45f));
    m_scanLabel = makeLabel(kScanNames[0], 0.6f, {370.f, top - 200.f}, {0.5f, 0.5f});
    page->addChild(m_scanLabel);
    menu->addChild(makeImageButton("magical_btn.png", ">", this,
        menu_selector(MagicalCounterPopup::onScanArrow), {425.f, top - 200.f}, 1, 0.45f));

    page->addChild(makeLabel("Analysis", 0.6f, {230.f, top - 230.f}));
    menu->addChild(makeImageButton("magical_btn.png", "<", this,
        menu_selector(MagicalCounterPopup::onAnalysisArrow), {315.f, top - 230.f}, 0, 0.45f));
    m_analysisLabel = makeLabel(kAnalysisNames[0], 0.6f, {370.f, top - 230.f}, {0.5f, 0.5f});
    page->addChild(m_analysisLabel);
    menu->addChild(makeImageButton("magical_btn.png", ">", this,
        menu_selector(MagicalCounterPopup::onAnalysisArrow), {425.f, top - 230.f}, 1, 0.45f));

    m_counterStatus = makeLabel("", 0.5f, {230.f, 40.f});
    page->addChild(m_counterStatus);
}

void MagicalCounterPopup::buildMacroPage(CCSize size) {
    auto page = m_pages[1];
    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    page->addChild(menu);
    m_menus[1] = menu;

    const float top = size.height;
    menu->addChild(makeImageButton("magical_btn.png", "Record", this,
        menu_selector(MagicalCounterPopup::onRecord), {130.f, top - 120.f}, 0, 0.85f));
    menu->addChild(makeImageButton("magical_btn.png", "Import", this,
        menu_selector(MagicalCounterPopup::onImportExport), {240.f, top - 120.f}, 0, 0.85f));
    menu->addChild(makeImageButton("magical_btn.png", "Export", this,
        menu_selector(MagicalCounterPopup::onImportExport), {350.f, top - 120.f}, 1, 0.85f));

    m_recordStatus = makeLabel("", 0.6f, {40.f, top - 180.f});
    page->addChild(m_recordStatus);
}

void MagicalCounterPopup::buildHudPage(CCSize size) {
    auto page = m_pages[2];
    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    page->addChild(menu);
    m_menus[2] = menu;

    const float top = size.height;
    for (int i = 0; i < kHudCount; ++i) {
        const float y = top - 120.f - i * 40.f;

        auto row = CCSprite::create("magical_row.png");
        row->setAnchorPoint({0.f, 0.5f});
        row->setPosition({40.f, y});
        page->addChild(row);

        page->addChild(makeLabel(kHudNames[i], 0.6f, {60.f, y}));

        // Toggle: off image as the button, on image overlaid when enabled.
        auto off = CCSprite::create("magical_toggle_off.png");
        auto on = CCSprite::create("magical_toggle_on.png");
        on->setPosition({off->getContentSize().width / 2, off->getContentSize().height / 2});
        off->addChild(on);
        m_hudOn[i] = on;

        auto item = CCMenuItemSpriteExtra::create(off, this, menu_selector(MagicalCounterPopup::onToggleSetting));
        item->setTag(i);
        item->setPosition({420.f, y});
        menu->addChild(item);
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
        m_menus[i]->setEnabled(i == index);  // hidden pages must not catch taps
    }
    for (int i = 0; i < kTabCount; ++i) {
        m_tabOn[i]->setVisible(i == index);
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
    for (int i = 0; i < kHudCount; ++i) {
        bool on = Mod::get()->getSettingValue<bool>(kHudKeys[i]);
        m_hudOn[i]->setVisible(on);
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
