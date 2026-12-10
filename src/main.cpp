#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <climits>
#include <map>
#include <string>
#include <vector>

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Settings helpers
// ---------------------------------------------------------------------------

namespace settings {
    inline int64_t recordingTPS() {
        return std::clamp<int64_t>(Mod::get()->getSettingValue<int64_t>("fps"), 10, 100000);
    }
    inline bool legacyCountFps() { return Mod::get()->getSettingValue<bool>("legacy-count-fps"); }
    inline bool gd21Physics()    { return Mod::get()->getSettingValue<bool>("gd21-physics"); }
    inline bool markers()        { return Mod::get()->getSettingValue<bool>("markers"); }
    inline bool counters()       { return Mod::get()->getSettingValue<bool>("counters"); }
    inline bool hideOtherLabels(){ return Mod::get()->getSettingValue<bool>("hide-other-labels"); }
}

// ---------------------------------------------------------------------------
// Core data model
// ---------------------------------------------------------------------------

// One recorded click, measured in physical frames (ticks).
struct ClickRecord {
    int64_t frame;     // tick index when the click happened
    bool    pressed;   // true = press, false = release
};

// Frame-gap buckets used by the "Counts" statistic: 1, 2, 3, 4, 5-6, 7-8, 9-12, ...
struct FrameBucket {
    int minFrames;
    int maxFrames;
    std::string label;
};

static std::vector<FrameBucket> makeBuckets() {
    return {
        {1, 1, "1"},
        {2, 2, "2"},
        {3, 3, "3"},
        {4, 4, "4"},
        {5, 6, "5-6"},
        {7, 8, "7-8"},
        {9, 12, "9-12"},
        {13, 16, "13-16"},
        {17, 24, "17-24"},
        {25, INT_MAX, "25+"},
    };
}

// ---------------------------------------------------------------------------
// Analysis
// ---------------------------------------------------------------------------

enum class ScanMode { Classic, Fast };
enum class AnalysisMode { Balanced, Precise, Loose };

struct AnalysisResult {
    std::vector<int64_t> clickFrames;                  // each press frame
    std::map<std::string, int> countsPerBucket;        // histogram by frame gap
};

// Scan: find raw press frames from the click list.
static std::vector<int64_t> scanClicks(const std::vector<ClickRecord>& clicks, ScanMode mode) {
    std::vector<int64_t> out;
    for (auto const& c : clicks) {
        if (!c.pressed) continue;
        if (mode == ScanMode::Fast && !out.empty() && c.frame == out.back()) continue;
        out.push_back(c.frame);
    }
    return out;
}

// Analyze: compute the frame gap of each click relative to the previous one
// and histogram it. Balanced/Precise/Loose only changes the tolerance used
// to merge near-duplicate presses.
static AnalysisResult analyzeClicks(
    const std::vector<ClickRecord>& clicks,
    ScanMode scan,
    AnalysisMode analysis
) {
    AnalysisResult res;
    res.clickFrames = scanClicks(clicks, scan);

    int tolerance = 0;
    switch (analysis) {
        case AnalysisMode::Precise:  tolerance = 0; break;
        case AnalysisMode::Balanced: tolerance = 1; break;
        case AnalysisMode::Loose:    tolerance = 2; break;
    }

    auto buckets = makeBuckets();
    for (size_t i = 1; i < res.clickFrames.size(); ++i) {
        int64_t gap = res.clickFrames[i] - res.clickFrames[i - 1];
        if (gap <= tolerance) continue; // treat as same click cluster
        for (auto const& b : buckets) {
            if (gap >= b.minFrames && gap <= b.maxFrames) {
                res.countsPerBucket[b.label]++;
                break;
            }
        }
    }
    return res;
}

// ---------------------------------------------------------------------------
// Session state (lives while a level is open)
// ---------------------------------------------------------------------------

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

    // Edit Clicks: remove a click by index.
    bool removeClick(size_t idx) {
        if (idx >= m_clicks.size()) return false;
        m_clicks.erase(m_clicks.begin() + idx);
        return true;
    }

    std::vector<ClickRecord>& clicks() { return m_clicks; }

    AnalysisResult analyze(ScanMode s, AnalysisMode a) const {
        return analyzeClicks(m_clicks, s, a);
    }

private:
    bool m_recording = false;
    int64_t m_frame = 0;
    std::vector<ClickRecord> m_clicks;
};

// ---------------------------------------------------------------------------
// Hook into PlayLayer to drive recording + on-screen counters
// ---------------------------------------------------------------------------

class $modify(MagicalCounterPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* counterLabel = nullptr;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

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

    void pushButton(int button, bool isPush) {
        PlayLayer::pushButton(button, isPush);
        CounterSession::get().recordClick(isPush);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        // Start a fresh recording for each attempt when recording is active.
        if (CounterSession::get().isRecording()) {
            CounterSession::get().startRecording();
        }
    }
};
