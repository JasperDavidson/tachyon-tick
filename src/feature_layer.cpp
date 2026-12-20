#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "concepts.hpp"
#include "feature_layer.hpp"
#include "oracle_book.hpp"
#include "types.hpp"

void *Arena::allocate(std::size_t size, std::size_t align) {
    void *p = cur_;
    if (!std::align(align, size, p, left_)) { // doesn't fit in this block
        // NOTE: This currently wastes the current allocated block if the new feature is too large. Optimize to keep
        // behind the block that doesn't fit in the future
        std::size_t n = std::max(kBlock, size + align);
        blocks_.push_back(std::make_unique<std::byte[]>(n));
        cur_ = blocks_.back().get();
        left_ = n;
        p = cur_;
        std::align(align, size, p, left_);
    }
    cur_ = static_cast<std::byte *>(p) + size;
    left_ -= size;
    return p;
}

void FeatureLayer::register_to_plan(PlanId plan, uint16_t loc, FeatureId f_id) {
    planner_.register_to_plan(plan, loc, f_id);
}

void FeatureLayer::build_plans() { planner_.create_plans(); }

void FeatureLayer::register_symbol([[maybe_unused]] uint64_t ts, uint16_t loc) {
    std::get<OracleBook>(sources_).register_symbol(loc);
}

bool FeatureLayer::is_registered(uint16_t loc) const { return std::get<OracleBook>(sources_).is_registered(loc); }

void FeatureLayer::on_add([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, char side, uint32_t price,
                          uint32_t qty) {
    std::get<OracleBook>(sources_).add_order(ref, loc, side, price, qty);
    planner_.run_plan(PlanId::Add, loc);
}

void FeatureLayer::on_execute([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    std::get<OracleBook>(sources_).execute_order(ref, loc, qty);
    planner_.run_plan(PlanId::Execute, loc);
}

void FeatureLayer::on_execute_with_price([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty,
                                         [[maybe_unused]] uint32_t price, [[maybe_unused]] bool printable) {
    // Auction fills can arrive out of price priority; reduce the resting order at its own price
    std::get<OracleBook>(sources_).execute_order(ref, loc, qty);
    planner_.run_plan(PlanId::ExecuteWithPrice, loc);
}

void FeatureLayer::on_cancel([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    std::get<OracleBook>(sources_).execute_order(ref, loc, qty);
    planner_.run_plan(PlanId::Cancel, loc);
}

void FeatureLayer::on_replace([[maybe_unused]] uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc,
                              uint32_t price, uint32_t qty) {
    std::get<OracleBook>(sources_).replace_order(ref, new_ref, loc, price, qty);
    planner_.run_plan(PlanId::Replace, loc);
}

void FeatureLayer::on_delete([[maybe_unused]] uint64_t ts, uint16_t loc, uint64_t ref) {
    std::get<OracleBook>(sources_).delete_order(loc, ref);
    planner_.run_plan(PlanId::Delete, loc);
}

// Trading-state changes don't touch the book and have no plan
void FeatureLayer::on_action([[maybe_unused]] uint64_t ts, [[maybe_unused]] uint16_t loc,
                             [[maybe_unused]] char trading_state) {}

static_assert(EventSink<FeatureLayer>, "FeatureLayer must satisfy the Event Sink concept");
