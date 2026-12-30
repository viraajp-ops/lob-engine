#include "lob/ofi.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string_view>
#include <vector>

namespace {

using lob::ofi::add_depth;
using lob::ofi::contribution;
using lob::ofi::Depth;
using lob::ofi::Extractor;
using lob::ofi::price_changed;
using lob::ofi::Quote;
using lob::ofi::Row;

// ---- The three rules. Quote = {bid price, bid size, ask price, ask size}.

TEST(OfiRules, ContributionBidSide) {
    const Quote q{1000, 300, 1002, 400};
    EXPECT_EQ(contribution(q, {1000, 500, 1002, 400}), 200);   // 200 joined the bid
    EXPECT_EQ(contribution(q, {1000, 250, 1002, 400}), -50);   // 50 left the bid
    EXPECT_EQ(contribution(q, {1001, 100, 1002, 400}), 100);   // a better bid of 100
    EXPECT_EQ(contribution(q, {999, 700, 1002, 400}), -300);   // the bid of 300 vanished
}

TEST(OfiRules, ContributionAskSide) {
    const Quote q{1000, 300, 1002, 400};
    EXPECT_EQ(contribution(q, {1000, 300, 1002, 550}), -150);  // 150 joined the ask
    EXPECT_EQ(contribution(q, {1000, 300, 1002, 100}), 300);   // 300 left the ask
    EXPECT_EQ(contribution(q, {1000, 300, 1001, 80}), -80);    // a better ask of 80
    EXPECT_EQ(contribution(q, {1000, 300, 1003, 900}), 400);   // the ask of 400 vanished
}

TEST(OfiRules, ContributionBothSides) {
    // Bid up: +150. Ask up: +400.
    EXPECT_EQ(contribution({1000, 300, 1002, 400}, {1001, 150, 1003, 900}), 550);
}

TEST(OfiRules, PriceChanged) {
    const Quote q{1000, 300, 1002, 400};
    EXPECT_FALSE(price_changed(q, {1000, 1, 1002, 1}));
    EXPECT_TRUE(price_changed(q, {1001, 300, 1002, 400}));
    EXPECT_TRUE(price_changed(q, {1000, 300, 1001, 400}));
}

TEST(OfiRules, DepthUsesTheQueueNextToThePriceChange) {
    Depth d;
    add_depth({1000, 40, 1002, 200}, {999, 500, 1002, 200}, d);    // bid fell: new size, 500
    add_depth({999, 300, 1002, 200}, {1000, 60, 1002, 200}, d);    // bid rose: old size, 300
    add_depth({1000, 60, 1002, 10}, {1000, 60, 1003, 150}, d);     // ask rose: new size, 150
    add_depth({1000, 60, 1003, 250}, {1000, 60, 1002, 70}, d);     // ask fell: old size, 250
    add_depth({1000, 60, 1002, 70}, {1000, 90, 1002, 30}, d);      // no price change
    EXPECT_EQ(d.bid_sum, 800);
    EXPECT_EQ(d.bid_count, 2);
    EXPECT_EQ(d.ask_sum, 400);
    EXPECT_EQ(d.ask_count, 2);
}

// ---- The whole extractor, driven by raw ITCH messages.

class Day {
public:
    explicit Day(std::int64_t interval = 10) : extractor("TEST", interval) {
        start('R', 0);
        text("TEST    ");
        bytes_.resize(39, ' ');
        send();
    }
    void add(double t, std::uint64_t id, char side, std::uint64_t shares, std::uint64_t cents) {
        start('A', t);
        number(id, 8);
        text(std::string_view(&side, 1));
        number(shares, 4);
        text("TEST    ");
        number(cents * 100, 4);
        send();
    }
    void execute(double t, std::uint64_t id, std::uint64_t shares) {
        start('E', t);
        number(id, 8);
        number(shares, 4);
        number(0, 8);
        send();
    }
    void remove(double t, std::uint64_t id) {
        start('D', t);
        number(id, 8);
        send();
    }
    void replace(double t, std::uint64_t old_id, std::uint64_t id, std::uint64_t shares,
                 std::uint64_t cents) {
        start('U', t);
        number(old_id, 8);
        number(id, 8);
        number(shares, 4);
        number(cents * 100, 4);
        send();
    }
    Extractor extractor;

private:
    void start(char type, double t) {
        bytes_.clear();
        text(std::string_view(&type, 1));
        number(7, 2);
        number(0, 2);
        number(static_cast<std::uint64_t>(t * 1000.0) * 1'000'000, 6);
    }
    void number(std::uint64_t value, int size) {
        for (int shift = 8 * (size - 1); shift >= 0; shift -= 8) {
            bytes_.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFF));
        }
    }
    void text(std::string_view s) {
        for (char c : s) bytes_.push_back(static_cast<std::uint8_t>(c));
    }
    void send() { extractor.on_message(bytes_); }
    std::vector<std::uint8_t> bytes_;
};

