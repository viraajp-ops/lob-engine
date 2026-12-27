#include "lob/itch.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace {

using lob::Side;
using lob::itch::BookBuilder;
using lob::itch::read_be;

// Builds ITCH messages byte by byte, so the parser is tested against the raw format.
class Message {
public:
    Message(char type, std::uint64_t locate) {
        text(std::string_view(&type, 1));
        number(locate, 2);
        number(0, 2);  // tracking number
        number(0, 6);  // timestamp
    }
    Message& number(std::uint64_t value, int size) {
        for (int shift = 8 * (size - 1); shift >= 0; shift -= 8) {
            bytes_.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFF));
        }
        return *this;
    }
    Message& text(std::string_view s) {
        for (char c : s) bytes_.push_back(static_cast<std::uint8_t>(c));
        return *this;
    }
    const std::vector<std::uint8_t>& bytes() const { return bytes_; }

private:
    std::vector<std::uint8_t> bytes_;
};

Message directory(std::string_view symbol, std::uint64_t locate) {
    Message m('R', locate);
    m.text(symbol);
    while (m.bytes().size() < 39) m.text(" ");
    return m;
}

Message add(std::uint64_t locate, std::uint64_t id, char side, std::uint64_t shares,
            std::uint64_t price) {
    Message m('A', locate);
    m.number(id, 8).text(std::string_view(&side, 1)).number(shares, 4).text("TEST    ");
    return m.number(price, 4);
}

class Itch : public ::testing::Test {
protected:
    void SetUp() override { send(directory("TEST    ", 7)); }
    void send(const Message& m) { builder.on_message(m.bytes()); }

    BookBuilder builder{"TEST"};
};

TEST(ReadBigEndian, HandlesEveryWidthWeUse) {
    const std::vector<std::uint8_t> b{0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0xFF};
    EXPECT_EQ(read_be<2>(b.data()), 0x0102u);
    EXPECT_EQ(read_be<4>(b.data()), 0x01020304u);
    EXPECT_EQ(read_be<6>(b.data()), 0x010203040506u);
    EXPECT_EQ(read_be<8>(b.data()), 0x01020304050607FFu);
}

TEST_F(Itch, AddsInCentsAndIgnoresOtherStocks) {
    send(add(7, 1, 'B', 100, 1'500'000));  // $150.00
    send(add(7, 2, 'S', 200, 1'500'100));  // $150.01
    send(add(8, 3, 'B', 100, 1'600'000));  // another stock
    EXPECT_EQ(builder.book().best_bid(), 15'000);
    EXPECT_EQ(builder.book().best_ask(), 15'001);
    EXPECT_EQ(builder.book().size(), 2u);
}

TEST_F(Itch, ExecuteCancelAndDelete) {
    send(add(7, 1, 'B', 100, 1'500'000));
    send(Message('E', 7).number(1, 8).number(30, 4).number(0, 8));
    EXPECT_EQ(builder.book().quantity_at(Side::Buy, 15'000), 70u);
    send(Message('X', 7).number(1, 8).number(20, 4));
    EXPECT_EQ(builder.book().quantity_at(Side::Buy, 15'000), 50u);
    send(Message('C', 7).number(1, 8).number(10, 4).number(0, 8).text("Y").number(1'499'900, 4));
    EXPECT_EQ(builder.book().quantity_at(Side::Buy, 15'000), 40u);
    send(Message('D', 7).number(1, 8));
    EXPECT_EQ(builder.book().size(), 0u);
    EXPECT_EQ(builder.stats().executed_shares, 40u);
    EXPECT_EQ(builder.stats().failed, 0u);
}

TEST_F(Itch, ReplaceKeepsSideAndLosesPriority) {
    send(add(7, 1, 'S', 100, 1'500'000));
    send(add(7, 2, 'S', 100, 1'500'000));
    send(Message('U', 7).number(1, 8).number(3, 8).number(50, 4).number(1'500'000, 4));
    EXPECT_FALSE(builder.book().contains(1));
    EXPECT_EQ(builder.book().best_ask(), 15'000);
    EXPECT_EQ(builder.book().quantity_at(Side::Sell, 15'000), 150u);
    EXPECT_EQ(builder.book().best_order(Side::Sell)->id, 2u);  // the new order is at the back
    EXPECT_EQ(builder.book().best_bid(), std::nullopt);
    EXPECT_EQ(builder.stats().failed, 0u);
}

TEST_F(Itch, TracksOrdersOutsideThePriceRange) {
    send(add(7, 1, 'S', 100, 1'999'999'900));  // $199,999.99
    EXPECT_EQ(builder.book().size(), 0u);
    send(Message('U', 7).number(1, 8).number(2, 8).number(100, 4).number(1'500'000, 4));
    EXPECT_EQ(builder.book().best_ask(), 15'000);  // replaced into range, still a sell
    EXPECT_EQ(builder.stats().outside, 1u);
    EXPECT_EQ(builder.stats().failed, 0u);
}

TEST_F(Itch, ListenerSeesEveryChangeBeforeItHappens) {
    using lob::sim::EventKind;
    std::vector<lob::sim::MarketEvent> events;
    std::vector<std::size_t> sizes;
    builder.set_listener([&](const lob::sim::MarketEvent& e) {
        events.push_back(e);
        sizes.push_back(builder.book().size());
    });
    send(add(7, 1, 'S', 100, 1'500'000));
    send(Message('E', 7).number(1, 8).number(30, 4).number(0, 8));
    send(Message('X', 7).number(1, 8).number(20, 4));
    send(Message('U', 7).number(1, 8).number(2, 8).number(60, 4).number(1'500'100, 4));
    ASSERT_EQ(events.size(), 5u);  // the replace is a cancel and an add
    EXPECT_EQ(events[0].kind, EventKind::Add);
    EXPECT_EQ(events[1].kind, EventKind::Execute);
    EXPECT_EQ(events[1].side, Side::Sell);
    EXPECT_EQ(events[1].price, 15'000);
    EXPECT_EQ(events[1].qty, 30u);
    EXPECT_EQ(events[2].kind, EventKind::Cancel);
    EXPECT_EQ(events[2].qty, 20u);
    EXPECT_EQ(events[3].kind, EventKind::Cancel);
    EXPECT_EQ(events[3].qty, 50u);  // everything that was left
    EXPECT_EQ(events[4].kind, EventKind::Add);
    EXPECT_EQ(events[4].id, 2u);
    EXPECT_EQ(events[4].price, 15'001);
    EXPECT_EQ(sizes, (std::vector<std::size_t>{0, 1, 1, 1, 0}));
}

TEST_F(Itch, CountsErrors) {
    send(Message('D', 7).number(99, 8));  // unknown order
    EXPECT_EQ(builder.stats().failed, 1u);
    send(Message('A', 7).number(1, 8));  // too short
    EXPECT_EQ(builder.stats().malformed, 1u);
}

}  // namespace
