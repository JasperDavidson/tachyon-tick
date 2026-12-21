#pragma once

#include "concepts.hpp"
#include "node.hpp"
#include "oracle_book.hpp"
#include "types.hpp"
#include <cstdint>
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
            mid_ = std::nullopt;
        } else {
            mid_ = (uint64_t{best_bid_opt.value()} + best_ask_opt.value()) / 2;
        }
    }

    value_type get() const { return mid_; }
    uint16_t loc() const { return loc_; }

  private:
    const OracleBook &book_;
    uint16_t loc_;
    value_type mid_;
};

static_assert(HasValue<Mid>, "Mid must satisfy the HasValue concept");
