#pragma once

#include "concepts.hpp"
#include "event_data.hpp"
#include "node.hpp"
#include "oracle_book.hpp"
#include "types.hpp"
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numbers>
#include <optional>

struct Mid : NodeBase {
  public:
    using value_type = std::optional<uint64_t>;
    using resources = type_list<OracleBook>;

    Mid(const OracleBook &book, uint16_t loc) : book_(book), loc_(loc) {};

    // Run by the plan only when a dependent (model, recorder, ...) needs the value; get() returns the cache
    void eval() {
        std::optional<uint32_t> best_bid_opt = book_.get_best_bid(loc_);
        std::optional<uint32_t> best_ask_opt = book_.get_best_ask(loc_);

        if (!best_bid_opt.has_value() || !best_ask_opt.has_value()) {
            mid2_ = std::nullopt;
        } else {
            mid2_ = uint64_t{best_bid_opt.value()} + best_ask_opt.value();
        }
    }

    value_type get() const { return mid2_; }
    uint16_t loc() const { return loc_; }

  private:
    const OracleBook &book_;
    uint16_t loc_;
    value_type mid2_;
};

static_assert(HasValue<Mid>, "Mid must satisfy the HasValue concept");

// Weighted mid minus mid, in price units. The weighted mid weights each side's price by the opposite side's qty, so
// the offset is positive when the bid is heavier
struct WeightedMidOffset : NodeBase {
  public:
    using value_type = std::optional<float>;
    using resources = type_list<OracleBook>;

    WeightedMidOffset(const OracleBook &book, uint16_t loc) : book_(book), loc_(loc) {}

    void eval() {
        const TopOfBook tob = book_.get_top_of_book(loc_);
        if (!tob.bid_price.has_value() || !tob.ask_price.has_value()) {
            offset_ = std::nullopt;
            return;
        }

        // (bid * ask_qty + ask * bid_qty) / (bid_qty + ask_qty) - (bid + ask) / 2 simplifies to half the spread times
        // the best-level imbalance, which avoids subtracting two nearly equal prices
        const double half_spread = (static_cast<double>(*tob.ask_price) - *tob.bid_price) / 2;
        const double bid_qty = static_cast<double>(tob.bid_qty);
        const double ask_qty = static_cast<double>(tob.ask_qty);
        offset_ = static_cast<float>(half_spread * (bid_qty - ask_qty) / (bid_qty + ask_qty));
    }

    value_type get() const { return offset_; }

  private:
    const OracleBook &book_;
    uint16_t loc_;
    value_type offset_;
};

static_assert(HasValue<WeightedMidOffset>, "WeightedMidOffset must satisfy the HasValue concept");

// Best ask minus best bid, in price units. Signed since the book can be crossed outside continuous trading
struct Spread : NodeBase {
  public:
    using value_type = std::optional<int64_t>;
    using resources = type_list<OracleBook>;

    Spread(const OracleBook &book, uint16_t loc) : book_(book), loc_(loc) {}

    void eval() {
        std::optional<uint32_t> best_bid_opt = book_.get_best_bid(loc_);
        std::optional<uint32_t> best_ask_opt = book_.get_best_ask(loc_);

        if (!best_bid_opt.has_value() || !best_ask_opt.has_value()) {
            spread_ = std::nullopt;
        } else {
            spread_ = int64_t{best_ask_opt.value()} - best_bid_opt.value();
        }
    }

    value_type get() const { return spread_; }

  private:
    const OracleBook &book_;
    uint16_t loc_;
    value_type spread_;
};

static_assert(HasValue<Spread>, "Spread must satisfy the HasValue concept");

// Exchange timestamp of the current message, in ns since midnight. As a float feature this rounds to ~4ms during
// market hours; the exact value is in each record's exchange_ts
struct TimeOfDay : NodeBase {
  public:
    using value_type = uint64_t;
    using resources = type_list<ClockInfo>;

    explicit TimeOfDay(const ClockInfo &clock_info) : clock_info_(clock_info) {}

    void eval() { ts_ = clock_info_.last_exchange_ts; }

    value_type get() const { return ts_; }

  private:
    const ClockInfo &clock_info_;
    value_type ts_ = 0;
};

static_assert(HasValue<TimeOfDay>, "TimeOfDay must satisfy the HasValue concept");

// (bid_qty - ask_qty) / (bid_qty + ask_qty) over the best `levels` occupied price levels on each side, in (-1, 1). A
// side with fewer levels contributes what it has
struct DepthImbalance : NodeBase {
  public:
    using value_type = std::optional<float>;
    using resources = type_list<OracleBook>;

