#include <cassert>
#include <cstdint>
#include <string>

#include "validator.hpp"

/*
How will we check our two core invariants?

1. Uncrossed-book Invariant
- Here we want to check that the best bid is always greater than the best ask UNLESS we are within a halt stall window
- When do we need to check this? After any of them run => Implement a separate function they call that does the check
- Keep track of last resume time, and skip the check if within stall window
- The check needs to be done per every valid symbol since individual symbols can be halted of course

2. Correct-matching Invariant
- In on_execute ensure that we're always matching against the top
- We can guard against (1) and (2) with the same wait since they share the same stall window
*/

static_assert(EventSink<OracleValidator>, "The oracle validator must satisfy the Event Sink concept");

void OracleValidator::uncrossed_invariant_check(uint64_t ts, [[maybe_unused]] const char *caller, uint16_t loc) {
    const auto &loc_activity = activity_map[loc];
    if (loc_activity.trading && loc_activity.last_resumed + 10000000 < ts) {
        [[maybe_unused]] auto bid = oracle.get_best_bid(loc);
        [[maybe_unused]] auto ask = oracle.get_best_ask(loc);

        INVARIANT_MSG(!bid || !ask || *bid < *ask, "Uncrossed-book invariant violated after %s (bid=%u, ask=%u)",
                      caller, *bid, *ask);
    }
}

void OracleValidator::matching_invariant_check(uint64_t ts, uint64_t ref, uint16_t loc) {
    const auto &loc_activity = activity_map[loc];
    if (loc_activity.trading && loc_activity.last_resumed + 10000000 < ts) {
        const Order &order = oracle.get_order(ref);
        [[maybe_unused]] const auto best =
            order.side == Side::Bid ? oracle.get_best_bid(loc) : oracle.get_best_ask(loc);
        INVARIANT_MSG(best == order.price, "Correct-matching invariant violated before execute_order (loc=%u)", loc);
    }
}

void OracleValidator::register_symbol([[maybe_unused]] uint64_t ts, uint16_t loc) {
    oracle.register_symbol(loc);
    activity_map.try_emplace(loc, SymbolActivity{true, ts});
}

bool OracleValidator::is_registered(uint16_t loc) const { return oracle.is_registered(loc); }

void OracleValidator::on_add(uint64_t ts, uint64_t ref, uint16_t loc, char side, uint32_t price, uint32_t qty) {
    oracle.add_order(ref, loc, side, price, qty);
    uncrossed_invariant_check(ts, "add_order", loc);
}

void OracleValidator::on_execute(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    matching_invariant_check(ts, ref, loc);
    oracle.execute_order(ref, loc, qty);
}

void OracleValidator::on_execute_with_price([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty,
                                            [[maybe_unused]] uint32_t exec_price, [[maybe_unused]] bool printable) {
    // Auction fills can arrive out of price priority. Reduce the resting order at its own price.
    oracle.execute_order(ref, loc, qty);
}

void OracleValidator::on_cancel([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    oracle.execute_order(ref, loc, qty);
}

void OracleValidator::on_replace(uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc, uint32_t price,
                                 uint32_t qty) {
    oracle.replace_order(ref, new_ref, loc, price, qty);
    uncrossed_invariant_check(ts, "replace_order", loc);
}

void OracleValidator::on_delete([[maybe_unused]] uint64_t ts, uint16_t loc, uint64_t ref) {
    oracle.delete_order(loc, ref);
}

void OracleValidator::on_action(uint64_t ts, uint16_t loc, char trading_state) {
    if (trading_state == 'T') {
        if (!activity_map[loc].trading)
            activity_map[loc] = SymbolActivity{true, ts};
    } else { // some sort of halt (halt, pause, quotations, etc.) -> auction
        activity_map[loc].trading = false;
    }
}
