#include "doctest/doctest.h"
#include "Shuffle.hpp"
#include <algorithm>
#include <vector>
using namespace pld;

TEST_CASE("randomIndex edge cases") {
    std::mt19937 rng(123);
    CHECK(randomIndex(0, -1, rng) == -1);
    CHECK(randomIndex(1, -1, rng) == 0);
    CHECK(randomIndex(1, 0, rng) == 0);
}

TEST_CASE("randomIndex stays in range and avoids immediate repeat") {
    std::mt19937 rng(42);
    for (int i = 0; i < 500; ++i) {
        int cur = i % 5;
        int idx = randomIndex(5, cur, rng);
        CHECK(idx >= 0);
        CHECK(idx < 5);
        CHECK(idx != cur);
    }
}

TEST_CASE("randomIndex is deterministic for a given seed") {
    std::mt19937 a(7), b(7);
    for (int i = 0; i < 20; ++i)
        CHECK(randomIndex(9, -1, a) == randomIndex(9, -1, b));
}

// F-16: "shuffle" meant a uniform draw each step, which both repeated items
// long before the list was exhausted and — because a draw equal to the current
// item was nudged to (current+1) — gave the item after the current one about
// twice everyone else's probability. A bag deals every item once before any
// repeats, which is what a shuffled deck does.
TEST_CASE("ShuffleQueue plays every item once before repeating") {
    std::mt19937 rng(2024);
    ShuffleQueue q;
    const int n = 10;
    std::vector<int> seen;
    for (int i = 0; i < n; ++i) seen.push_back(q.next(n, -1, rng));
    std::sort(seen.begin(), seen.end());
    for (int i = 0; i < n; ++i) CHECK(seen[i] == i); // a permutation, no repeats
}

TEST_CASE("ShuffleQueue refills automatically and never opens on the current item") {
    std::mt19937 rng(7);
    ShuffleQueue q;
    const int n = 6;
    int current = -1;
    for (int step = 0; step < 200; ++step) {
        const int idx = q.next(n, current, rng);
        REQUIRE(idx >= 0);
        REQUIRE(idx < n);
        if (step > 0) CHECK(idx != current); // no immediate repeat across refills
        current = idx;
    }
}

TEST_CASE("ShuffleQueue is uniform enough to be called a shuffle") {
    std::mt19937 rng(99);
    ShuffleQueue q;
    const int n = 8;
    const int rounds = 500;
    std::vector<int> hits(n, 0);
    int current = -1;
    for (int i = 0; i < n * rounds; ++i) {
        current = q.next(n, current, rng);
        ++hits[current];
    }
    // Every item is dealt once per bag, so each count is within one bag of the
    // mean whatever the seed. The old randomIndex() failed this by construction.
    for (int h : hits) {
        CHECK(h >= rounds - 2);
        CHECK(h <= rounds + 2);
    }
}

TEST_CASE("ShuffleQueue edge cases") {
    std::mt19937 rng(1);
    ShuffleQueue q;
    CHECK(q.next(0, -1, rng) == -1);
    CHECK(q.next(1, 0, rng) == 0); // a single item can only repeat
    q.reset(4, -1, rng);
    CHECK(q.size() == 4);
    const int peeked = q.peek();
    CHECK(q.next(4, -1, rng) == peeked); // peek does not consume
    q.invalidate();
    CHECK(q.empty());
    CHECK(q.peek() == -1);
}

TEST_CASE("a changed item count rebuilds the bag rather than returning stale indices") {
    std::mt19937 rng(5);
    ShuffleQueue q;
    q.reset(20, -1, rng);
    for (int i = 0; i < 50; ++i) {
        const int idx = q.next(3, -1, rng); // playlist shrank to 3
        CHECK(idx >= 0);
        CHECK(idx < 3);
    }
}

#include "WorkGroups.hpp"

namespace {
std::vector<PlaylistItem> workItems(std::initializer_list<const char*> names) {
    std::vector<PlaylistItem> result;
    for (const char* name : names)
        result.push_back({std::string("D:/shared/") + name + ".mkv", name, 1000});
    return result;
}
std::vector<int> allRows(size_t n) {
    std::vector<int> result(n);
    std::iota(result.begin(), result.end(), 0);
    return result;
}
}

