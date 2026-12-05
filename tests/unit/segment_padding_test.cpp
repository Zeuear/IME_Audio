#include <gtest/gtest.h>

#include <cstdint>
#include <numeric>
#include <vector>

#include "audio/SegmentPadding.h"

namespace {

std::vector<float> ramp(int64_t from, int64_t to)
{
    std::vector<float> v(static_cast<size_t>(to - from));
    std::iota(v.begin(), v.end(), static_cast<float>(from));
    return v;
}

PcmHistory filled(int64_t capacity, int64_t total)
{
    PcmHistory h(capacity);
    const std::vector<float> all = ramp(0, total);
    for (int64_t i = 0; i < total; i += 100)
        h.append(all.data() + i, std::min<int64_t>(100, total - i));
    return h;
}

}

TEST(PcmHistory, SliceReturnsExactSamplesByAbsoluteIndex)
{
    const PcmHistory h = filled(1000, 500);
    EXPECT_EQ(h.total(), 500);
    EXPECT_EQ(h.slice(120, 130), ramp(120, 130));
}

TEST(PcmHistory, DropsOldSamplesButKeepsIndicesStable)
{
    const PcmHistory h = filled(300, 5000);
    EXPECT_EQ(h.total(), 5000);
    EXPECT_GE(h.total() - h.begin(), 300);
    EXPECT_EQ(h.slice(4900, 4910), ramp(4900, 4910));
    EXPECT_TRUE(h.slice(0, 10).empty());
}

TEST(PcmHistory, SliceClampsToAvailableRange)
{
    const PcmHistory h = filled(1000, 500);
    EXPECT_EQ(h.slice(490, 900), ramp(490, 500));
    EXPECT_TRUE(h.slice(600, 700).empty());
}

TEST(PcmHistory, ClearRestartsIndexing)
{
    PcmHistory h = filled(1000, 500);
    h.clear();
    EXPECT_EQ(h.total(), 0);
    const std::vector<float> v = ramp(0, 10);
    h.append(v.data(), 10);
    EXPECT_EQ(h.slice(0, 10), v);
}

TEST(SegmentPadding, PrependsRealAudioBeforeSegmentAndAppendsAfter)
{
    const PcmHistory h = filled(5000, 2000);
    const PreRoll pre = PreRoll::capture(h, 1500);
    const std::vector<float> seg = ramp(1000, 1500);

    const PaddedSegment out = padSegment(pre, h, 1000, seg, { 300, 200, 0 });

    EXPECT_EQ(out.samples, ramp(700, 1700));
    EXPECT_EQ(out.end, 1700);
}

TEST(SegmentPadding, HeadPadStopsAtPreviousPaddedEnd)
{
    const PcmHistory h = filled(5000, 2000);
    const PreRoll pre = PreRoll::capture(h, 1500);
    const std::vector<float> seg = ramp(1000, 1500);

    const PaddedSegment out = padSegment(pre, h, 1000, seg, { 300, 0, 850 });

    EXPECT_EQ(out.samples, ramp(850, 1500));
}

TEST(SegmentPadding, HeadPadLimitedToWhatPreRollCaptured)
{
    const PcmHistory h = filled(5000, 2000);
    const PreRoll pre = PreRoll::capture(h, 1100);
    const std::vector<float> seg = ramp(1000, 1500);

    const PaddedSegment out = padSegment(pre, h, 1000, seg, { 300, 0, 0 });

    EXPECT_EQ(out.samples, ramp(900, 1500));
}

TEST(SegmentPadding, TailPadLimitedToWhatHasBeenReceived)
{
    const PcmHistory h = filled(5000, 1550);
    const PreRoll pre = PreRoll::capture(h, 1000);
    const std::vector<float> seg = ramp(1000, 1500);

    const PaddedSegment out = padSegment(pre, h, 1000, seg, { 0, 200, 0 });

    EXPECT_EQ(out.samples, ramp(1000, 1550));
    EXPECT_EQ(out.end, 1550);
}

TEST(SegmentPadding, NoPreRollMeansNoHeadPad)
{
    const PcmHistory h = filled(5000, 2000);
    const std::vector<float> seg = ramp(1000, 1500);

    const PaddedSegment out = padSegment(PreRoll(), h, 1000, seg, { 300, 0, 0 });

    EXPECT_EQ(out.samples, seg);
}

TEST(SegmentPadding, PreRollStartingAfterSegmentStartIsIgnored)
{
    const PcmHistory h = filled(5000, 2000);
    const PreRoll pre = PreRoll::capture(h, 100);
    const std::vector<float> seg = ramp(500, 800);

    const PaddedSegment out = padSegment(pre, h, 500, seg, { 300, 0, 0 });

    EXPECT_EQ(out.samples, seg);
}

TEST(SegmentPadding, StalePreRollEndingBeforeSegmentStartIsIgnored)
{
    PcmHistory h = filled(5000, 3000);
    const PcmHistory early = filled(5000, 1000);
    const PreRoll stale = PreRoll::capture(early, 1000);
    const std::vector<float> seg = ramp(2000, 2400);

    const PaddedSegment out = padSegment(stale, h, 2000, seg, { 300, 0, 0 });

    EXPECT_EQ(out.samples, seg);
}

TEST(SegmentPadding, CarriedSegmentIsNeverPadded)
{
    const PcmHistory h = filled(5000, 2000);
    const PreRoll pre = PreRoll::capture(h, 1500);
    const std::vector<float> seg = ramp(1000, 1500);

    const PaddedSegment out = padSegment(pre, h, 1000, seg, { 300, 200, 0 }, true);

    EXPECT_EQ(out.samples, seg);
    EXPECT_EQ(out.end, 1500);
}
