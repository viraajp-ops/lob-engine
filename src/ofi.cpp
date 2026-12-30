#include "lob/ofi.hpp"

#include <utility>

namespace lob::ofi {

namespace {

constexpr std::uint64_t kSecond = 1'000'000'000;

double midpoint(const Quote& q) { return static_cast<double>(q.bid_price + q.ask_price) / 2.0; }

std::optional<Quote> read_quote(const OrderBook& book) {
    const auto bid = book.best_bid();
    const auto ask = book.best_ask();
    if (!bid || !ask || *bid >= *ask) return std::nullopt;
    return Quote{*bid, static_cast<Shares>(book.quantity_at(Side::Buy, *bid)), *ask,
                 static_cast<Shares>(book.quantity_at(Side::Sell, *ask))};
}

}  // namespace

Extractor::Extractor(std::string_view symbol, std::int64_t interval_seconds)
    : builder_(symbol),
      interval_seconds_(interval_seconds),
      row_count_(static_cast<std::size_t>((kClose - kOpen) / interval_seconds)) {
    builder_.set_listener([this](const sim::MarketEvent& event) { on_trade(event); });
}

void Extractor::on_message(std::span<const std::uint8_t> message) {
    if (message.size() < 11 || !builder_.is_ours(message)) {
        builder_.on_message(message);  // may be the directory entry for our stock
        return;
    }
    const std::uint64_t time = itch::read_be<6>(message.data() + 5);
    const std::uint64_t open = static_cast<std::uint64_t>(kOpen) * kSecond;
    const std::uint64_t length = static_cast<std::uint64_t>(interval_seconds_) * kSecond;
    if (time >= open) {
        const std::uint64_t interval = (time - open) / length;
        if (interval >= row_count_) {
            if (in_hours_) advance_to(row_count_);
            in_hours_ = false;
        } else if (rows_.size() <= row_count_) {
            advance_to(static_cast<std::size_t>(interval));
            in_hours_ = true;
        }
    }
    builder_.on_message(message);
    // Reading the book only after the whole message is what makes a Replace one
    // update, although BookBuilder applies it as a cancel and then an add.
    on_quote(read_quote(builder_.book()));
}

std::vector<Row> Extractor::finish() {
    advance_to(row_count_);
    return std::move(rows_);
}

// Closes finished rows and opens new ones, so that quiet intervals get a row too.
void Extractor::advance_to(std::size_t interval) {
    while (rows_.size() <= interval) {
        if (!rows_.empty()) end_row();
        if (rows_.size() == row_count_) {
            in_hours_ = false;
            row_count_ = 0;  // the day is over: later calls do nothing
            return;
        }
        begin_row();
    }
}

void Extractor::begin_row() {
    Row row;
    row.start = kOpen + static_cast<std::int64_t>(rows_.size()) * interval_seconds_;
    row.mid_start = last_mid_;
    row.bad = !quote_.has_value();
    rows_.push_back(row);
}

void Extractor::end_row() {
    Row& row = rows_.back();
    row.mid_end = last_mid_;
    if (!quote_) return;
    row.spread_end = quote_->ask_price - quote_->bid_price;
    row.bid_qty_end = quote_->bid_qty;
    row.ask_qty_end = quote_->ask_qty;
}

void Extractor::on_trade(const sim::MarketEvent& event) {
    if (!in_hours_ || event.kind != sim::EventKind::Execute) return;
    // `side` is the resting order's: when a resting sell trades, someone bought.
    const Shares qty = static_cast<Shares>(event.qty);
    rows_.back().trade_imbalance += event.side == Side::Sell ? qty : -qty;
    rows_.back().volume += qty;
}

void Extractor::on_quote(const std::optional<Quote>& now) {
    const std::optional<Quote> before = std::exchange(quote_, now);
    if (now) last_mid_ = midpoint(*now);
    if (!in_hours_) return;
    Row& row = rows_.back();
    if (!now || !before) {
        row.bad = true;
        return;
    }
    if (*now == *before) return;  // the change was deeper in the book
    const Shares e = contribution(*before, *now);
    row.ofi += e;
    if (!price_changed(*before, *now)) row.ofi_same_price += e;
    add_depth(*before, *now, row.depth);
    ++row.updates;
    row.queue_sum += now->bid_qty + now->ask_qty;
}

}  // namespace lob::ofi
