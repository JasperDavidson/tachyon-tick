#pragma once

#include <cstdint>
#include <optional>

#include "oracle_book.hpp"
#include "types.hpp"

// The book event being processed, captured before the book applies it. Only valid while a plan is running, so nodes
// must not hold onto it between handler()/eval() calls. The event's timestamp is in ClockInfo
struct EventData {
    PlanId type = PlanId::Count;
    // Empty for Trade: ITCH reports every non-displayed trade as a buy, so its side carries no information
    std::optional<Side> side;
    // Executes/cancels/deletes: the resting order's price and the qty removed. Replace: the new order
    uint32_t price = 0;
    uint32_t qty = 0;
    // Replace only: the order being replaced
    uint32_t old_price = 0;
    uint32_t old_qty = 0;
    // False only for auction bookkeeping executions, whose volume is reported separately by the cross message
    bool printable = true;
    TopOfBook prev_tob;
};
