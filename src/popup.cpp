#include "popup.hpp"

#include <fstream>
#include <sstream>

#include "analysis.hpp"
#include "assets.hpp"
#include "session.hpp"

using namespace geode::prelude;
using namespace magical;

namespace {
    constexpr int kTabCount = 4;
    const char* const kTabNames[kTabCount] = {"Counter", "Macro", "HUD", "Settings"};
    const char* const kTabIcons[kTabCount] = {
        "magical_icon_counter.png", "magical_icon_macro.png", "magical_icon_hud.png", "magical_icon_settings.png"
    };

    constexpr int kScanCount = 2;
    const char* const kScanNames[kScanCount] = {"Classic", "Fast"};

    constexpr int kAnalysisCount = 3;
    const char* const kAnalysisNames[kAnalysisCount] = {"Balanced", "Precise", "Loose"};

    constexpr int kHudCount = 4;
    const char* const kHudKeys[kHudCount] = {"counters", "markers", "hide-other-labels", "legacy-count-fps"};
    const char* const kHudNames[kHudCount] = {
        "Frame counters", "Click markers", "Hide other labels", "Legacy count (60/120 TPS)"
    };

    constexpr const char* kMacroFile = "macro.json";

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
        auto spr = magical::magicalSprite(texture);
        auto size = spr->getContentSize();
        auto text = CCLabelBMFont::create(caption, "bigFont.fnt");
        text->setScale(0.4f);
        text->setPosition({size.width / 2, size.height / 2});
        spr->addChild(text);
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

    auto tabMenu = CCMenu::create();
    tabMenu->setPosition({0.f, 0.f});
    for (int i = 0; i < kTabCount; ++i) {
        auto base = magical::magicalSprite("magical_tab_off.png");
        auto on = magical::magicalSprite("magical_tab_on.png");
        on->setPosition({base->getContentSize().width / 2, base->getContentSize().height / 2});
        on->setVisible(i == 0);
        base->addChild(on, -1);
        const float th = base->getContentSize().height / 2;
        auto icon = magical::magicalSprite(kTabIcons[i]);
        icon->setPosition({20.f, th});
        base->addChild(icon, 1);
        base->addChild(makeLabel(kTabNames[i], 0.5f, {36.f, th}, {0.f, 0.5f}), 1);
        m_tabOn[i] = on;

        auto item = CCMenuItemSpriteExtra::create(base, this, menu_selector(MagicalCounterPopup::onTab));
        item->setTag(i);
        item->setScale(0.8f);
        item->setPosition({90.f + i * 100.f, size.height - 58.f});
        tabMenu->addChild(item);
    }
    m_mainLayer->addChild(tabMenu);

    auto footer = magical::magicalSprite("magical_row.png");
    footer->setAnchorPoint({0.f, 0.5f});
    footer->setPosition({40.f, 20.f});
    m_mainLayer->addChild(footer);

    for (int i = 0; i < kPageCount; ++i) {
        m_pages[i] = CCNode::create();
        m_mainLayer->addChild(m_pages[i]);
    }

    buildCounterPage(size);
    buildMacroPage(size);
    buildHudPage(size);
    buildSettingsPage(size);
    buildEditPage(size);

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
        const float y = top - 112.f - i * 15.f;
        auto row = magical::magicalSprite("magical_row.png");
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

    m_counterStatus = makeLabel("", 0.45f, {52.f, 20.f});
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
        menu_selector(MagicalCounterPopup::onImport), {240.f, top - 120.f}, 0, 0.85f));
    menu->addChild(makeImageButton("magical_btn.png", "Export", this,
        menu_selector(MagicalCounterPopup::onExport), {350.f, top - 120.f}, 0, 0.85f));

    m_recordStatus = makeLabel("", 0.5f, {52.f, 20.f});
    page->addChild(m_recordStatus);
    page->addChild(makeLabel(std::string("File: ") + kMacroFile + " (mod save folder)",
        0.42f, {52.f, top - 210.f}));
}

