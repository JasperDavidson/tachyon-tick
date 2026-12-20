#pragma once

#include "concepts.hpp"
#include "oracle_book.hpp"
#include "types.hpp"
#include <cstdint>
#include <optional>

// Note that copy and move construction/assignment is deleted to ensure only feature references are passed

struct FeatureBase {
  public:
    FeatureId id() const { return id_; }

    FeatureBase() = default;
    FeatureBase(const FeatureBase &) = delete;
    FeatureBase &operator=(const FeatureBase &) = delete;

  private:
    FeatureId id_ = 0;
    friend class FeatureLayer;
};

struct Mid : FeatureBase {
  public:
    using value_type = std::optional<uint64_t>;
    using sources = type_list<OracleBook>;

    Mid(const OracleBook &book, uint16_t loc) : book_(book), loc_(loc) {};

    // Lazy: the value is computed from the book on get(), so there's nothing to do per event
    value_type get() const {
        std::optional<uint32_t> best_bid_opt = book_.get_best_bid(loc_);
        std::optional<uint32_t> best_ask_opt = book_.get_best_ask(loc_);

        if (!best_bid_opt.has_value() || !best_ask_opt.has_value()) {
            return std::nullopt;
        }
        uint64_t sum = uint64_t{best_bid_opt.value()} + best_ask_opt.value();
        return sum / 2;
    }

  private:
    const OracleBook &book_;
    uint16_t loc_;
};

static_assert(FeatureNode<Mid>, "Mid must satisfy the FeatureNode concept");
