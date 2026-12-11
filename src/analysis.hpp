// Pure C++ analysis logic for Magical Counter.
// Intentionally has no dependency on Geode or Geometry Dash so it can be
// unit-tested on the host (see tests/test_analysis.cpp).
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <map>
#include <string>
#include <vector>

namespace magical {

// One recorded input event, measured in physical frames (ticks).
struct ClickRecord {
    int64_t frame;      // tick index when the event happened
    bool    pressed;    // true = press, false = release
    float   x = 0.f;    // player position when the event happened (for markers)
    float   y = 0.f;
};

// Frame-gap buckets for the "Counts" statistic: 1, 2, 3, 4, 5-6, 7-8, 9-12, ...
struct FrameBucket {
    int minFrames;
    int maxFrames;
    std::string label;
};

inline std::vector<FrameBucket> makeBuckets() {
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

enum class ScanMode { Classic, Fast };
enum class AnalysisMode { Balanced, Precise, Loose };

struct AnalysisResult {
    std::vector<int64_t> clickFrames;           // press frames after scanning
    std::map<std::string, int> countsPerBucket; // histogram by frame gap
};

// Scan: extract press frames. Fast mode drops presses on the same frame.
inline std::vector<int64_t> scanClicks(const std::vector<ClickRecord>& clicks, ScanMode mode) {
    std::vector<int64_t> out;
    for (auto const& c : clicks) {
        if (!c.pressed) continue;
        if (mode == ScanMode::Fast && !out.empty() && c.frame == out.back()) continue;
        out.push_back(c.frame);
    }
    return out;
}

// Tolerance (in frames) used to merge presses that belong to the same click cluster.
inline int toleranceFor(AnalysisMode mode) {
    switch (mode) {
        case AnalysisMode::Precise:  return 0;
        case AnalysisMode::Balanced: return 1;
        case AnalysisMode::Loose:    return 2;
    }
    return 0;
}

// Analyze: histogram the frame gap between consecutive presses.
// Gaps within the tolerance are treated as one cluster and not counted.
inline AnalysisResult analyzeClicks(
    const std::vector<ClickRecord>& clicks,
    ScanMode scan,
    AnalysisMode analysis
) {
    AnalysisResult res;
    res.clickFrames = scanClicks(clicks, scan);

    const int tolerance = toleranceFor(analysis);
    const auto buckets = makeBuckets();

    for (size_t i = 1; i < res.clickFrames.size(); ++i) {
        int64_t gap = res.clickFrames[i] - res.clickFrames[i - 1];
        if (gap <= tolerance) continue;
        for (auto const& b : buckets) {
            if (gap >= b.minFrames && gap <= b.maxFrames) {
                res.countsPerBucket[b.label]++;
                break;
            }
        }
    }
    return res;
}

// Recording TPS is clamped to the range allowed by the "fps" setting.
inline int64_t clampRecordingTPS(int64_t tps) {
    return std::clamp<int64_t>(tps, 10, 100000);
}

// ---------------------------------------------------------------------------
// Edit Clicks helpers (operate on a click list in place)
// ---------------------------------------------------------------------------

// Insert a click keeping the list sorted by frame (stable for equal frames).
inline void insertClick(std::vector<ClickRecord>& clicks, ClickRecord c) {
    auto it = std::upper_bound(clicks.begin(), clicks.end(), c,
        [](const ClickRecord& a, const ClickRecord& b) { return a.frame < b.frame; });
    clicks.insert(it, c);
}

// Remove the click at index. Returns false if the index is out of range.
inline bool removeClickAt(std::vector<ClickRecord>& clicks, size_t idx) {
    if (idx >= clicks.size()) return false;
    clicks.erase(clicks.begin() + static_cast<std::ptrdiff_t>(idx));
    return true;
}

// Move the click at index by delta frames and re-sort. Frames never go below 0.
inline bool shiftClickAt(std::vector<ClickRecord>& clicks, size_t idx, int64_t delta) {
    if (idx >= clicks.size()) return false;
    clicks[idx].frame = std::max<int64_t>(0, clicks[idx].frame + delta);
    std::stable_sort(clicks.begin(), clicks.end(),
        [](const ClickRecord& a, const ClickRecord& b) { return a.frame < b.frame; });
    return true;
}

// Format the "Counts" table in bucket order, including empty buckets.
// Each line looks like "1: 4". Buckets with no clicks show 0.
inline std::vector<std::string> formatCounts(const AnalysisResult& res) {
    std::vector<std::string> lines;
    for (auto const& b : makeBuckets()) {
        auto it = res.countsPerBucket.find(b.label);
        int n = it == res.countsPerBucket.end() ? 0 : it->second;
        lines.push_back(b.label + ": " + std::to_string(n));
    }
    return lines;
}

// ---------------------------------------------------------------------------
// Legacy counting: at 60/120 TPS, convert physical ticks to the 240 TPS
// virtual tick count (virtual = physical * 240 / tps).
// ---------------------------------------------------------------------------

inline bool isLegacyTps(int64_t tps) { return tps == 60 || tps == 120; }

inline std::vector<ClickRecord> toVirtualTicks(const std::vector<ClickRecord>& clicks, int64_t tps) {
    if (!isLegacyTps(tps)) return clicks;
    std::vector<ClickRecord> out = clicks;
    const double factor = 240.0 / static_cast<double>(tps);
    for (auto& c : out) c.frame = static_cast<int64_t>(std::llround(c.frame * factor));
    return out;
}

// ---------------------------------------------------------------------------
// Macro file format (Magical Counter JSON), used by Export and Import:
// {"format":"magical-counter","version":1,"tps":240,
//  "clicks":[{"frame":3,"pressed":true,"x":1.5,"y":2.0}, ...]}
// ---------------------------------------------------------------------------

inline std::string serializeClicks(const std::vector<ClickRecord>& clicks, int64_t tps) {
    std::ostringstream out;
    out << "{\"format\":\"magical-counter\",\"version\":1,\"tps\":" << tps << ",\"clicks\":[";
    for (size_t i = 0; i < clicks.size(); ++i) {
        const auto& c = clicks[i];
        if (i) out << ",";
        out << "{\"frame\":" << c.frame
            << ",\"pressed\":" << (c.pressed ? "true" : "false")
            << ",\"x\":" << c.x << ",\"y\":" << c.y << "}";
    }
    out << "]}";
    return out.str();
}

// Returns false if the text has no "clicks" array with at least one valid entry
// and no parse failure. Unknown keys are ignored.
inline bool parseClicks(const std::string& text, std::vector<ClickRecord>& out, int64_t& tps) {
    out.clear();
    tps = 240;
    if (text.find("\"magical-counter\"") == std::string::npos) return false;

    auto numberAfter = [&](const std::string& s, size_t from, const char* key, double& value) -> bool {
        size_t k = s.find(key, from);
        if (k == std::string::npos) return false;
        size_t colon = s.find(':', k + std::char_traits<char>::length(key));
        if (colon == std::string::npos) return false;
        char* end = nullptr;
        value = std::strtod(s.c_str() + colon + 1, &end);
        return end != s.c_str() + colon + 1;
    };

    double tpsValue = 0;
    if (numberAfter(text, 0, "\"tps\"", tpsValue) && tpsValue > 0) tps = static_cast<int64_t>(tpsValue);

    size_t clicksStart = text.find("\"clicks\"");
    if (clicksStart == std::string::npos) return false;

    size_t pos = clicksStart;
    while (true) {
        size_t f = text.find("\"frame\"", pos);
        if (f == std::string::npos) break;
        size_t next = text.find("\"frame\"", f + 7);
        size_t end = next == std::string::npos ? text.size() : next;

        double frame = 0;
        if (!numberAfter(text, f, "\"frame\"", frame)) return false;

        bool pressed = true;
        size_t p = text.find("\"pressed\"", f);
        if (p != std::string::npos && p < end) {
            size_t colon = text.find(':', p);
            size_t v = text.find_first_not_of(" \t\r\n", colon + 1);
            pressed = !(v != std::string::npos && text.compare(v, 5, "false") == 0);
        }

        ClickRecord c{static_cast<int64_t>(frame), pressed, 0.f, 0.f};
        double xv = 0, yv = 0;
        if (numberAfter(text, f, "\"x\"", xv) && numberAfter(text, f, "\"y\"", yv)) {
            c.x = static_cast<float>(xv);
            c.y = static_cast<float>(yv);
        }
        out.push_back(c);
        pos = end;
    }
    return !out.empty();
}

} // namespace magical