constexpr double kOpen = 34'200;

// The example from the notes: +200, +150, +50, +100, and the midpoint rises one tick.
TEST(OfiExtractor, WorkedExample) {
    Day day;
    day.add(kOpen - 60, 1, 'B', 300, 1000);
    day.add(kOpen - 60, 2, 'S', 200, 1001);
    day.add(kOpen - 60, 3, 'S', 400, 1002);
    day.add(kOpen + 1, 4, 'B', 200, 1000);
    day.execute(kOpen + 2, 2, 150);
    day.remove(kOpen + 3, 2);
    day.add(kOpen + 4, 5, 'B', 100, 1001);
    const std::vector<Row> rows = day.extractor.finish();
    ASSERT_EQ(rows.size(), 2340u);
    EXPECT_EQ(rows[0].start, 34'200);
    EXPECT_EQ(rows[0].ofi, 500);
    EXPECT_EQ(rows[0].ofi_same_price, 350);
    EXPECT_DOUBLE_EQ(rows[0].mid_start, 1000.5);
    EXPECT_DOUBLE_EQ(rows[0].mid_end, 1001.5);
    EXPECT_EQ(rows[0].updates, 4);
    EXPECT_EQ(rows[0].trade_imbalance, 150);  // a resting sell traded: someone bought
    EXPECT_EQ(rows[0].volume, 150);
    EXPECT_EQ(rows[0].spread_end, 1);
    EXPECT_FALSE(rows[0].bad);
    EXPECT_EQ(rows[1].ofi, 0);  // a quiet interval keeps the last midpoint
    EXPECT_DOUBLE_EQ(rows[1].mid_start, 1001.5);
    EXPECT_DOUBLE_EQ(rows[2339].mid_end, 1001.5);
}

TEST(OfiExtractor, ReplaceIsOneUpdate) {
    Day day;
    day.add(kOpen - 60, 1, 'B', 100, 1000);
    day.add(kOpen - 60, 2, 'B', 500, 999);
    day.add(kOpen - 60, 3, 'S', 400, 1003);
    day.replace(kOpen + 1, 1, 4, 100, 1001);
    const std::vector<Row> rows = day.extractor.finish();
    EXPECT_EQ(rows[0].updates, 1);
    EXPECT_EQ(rows[0].ofi, 100);  // a cancel followed by an add would give 0
}

TEST(OfiExtractor, IntervalEdges) {
    Day day;
    day.add(kOpen - 1, 1, 'B', 100, 1000);
    day.add(kOpen - 1, 2, 'S', 100, 1001);
    day.execute(kOpen, 1, 1);             // 9:30:00.000 is in the first interval
    day.execute(kOpen + 9.999, 1, 2);
    day.execute(kOpen + 10, 1, 4);        // exactly 10 s later: the second
    day.execute(57'599.999, 1, 8);        // the last
    day.execute(57'600, 1, 16);           // 16:00:00.000 is after the close
    const std::vector<Row> rows = day.extractor.finish();
    ASSERT_EQ(rows.size(), 2340u);
    EXPECT_EQ(rows[0].trade_imbalance, -3);
    EXPECT_EQ(rows[1].trade_imbalance, -4);
    EXPECT_EQ(rows[2339].trade_imbalance, -8);
    EXPECT_EQ(rows[2339].bid_qty_end, 85);
}

TEST(OfiExtractor, FlagsAnEmptySide) {
    Day day;
    day.add(kOpen - 1, 1, 'B', 100, 1000);
    day.add(kOpen - 1, 2, 'S', 100, 1001);
    day.remove(kOpen + 5, 2);              // no ask from here
    day.add(kOpen + 25, 3, 'S', 100, 1001);  // back in the third interval
    const std::vector<Row> rows = day.extractor.finish();
    EXPECT_TRUE(rows[0].bad);
    EXPECT_TRUE(rows[1].bad);
    EXPECT_TRUE(rows[2].bad);
    EXPECT_FALSE(rows[3].bad);
    EXPECT_EQ(rows[0].ofi + rows[1].ofi + rows[2].ofi, 0);
}

TEST(OfiExtractor, OtherIntervalLengths) {
    Day day(1800);
    day.add(kOpen - 1, 1, 'B', 100, 1000);
    day.add(kOpen - 1, 2, 'S', 100, 1001);
    EXPECT_EQ(day.extractor.finish().size(), 13u);
}

}  // namespace
