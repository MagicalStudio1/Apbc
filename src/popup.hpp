#pragma once

#include <Geode/Geode.hpp>

#include <vector>

#include "analysis.hpp"

using namespace cocos2d;

// Magical Counter panel: tabs Counter / Macro / HUD / Settings, drawn with the
// sprites in resources/magical_*.png.
class MagicalCounterPopup : public geode::Popup {
public:
    static MagicalCounterPopup* create();
    bool init();

private:
    static constexpr int kPageCount = 4;

    void buildCounterPage(CCSize size);
    void buildMacroPage(CCSize size);
    void buildHudPage(CCSize size);
    void buildSettingsPage(CCSize size);

    void showTab(int index);
    void refreshCounts();
    void refreshRecord();
    void refreshHud();
    void refreshSettings();

    void onTab(CCObject*);
    void onAnalyze(CCObject*);
    void onScanArrow(CCObject*);
    void onAnalysisArrow(CCObject*);
    void onWatch(CCObject*);
    void onEdit(CCObject*);
    void onRecord(CCObject*);
    void onImportExport(CCObject*);
    void onToggleSetting(CCObject*);

    magical::ScanMode currentScan() const;
    magical::AnalysisMode currentAnalysis() const;

    CCNode* m_pages[kPageCount] = {};
    CCMenu* m_menus[kPageCount] = {};
    CCSprite* m_tabOn[4] = {};
    CCSprite* m_hudOn[3] = {};

    int m_scanIdx = 0;
    int m_analysisIdx = 0;
    magical::AnalysisResult m_result;

    std::vector<CCLabelBMFont*> m_bucketValues;
    CCLabelBMFont* m_scanLabel = nullptr;
    CCLabelBMFont* m_analysisLabel = nullptr;
    CCLabelBMFont* m_counterStatus = nullptr;
    CCLabelBMFont* m_recordStatus = nullptr;
    CCLabelBMFont* m_settingsLabel = nullptr;
};
