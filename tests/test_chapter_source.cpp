#include "doctest/doctest.h"
#include "../src/plugin/chapter-source/chapter-cut.h"

TEST_CASE("chapter source preserves exact video PTS and PCM ranges") {
    pld_cut_plan p{};
    pld_audio_slices s{};
    int64_t pts = 0;
    const pld_time_base bases[] = {{1,30},{1,48000}};
    const pld_chapter_range cuts[] = {{2000,3000,{1,1000}},{3,4,{1,1}}};
    REQUIRE(pld_cut_build(&p,cuts,2,bases,2,48000));
    CHECK(p.count == 1);
    int kept = 0;
    for (int i=0; i<180; ++i) {
        const auto r = pld_cut_video(&p,i,bases[0],&pts);
        if (i>=60 && i<120) { CHECK(r == PLD_CUT_DROP); }
        else {
            REQUIRE(r == PLD_CUT_KEEP);
            CHECK(pts == static_cast<int64_t>(kept)*p.scale/30);
            ++kept;
        }
    }
    CHECK(kept == 120);
    REQUIRE(pld_cut_audio(&p,0,bases[1],48000,288000,&s));
    REQUIRE(s.count == 2);
    CHECK(s.slices[0].count == 96000);
    CHECK(s.slices[1].offset == 192000);
    CHECK(s.slices[1].count == 96000);
    CHECK(s.slices[1].pts == 2*p.scale);
    REQUIRE(pld_cut_audio(&p,95999,bases[1],48000,3,&s));
    REQUIRE(s.count == 1);
    CHECK(s.slices[0].count == 1);
    REQUIRE(pld_cut_audio(&p,191999,bases[1],48000,3,&s));
    REQUIRE(s.count == 1);
    CHECK(s.slices[0].offset == 1);
    CHECK(s.slices[0].count == 2);
    REQUIRE(pld_cut_audio(&p,100000,bases[1],48000,8,&s));
    CHECK(s.count == 0);
    REQUIRE(pld_cut_audio(&p,-2,bases[1],48000,4,&s));
    REQUIRE(s.count == 1);
    CHECK(s.slices[0].count == 4);
}

TEST_CASE("chapter source rejects nonintegral sample boundaries and invalid ranges") {
    pld_cut_plan p{};
    pld_audio_slices s{};
    int64_t pts = 0;
    const pld_time_base bases[] = {{1,30},{1,48000}};
    const pld_chapter_range fractional[] = {{1,3,{1,96000}}};
    REQUIRE(pld_cut_build(&p,fractional,1,bases,2,48000));
    CHECK_FALSE(pld_cut_audio(&p,0,bases[1],48000,4,&s));
    CHECK(s.count == 0);
    const pld_chapter_range bad[] = {{INT64_MAX-1,INT64_MAX,{1,1}}};
    CHECK_FALSE(pld_cut_build(&p,bad,1,bases,2,48000));
    CHECK(pld_cut_video(&p,0,bases[0],&pts) == PLD_CUT_INVALID);
    REQUIRE(pld_cut_build(&p,nullptr,0,bases,2,48000));
    CHECK(pld_cut_video(&p,1,bases[0],&pts) == PLD_CUT_KEEP);
    REQUIRE(pld_cut_audio(&p,0,bases[1],48000,1,&s));
    CHECK(s.count == 1);
}
