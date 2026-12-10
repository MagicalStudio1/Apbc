#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include "analysis.hpp"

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