    DepthImbalance(const OracleBook &book, uint16_t loc, std::size_t levels) : book_(book), loc_(loc), levels_(levels) {
        assert(levels > 0);
    }

    void eval() {
        const auto &bids = book_.get_bid_levels(loc_);
        const auto &asks = book_.get_ask_levels(loc_);
        if (bids.empty() || asks.empty()) {
            imbalance_ = std::nullopt;
            return;
        }

        const double bid_qty = static_cast<double>(sum_qty(bids.rbegin(), bids.rend()));
        const double ask_qty = static_cast<double>(sum_qty(asks.begin(), asks.end()));
        imbalance_ = static_cast<float>((bid_qty - ask_qty) / (bid_qty + ask_qty));
    }

    value_type get() const { return imbalance_; }

  private:
    template <typename It> uint64_t sum_qty(It it, It end) const {
        uint64_t total = 0;
        for (std::size_t i = 0; i < levels_ && it != end; ++i, ++it)
            total += it->second;
        return total;
    }

    const OracleBook &book_;
    uint16_t loc_;
    std::size_t levels_;
    value_type imbalance_;
};

static_assert(HasValue<DepthImbalance>, "DepthImbalance must satisfy the HasValue concept");

// Resting qty at the level-th best occupied price on one side (0 is the best). A level that doesn't exist has qty 0
struct LevelQty : NodeBase {
  public:
    using value_type = uint64_t;
    using resources = type_list<OracleBook>;

    LevelQty(const OracleBook &book, uint16_t loc, Side side, uint16_t level)
        : book_(book), loc_(loc), side_(side), level_(level) {}

    void eval() {
        if (side_ == Side::Bid) {
            const auto &bids = book_.get_bid_levels(loc_);
            qty_ = qty_at_level(bids.rbegin(), bids.rend());
        } else {
            const auto &asks = book_.get_ask_levels(loc_);
            qty_ = qty_at_level(asks.begin(), asks.end());
        }
    }

    value_type get() const { return qty_; }

  private:
    template <typename It> uint64_t qty_at_level(It it, It end) const {
        std::ranges::advance(it, level_, end);
        return it == end ? 0 : it->second;
    }

    const OracleBook &book_;
    uint16_t loc_;
    Side side_;
    uint16_t level_;
    value_type qty_ = 0;
};

static_assert(HasValue<LevelQty>, "LevelQty must satisfy the HasValue concept");

// Fraction of a value's weight left after elapsed_ns
inline double decay_factor(uint64_t elapsed_ns, std::chrono::nanoseconds half_life) {
    return std::exp2(-static_cast<double>(elapsed_ns) / static_cast<double>(half_life.count()));
}

// Sum whose terms each lose half their weight every half-life
class DecayedSum {
  public:
    explicit DecayedSum(std::chrono::nanoseconds half_life) : half_life_(half_life) { assert(half_life.count() > 0); }

    void add(uint64_t ts, double x) {
        sum_ = at(ts) + x;
        last_ts_ = ts;
    }

    double at(uint64_t ts) const { return sum_ * decay_factor(ts - last_ts_, half_life_); }

  private:
    std::chrono::nanoseconds half_life_;
    double sum_ = 0;
    uint64_t last_ts_ = 0;
};

// Mid minus its time-decayed average, in price units. While a side is empty there is no value and the average keeps
// decaying toward the last mid
struct MidEmaOffset : NodeBase {
  public:
    using value_type = std::optional<float>;
    using resources = type_list<ClockInfo>;
    // The mid can't move without a top-of-book change
    static constexpr std::array plans{PlanId::Prediction};

    MidEmaOffset(const ClockInfo &clock_info, const Mid &mid, std::chrono::nanoseconds half_life)
        : clock_info_(clock_info), mid_(mid), half_life_(half_life) {
        assert(half_life.count() > 0);
    }

    void handler() {
        const uint64_t now = clock_info_.last_exchange_ts;
        const std::optional<uint64_t> mid2 = mid_.get();

        // The elapsed time was spent at the previous mid, so that is what the average moves toward. Using the new mid
        // would absorb a move that follows a quiet period and hide it
        if (prev_mid2_.has_value())
            ema2_ = *prev_mid2_ + (ema2_ - *prev_mid2_) * decay_factor(now - last_ts_, half_life_);
        else if (mid2.has_value())
            ema2_ = static_cast<double>(*mid2);
        last_ts_ = now;

        if (mid2.has_value())
            prev_mid2_ = static_cast<double>(*mid2);
    }

