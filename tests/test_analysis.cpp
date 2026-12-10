// Host-side tests for src/analysis.hpp. Build and run with:
//   g++ -std=c++17 -Wall -Wextra -I src tests/test_analysis.cpp -o test_analysis && ./test_analysis
#include "analysis.hpp"

#include <cstdio>
#include <cstdlib>

using namespace magical;

static int failures = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static std::vector<ClickRecord> presses(std::vector<int64_t> frames) {
    std::vector<ClickRecord> out;
    for (auto f : frames) out.push_back({f, true});
    return out;
}

static void testScanIgnoresReleases() {
    std::vector<ClickRecord> c = {{1, true}, {2, false}, {5, true}, {6, false}};
    auto frames = scanClicks(c, ScanMode::Classic);
    CHECK(frames.size() == 2);
    CHECK(frames[0] == 1 && frames[1] == 5);
}

static void testFastDropsSameFrame() {
    std::vector<ClickRecord> c = {{3, true}, {3, true}, {4, true}};
    CHECK(scanClicks(c, ScanMode::Classic).size() == 3);
    CHECK(scanClicks(c, ScanMode::Fast).size() == 2);
}

static void testBucketsCoverExpectedGaps() {
    // gaps: 2, 5, 9 -> buckets "2", "5-6", "9-12"
    auto res = analyzeClicks(presses({0, 2, 7, 16}), ScanMode::Classic, AnalysisMode::Precise);
    CHECK(res.countsPerBucket["2"] == 1);
    CHECK(res.countsPerBucket["5-6"] == 1);
    CHECK(res.countsPerBucket["9-12"] == 1);
}

static void testToleranceSkipsSmallGaps() {
    // gap 1 is counted in Precise (tolerance 0) but skipped in Balanced (tolerance 1)
    auto clicks = presses({0, 1, 10});
    auto precise = analyzeClicks(clicks, ScanMode::Classic, AnalysisMode::Precise);
    auto balanced = analyzeClicks(clicks, ScanMode::Classic, AnalysisMode::Balanced);
    CHECK(precise.countsPerBucket["1"] == 1);
    CHECK(balanced.countsPerBucket["1"] == 0);
    CHECK(balanced.countsPerBucket["9-12"] == 1);
}

static void testLargeGapFallsIntoOpenBucket() {
    auto res = analyzeClicks(presses({0, 100}), ScanMode::Classic, AnalysisMode::Precise);
    CHECK(res.countsPerBucket["25+"] == 1);
}

static void testEmptyInput() {
    auto res = analyzeClicks({}, ScanMode::Classic, AnalysisMode::Balanced);
    CHECK(res.clickFrames.empty());
    CHECK(res.countsPerBucket.empty());
}

static void testTpsClamp() {
    CHECK(clampRecordingTPS(5) == 10);
    CHECK(clampRecordingTPS(240) == 240);
    CHECK(clampRecordingTPS(1000000) == 100000);
}

static void testInsertKeepsOrder() {
    std::vector<ClickRecord> c = {{1, true}, {5, true}};
    insertClick(c, {3, true});
    insertClick(c, {9, true});
    CHECK(c.size() == 4);
    CHECK(c[0].frame == 1 && c[1].frame == 3 && c[2].frame == 5 && c[3].frame == 9);
}

static void testRemoveAt() {
    std::vector<ClickRecord> c = {{1, true}, {2, true}};
    CHECK(removeClickAt(c, 0));
    CHECK(c.size() == 1 && c[0].frame == 2);
    CHECK(!removeClickAt(c, 5));
}

static void testShiftResortsAndClamps() {
    std::vector<ClickRecord> c = {{1, true}, {10, true}};
    CHECK(shiftClickAt(c, 1, -9));   // 10 -> 1, now sorted as [1,1]
    CHECK(c[0].frame == 1 && c[1].frame == 1);
    CHECK(shiftClickAt(c, 0, -50));  // clamps at 0
    CHECK(c[0].frame == 0);
    CHECK(!shiftClickAt(c, 9, 1));
}

static void testFormatCountsOrderAndZeros() {
    auto res = analyzeClicks(presses({0, 2, 7}), ScanMode::Classic, AnalysisMode::Precise);
    auto lines = formatCounts(res);
    CHECK(lines.size() == makeBuckets().size());
    CHECK(lines[0] == "1: 0");
    CHECK(lines[1] == "2: 1");
    CHECK(lines[4] == "5-6: 1");
    CHECK(lines.back() == "25+: 0");
}

int main() {
    testScanIgnoresReleases();
    testFastDropsSameFrame();
    testBucketsCoverExpectedGaps();
    testToleranceSkipsSmallGaps();
    testLargeGapFallsIntoOpenBucket();
    testEmptyInput();
    testTpsClamp();
    testInsertKeepsOrder();
    testRemoveAt();
    testShiftResortsAndClamps();
    testFormatCountsOrderAndZeros();

    if (failures == 0) {
        std::printf("All tests passed.\n");
        return EXIT_SUCCESS;
    }
    std::printf("%d check(s) failed.\n", failures);
    return EXIT_FAILURE;
}
