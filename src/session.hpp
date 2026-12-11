// Recording and watch state for Magical Counter. No Geode/GD dependency.
#pragma once

#include "analysis.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace magical {

class CounterSession {
public:
    static CounterSession& get() {
        static CounterSession s;
        return s;
    }

    // Recording
    void startRecording(int64_t tps = 240) {
        m_recording = true;
        m_clicks.clear();
        m_frame = 0;
        m_tps = tps;
    }
    void stopRecording() { m_recording = false; }
    bool isRecording() const { return m_recording; }

    void tick() {
        if (m_recording) m_frame++;
    }

    void recordClick(bool pressed, float x = 0.f, float y = 0.f) {
        if (!m_recording) return;
        m_clicks.push_back({m_frame, pressed, x, y});
    }

    // Macro data (Edit Clicks, Import/Export)
    std::vector<ClickRecord>& clicks() { return m_clicks; }
    int64_t tps() const { return m_tps; }
    bool removeClick(size_t idx) { return removeClickAt(m_clicks, idx); }
    bool shiftClick(size_t idx, int64_t delta) { return shiftClickAt(m_clicks, idx, delta); }

    void setMacro(std::vector<ClickRecord> clicks, int64_t tps) {
        m_clicks = std::move(clicks);
        m_tps = tps;
        m_recording = false;
    }

    AnalysisResult analyze(ScanMode s, AnalysisMode a, bool legacy) const {
        if (legacy) {
            return analyzeClicks(toVirtualTicks(m_clicks, m_tps), s, a);
        }
        return analyzeClicks(m_clicks, s, a);
    }

    // Watch: replays the macro from the start of the next level attempt.
    void startWatch() {
        m_watchList = m_clicks;
        std::stable_sort(m_watchList.begin(), m_watchList.end(),
            [](const ClickRecord& a, const ClickRecord& b) { return a.frame < b.frame; });
        m_watchIdx = 0;
        m_watchFrame = 0;
        m_watching = true;
        m_recording = false;
    }
    void stopWatch() { m_watching = false; }
    void restartWatch() { if (m_watching) startWatch(); }
    bool isWatching() const { return m_watching; }
    int64_t watchFrame() const { return m_watchFrame; }
    bool watchFinished() const { return m_watchIdx >= m_watchList.size(); }

    // Returns the press/release events due at the current watch frame, then advances.
    std::vector<ClickRecord> advanceWatch() {
        std::vector<ClickRecord> due;
        while (m_watchIdx < m_watchList.size() && m_watchList[m_watchIdx].frame <= m_watchFrame) {
            if (m_watchList[m_watchIdx].frame == m_watchFrame) due.push_back(m_watchList[m_watchIdx]);
            m_watchIdx++;
        }
        m_watchFrame++;
        return due;
    }

private:
    bool m_recording = false;
    int64_t m_frame = 0;
    int64_t m_tps = 240;
    std::vector<ClickRecord> m_clicks;

    bool m_watching = false;
    int64_t m_watchFrame = 0;
    size_t m_watchIdx = 0;
    std::vector<ClickRecord> m_watchList;
};

} // namespace magical
