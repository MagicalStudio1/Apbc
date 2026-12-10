// Pure C++ analysis logic for Magical Counter.
// Intentionally has no dependency on Geode or Geometry Dash so it can be
// unit-tested on the host (see tests/test_analysis.cpp).
#pragma once

#include <algorithm>
#include <cstdint>
#include <climits>
#include <map>
#include <string>
#include <vector>

namespace magical {

// One recorded input event, measured in physical frames (ticks).
struct ClickRecord {
    int64_t frame;   // tick index when the event happened
    bool    pressed; // true = press, false = release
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

} // namespace magical