TEST_CASE("work recognition preserves named episodes and explicitly related extras") {
    const auto items = workItems({
        "[SubsPlease] PSYREN -サイレン- - 07 (1080p) [AAA]",
        "魔法少女育成計画restart　＃１０ 2026-12-08",
        "DARK.MACHINE.THE.ANIMATION.S01E09.1080p",
        "転スラ 第2期 PV", "転スラ 第2期 第01話",
        "転スラ 第2期 第02話", "転スラ 第3期 予告PV",
        "転スラ CM", "転スラ 第１３話 予告",
        "転スラ 第3期 第01話", "NIMO 再開中3",
        "WTV同時配信開始のお知らせ", "■■■ 月 曜 日 ■■■", "CM", "他作品 PV",
        "作品a 第01話", "作品a2 第01話", "Title S02 - 10 (1080p)",
        "Title.S03E01.1080p", "Title PV2"
    });
    const auto rows = classifyWorkRows(items);
    REQUIRE(rows.size() == items.size());
    CHECK(rows[0].kind == WorkRowKind::Episode);
    CHECK(rows[0].key == "psyren -サイレン");
    CHECK(rows[1].key == "魔法少女育成計画restart");
    CHECK(rows[2].key == "dark machine the animation");
    for (int i = 3; i <= 9; ++i) CHECK(rows[i].key == "転スラ");
    CHECK(rows[3].kind == WorkRowKind::Extra);
    CHECK(rows[4].kind == WorkRowKind::Episode);
    CHECK(rows[6].kind == WorkRowKind::Extra);
    CHECK(rows[7].kind == WorkRowKind::Extra);
    CHECK(rows[8].kind == WorkRowKind::Extra);
    CHECK(rows[9].kind == WorkRowKind::Episode);
    for (int i = 10; i <= 14; ++i) CHECK(rows[i].kind == WorkRowKind::Unknown);
    CHECK(rows[15].key != rows[16].key);
    CHECK(rows[17].key == "title");
    CHECK(rows[18].key == "title");
    CHECK(rows[19].key == "title");
    CHECK(rows[19].kind == WorkRowKind::Extra);
}

TEST_CASE("mixed folders do not group unrelated or unlabeled clips") {
    const std::vector<PlaylistItem> items = {
        {"D:/SeriesA/SeriesA - 01.mkv", "SeriesA - 01", 0},
        {"d:\\seriesa\\02.mkv", "02", 0},
        {"D:/SeriesA/CM.mkv", "CM", 0},
        {"D:/mix/SeriesA - 01.mkv", "SeriesA - 01", 0},
        {"D:/mix/SeriesB - 01.mkv", "SeriesB - 01", 0},
        {"D:/mix/02.mkv", "02", 0},
        {"https://example.invalid/SeriesA-03.mp4", "SeriesA - 03", 0},
        {"D:/SeriesA/SeriesA - 03.mkv", "Renamed episode", 0}
    };
    auto r = classifyWorkRows(items);
    CHECK(r[0].key == "seriesa");
    CHECK(r[1].key == r[0].key);
    CHECK(r[2].key.empty());
    CHECK(r[3].key != r[4].key);
    CHECK(r[5].key.empty());
    CHECK(r[6].key.empty());
    CHECK(r[7].key == r[0].key);
}

TEST_CASE("selected work shuffle moves entire ordered groups, including PV and CM") {
    const auto items = workItems({"A PV","A - 01","A - 02","A CM","A 第2期 PV",
                                  "B - 01","B - 02","B PV"});
    const auto rows = classifyWorkRows(items);
    const std::vector<int> expect{5,6,7,0,1,2,3,4};
    for (int seed=0; seed<20; ++seed) {
        std::mt19937 rng(seed);
        CHECK(shuffledSelectedWorks(rows, allRows(rows.size()), rng) == expect);
    }
}

TEST_CASE("partial work blocks, unknown announcements, and unselected rows remain fixed") {
    const auto items = workItems({"A - 01","A - 02","A CM","B - 01","B - 02",
                                  "C - 01","C PV","WTV告知","D - 01","E - 01"});
    auto rows = classifyWorkRows(items);
    std::mt19937 rng(12);
    // A is partly selected, and announcement is selected but unclassified.
    const std::vector<int> select{1,2,3,4,5,6,7,8,9};
    const std::vector<int> expected{0,1,2,5,6,3,4,7,9,8};
    CHECK(shuffledSelectedWorks(rows, select, rng) == expected);
    const std::vector<int> bad{-1,99,0,0};
    CHECK(shuffledSelectedWorks(rows, bad, rng) == allRows(rows.size()));
    CHECK(shuffledSelectedWorks(rows, {}, rng) == allRows(rows.size()));
}

TEST_CASE("repeated episode paths and nonadjacent rows use identity not file paths") {
    const auto items = workItems({"A - 01","B - 01","A - 01","B - 02","A PV"});
    auto rows = classifyWorkRows(items);
    std::mt19937 rng(1);
    const auto order = shuffledSelectedWorks(rows, allRows(items.size()), rng);
    const std::vector<int> aFirst{0,2,4,1,3}, bFirst{1,3,0,2,4};
    CHECK((order == aFirst || order == bFirst));
    auto sorted=order;
    std::sort(sorted.begin(), sorted.end());
    CHECK(sorted == allRows(items.size()));
}

TEST_CASE("long works preserve episode insertion and fixed separators with bounded data") {
    std::vector<PlaylistItem> items;
    for (int i=1;i<=1200;++i) {
        const auto title = "長編 第" + std::to_string(i) + "話";
        items.push_back({"D:/長編/" + title + ".mkv",title,1000});
    }
    items.push_back({"D:/長編/長編 PV.mkv","長編 PV",1000});
    items.push_back({"D:/短編/短編 第01話.mkv","短編 第01話",1000});
    const auto rows = classifyWorkRows(items);
    REQUIRE(rows.size() == 1202);
    CHECK(rows[1199].key == "長編");
    CHECK(rows[1200].kind == WorkRowKind::Extra);
    std::mt19937 rng(2);
    const auto order = shuffledSelectedWorks(rows, allRows(rows.size()), rng);
    REQUIRE(order.size() == rows.size());
    CHECK(order.front() == 1201);
    for (int i=0;i<=1200;++i) CHECK(order[i+1] == i);
}