    void eval() {
        const std::optional<uint64_t> mid2 = mid_.get();
        if (mid2.has_value())
            offset_ = static_cast<float>((static_cast<double>(*mid2) - ema2_) / 2);
        else
            offset_ = std::nullopt;
    }

    value_type get() const { return offset_; }
    uint16_t loc() const { return mid_.loc(); }

  private:
    const ClockInfo &clock_info_;
    const Mid &mid_;
    std::chrono::nanoseconds half_life_;
    // Both are twice the price, like Mid's value
    std::optional<double> prev_mid2_;
    double ema2_ = 0;
    uint64_t last_ts_ = 0;
    value_type offset_;
};

static_assert(HasValue<MidEmaOffset>, "MidEmaOffset must satisfy the HasValue concept");

// Best-level order flow imbalance (Cont, Kukanov, Stoikov) as a decayed sum, in shares. Positive means net buying
// pressure: qty joining the bid or leaving the ask
struct OrderFlowImbalance : NodeBase {
  public:
    using value_type = float;
    using resources = type_list<OracleBook, ClockInfo, EventData>;
    // Only top-of-book changes contribute
    static constexpr std::array plans{PlanId::Prediction};

    OrderFlowImbalance(const OracleBook &book, const ClockInfo &clock_info, const EventData &event, uint16_t loc,
                       std::chrono::nanoseconds half_life)
        : book_(book), clock_info_(clock_info), event_(event), loc_(loc), sum_(half_life) {}

    void handler() {
        const TopOfBook &prev = event_.prev_tob;
        const TopOfBook cur = book_.get_top_of_book(loc_);

        // An empty side counts as the worst possible price, so a side appearing or emptying adds or removes its qty
        constexpr uint32_t kNoAsk = std::numeric_limits<uint32_t>::max();
        const uint32_t prev_bid = prev.bid_price.value_or(0), cur_bid = cur.bid_price.value_or(0);
        const uint32_t prev_ask = prev.ask_price.value_or(kNoAsk), cur_ask = cur.ask_price.value_or(kNoAsk);

        double flow = 0;
        if (cur_bid >= prev_bid)
            flow += static_cast<double>(cur.bid_qty);
        if (cur_bid <= prev_bid)
            flow -= static_cast<double>(prev.bid_qty);
        if (cur_ask <= prev_ask)
            flow -= static_cast<double>(cur.ask_qty);
        if (cur_ask >= prev_ask)
            flow += static_cast<double>(prev.ask_qty);
        sum_.add(clock_info_.last_exchange_ts, flow);
    }

    void eval() { ofi_ = static_cast<float>(sum_.at(clock_info_.last_exchange_ts)); }

    value_type get() const { return ofi_; }
    uint16_t loc() const { return loc_; }

  private:
    const OracleBook &book_;
    const ClockInfo &clock_info_;
    const EventData &event_;
    uint16_t loc_;
    DecayedSum sum_;
    value_type ofi_ = 0;
};

static_assert(HasValue<OrderFlowImbalance>, "OrderFlowImbalance must satisfy the HasValue concept");

// Time-decayed rate of the given event types across the whole book, in events per second. Includes the current event
template <PlanId... Events> struct EventRate : NodeBase {
  public:
    using value_type = float;
    using resources = type_list<ClockInfo, EventData>;
    static constexpr std::array plans{Events...};

    EventRate(const ClockInfo &clock_info, const EventData &event, uint16_t loc, std::chrono::nanoseconds half_life)
        : clock_info_(clock_info), event_(event), loc_(loc), count_(half_life),
          // A steady r events/s settles at a decayed count of r * half_life / ln2
          per_second_(std::numbers::ln2 / std::chrono::duration<double>(half_life).count()) {}

    void handler() {
        if (event_.printable)
            count_.add(clock_info_.last_exchange_ts, 1);
    }

    void eval() { rate_ = static_cast<float>(count_.at(clock_info_.last_exchange_ts) * per_second_); }

    value_type get() const { return rate_; }
    uint16_t loc() const { return loc_; }

  private:
    const ClockInfo &clock_info_;
    const EventData &event_;
    uint16_t loc_;
    DecayedSum count_;
    double per_second_;
    value_type rate_ = 0;
};

using AddRate = EventRate<PlanId::Add>;
using CancelRate = EventRate<PlanId::Cancel, PlanId::Delete>;
using ReplaceRate = EventRate<PlanId::Replace>;
using TradeRate = EventRate<PlanId::Execute, PlanId::ExecuteWithPrice, PlanId::Trade>;

static_assert(HasValue<TradeRate>, "EventRate must satisfy the HasValue concept");
