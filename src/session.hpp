// Recording session state for Magical Counter. No Geode/GD dependency.
#pragma once

#include "analysis.hpp"

#include <cstdint>
#include <vector>

namespace magical {

class CounterSession {
public:
    static CounterSession& get() {
        static CounterSession s;
        return s;
    }

    void startRecording() {
        m_recording = true;
        m_clicks.clear();
        m_frame = 0;
    }

    void stopRecording() { m_recording = false; }
    bool isRecording() const { return m_recording; }

    void tick() {
        if (m_recording) m_frame++;
    }

    void recordClick(bool pressed) {
        if (!m_recording) return;
        m_clicks.push_back({m_frame, pressed});
    }

    bool removeClick(size_t idx) { return removeClickAt(m_clicks, idx); }

    std::vector<ClickRecord>& clicks() { return m_clicks; }

    AnalysisResult analyze(ScanMode s, AnalysisMode a) const {
        return analyzeClicks(m_clicks, s, a);
    }

private:
    bool m_recording = false;
    int64_t m_frame = 0;
    std::vector<ClickRecord> m_clicks;
};

} // namespace magical