void MagicalCounterPopup::buildHudPage(CCSize size) {
    auto page = m_pages[2];
    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    page->addChild(menu);
    m_menus[2] = menu;

    const float top = size.height;
    for (int i = 0; i < kHudCount; ++i) {
        const float y = top - 110.f - i * 38.f;

        auto row = magical::magicalSprite("magical_row.png");
        row->setAnchorPoint({0.f, 0.5f});
        row->setPosition({40.f, y});
        page->addChild(row);

        page->addChild(makeLabel(kHudNames[i], 0.6f, {60.f, y}));

        auto off = magical::magicalSprite("magical_toggle_off.png");
        auto on = magical::magicalSprite("magical_toggle_on.png");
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
    auto menu = CCMenu::create();  // every page needs a menu; showTab() toggles it
    menu->setPosition({0.f, 0.f});
    page->addChild(menu);
    m_menus[3] = menu;
    m_settingsLabel = makeLabel("", 0.55f, {40.f, size.height - 120.f}, {0.f, 1.f});
    page->addChild(m_settingsLabel);
}

void MagicalCounterPopup::buildEditPage(CCSize size) {
    m_editPage = CCNode::create();
    m_mainLayer->addChild(m_editPage);
    m_editPage->setVisible(false);

    m_editMenu = CCMenu::create();
    m_editMenu->setPosition({0.f, 0.f});
    m_editMenu->setEnabled(false);
    m_editPage->addChild(m_editMenu);

    const float top = size.height;
    m_editHeader = makeLabel("Edit Clicks", 0.6f, {30.f, top - 95.f});
    m_editPage->addChild(m_editHeader);

    m_editMenu->addChild(makeImageButton("magical_btn.png", "<", this,
        menu_selector(MagicalCounterPopup::onEditPage), {330.f, top - 95.f}, 0, 0.45f));
    m_editMenu->addChild(makeImageButton("magical_btn.png", ">", this,
        menu_selector(MagicalCounterPopup::onEditPage), {380.f, top - 95.f}, 1, 0.45f));
    m_editMenu->addChild(makeImageButton("magical_btn.png", "Back", this,
        menu_selector(MagicalCounterPopup::onEditBack), {440.f, top - 95.f}, 0, 0.5f));

    for (int slot = 0; slot < kEditRows; ++slot) {
        const float y = top - 125.f - slot * 26.f;
        auto row = magical::magicalSprite("magical_row.png");
        row->setAnchorPoint({0.f, 0.5f});
        row->setPosition({25.f, y});
        m_editPage->addChild(row);

        auto label = makeLabel("", 0.5f, {35.f, y});
        m_editPage->addChild(label);
        m_editLabels.push_back(label);

        // tag encodes slot * 4 + action (0 = -1 frame, 1 = +1 frame, 2 = delete)
        m_editMenu->addChild(makeImageButton("magical_btn.png", "-1", this,
            menu_selector(MagicalCounterPopup::onEditRow), {305.f, y}, slot * 4 + 0, 0.42f));
        m_editMenu->addChild(makeImageButton("magical_btn.png", "+1", this,
            menu_selector(MagicalCounterPopup::onEditRow), {355.f, y}, slot * 4 + 1, 0.42f));
        m_editMenu->addChild(makeImageButton("magical_btn.png", "X", this,
            menu_selector(MagicalCounterPopup::onEditRow), {415.f, y}, slot * 4 + 2, 0.42f));
    }
}

void MagicalCounterPopup::showTab(int index) {
    m_editPage->setVisible(false);
    m_editMenu->setEnabled(false);
    for (int i = 0; i < kPageCount; ++i) {
        m_pages[i]->setVisible(i == index);
        if (m_menus[i]) m_menus[i]->setEnabled(i == index);  // hidden pages must not catch taps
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

void MagicalCounterPopup::showEdit() {
    for (int i = 0; i < kPageCount; ++i) {
        m_pages[i]->setVisible(false);
        if (m_menus[i]) m_menus[i]->setEnabled(false);
    }
    m_editPage->setVisible(true);
    m_editMenu->setEnabled(true);
    refreshEdit();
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
        "Recorded clicks: {}   Presses analyzed: {}   Watch: {}",
        session.clicks().size(), m_result.clickFrames.size(),
        session.isWatching() ? "on" : "off"
    ).c_str());
}

void MagicalCounterPopup::refreshRecord() {
    auto& session = CounterSession::get();
    m_recordStatus->setString(fmt::format(
        "Recording: {}   Clicks: {}   TPS: {}",
        session.isRecording() ? "on" : "off", session.clicks().size(), session.tps()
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
        "Change values in the Geode launcher: Installed > Magical Counter.\n\n"
        "GD 2.1 physics (zBot, ReplayBot, TASBot): skipped for now.",
        fps
    ).c_str());
}

void MagicalCounterPopup::refreshEdit() {
    auto& clicks = CounterSession::get().clicks();
    const int pages = std::max(1, (static_cast<int>(clicks.size()) + kEditRows - 1) / kEditRows);
    m_editPageIdx = std::clamp(m_editPageIdx, 0, pages - 1);
    m_editHeader->setString(fmt::format("Edit Clicks   page {}/{}", m_editPageIdx + 1, pages).c_str());

    for (int slot = 0; slot < kEditRows; ++slot) {
        size_t idx = static_cast<size_t>(m_editPageIdx * kEditRows + slot);
        if (idx < clicks.size()) {
            const auto& c = clicks[idx];
            m_editLabels[slot]->setString(fmt::format("#{}   frame {}   {}",
                idx + 1, c.frame, c.pressed ? "press" : "release").c_str());
        } else {
            m_editLabels[slot]->setString("");
        }
    }
}

void MagicalCounterPopup::onTab(CCObject* sender) {
    showTab(static_cast<CCNode*>(sender)->getTag());
}

void MagicalCounterPopup::onAnalyze(CCObject*) {
    auto& session = CounterSession::get();
    m_result = session.analyze(currentScan(), currentAnalysis(), Mod::get()->getSettingValue<bool>("legacy-count-fps"));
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
    auto& session = CounterSession::get();
    if (session.isWatching()) {
        session.stopWatch();
        m_counterStatus->setString("Watch: off");
    } else {
        session.startWatch();
        m_counterStatus->setString("Watch: on. The macro plays from the start of the next attempt.");
    }
}

void MagicalCounterPopup::onEdit(CCObject*) {
    if (CounterSession::get().clicks().empty()) {
        m_counterStatus->setString("No clicks to edit. Record a macro first.");
        return;
    }
    showEdit();
}

void MagicalCounterPopup::onEditRow(CCObject* sender) {
    int tag = static_cast<CCNode*>(sender)->getTag();
    int slot = tag / 4;
    int action = tag % 4;
    size_t idx = static_cast<size_t>(m_editPageIdx * kEditRows + slot);
    auto& session = CounterSession::get();
    if (idx >= session.clicks().size()) return;

    if (action == 0) session.shiftClick(idx, -1);
    else if (action == 1) session.shiftClick(idx, 1);
    else session.removeClick(idx);

    refreshEdit();
}

void MagicalCounterPopup::onEditPage(CCObject* sender) {
    int dir = static_cast<CCNode*>(sender)->getTag() == 0 ? -1 : 1;
    m_editPageIdx += dir;
    refreshEdit();
}

void MagicalCounterPopup::onEditBack(CCObject*) {
    showTab(0);
}

void MagicalCounterPopup::onRecord(CCObject*) {
    auto& session = CounterSession::get();
    if (session.isRecording()) {
        session.stopRecording();
    } else {
        session.startRecording(Mod::get()->getSettingValue<int64_t>("fps"));
    }
    refreshRecord();
}

void MagicalCounterPopup::onExport(CCObject*) {
    auto& session = CounterSession::get();
    auto path = Mod::get()->getSaveDir() / kMacroFile;
    std::ofstream file(path.string());
    if (!file) {
        m_recordStatus->setString("Export failed: cannot write the macro file.");
        return;
    }
    file << serializeClicks(session.clicks(), session.tps());
    m_recordStatus->setString(fmt::format("Exported {} clicks to {}", session.clicks().size(), kMacroFile).c_str());
}

void MagicalCounterPopup::onImport(CCObject*) {
    auto path = Mod::get()->getSaveDir() / kMacroFile;
    std::ifstream file(path.string());
    if (!file) {
        m_recordStatus->setString("Import failed: no macro.json in the mod save folder.");
        return;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();

    std::vector<ClickRecord> clicks;
    int64_t tps = 240;
    if (!parseClicks(buffer.str(), clicks, tps)) {
        m_recordStatus->setString("Import failed: file is not a Magical Counter macro.");
        return;
    }
    CounterSession::get().setMacro(std::move(clicks), tps);
    m_recordStatus->setString(fmt::format("Imported {} clicks", CounterSession::get().clicks().size()).c_str());
}

void MagicalCounterPopup::onToggleSetting(CCObject* sender) {
    int idx = static_cast<CCNode*>(sender)->getTag();
    if (idx < 0 || idx >= kHudCount) return;
    bool current = Mod::get()->getSettingValue<bool>(kHudKeys[idx]);
    Mod::get()->setSettingValue<bool>(kHudKeys[idx], !current);
    refreshHud();
}
