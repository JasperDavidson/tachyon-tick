#pragma once

#include <cstdint>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "event_data.hpp"
#include "feature_layer.hpp"
#include "types.hpp"

template <typename... Rs>
template <PlanNode N, typename... Args>
N &FeatureLayer<Rs...>::make(Args &&...args) {
    return make_impl<N>(typename N::resources{}, std::forward<Args>(args)...);
}

template <typename... Rs>
template <PlanNode N, typename... Args>
N &FeatureLayer<Rs...>::emplace(Args &&...args) {
    static_assert(std::is_trivially_destructible_v<N>);
    static_assert(HasHandler<N> == DeclaresPlans<N>, "A node needs both handler() and plans/loc(), or neither");

    std::vector<NodeId> deps;
    auto record = [&](const auto &a) {
        using A = std::remove_cvref_t<decltype(a)>;
        if constexpr (PlanNode<A>) {
            // Dependents read their dependencies through get(), so a dependency without a value is a wiring bug
            static_assert(HasValue<A>, "A node can only depend on nodes that have a value (eval/get)");
            deps.push_back(a.id());
        }
    };

    (record(args), ...);

    void *node_addr = arena_.allocate(sizeof(N), alignof(N));
    N *n = std::construct_at(static_cast<N *>(node_addr), std::forward<Args>(args)...);

    n->id_ = next_id_++;
    planner_.register_node(*n, std::move(deps));
    if constexpr (HasHandler<N>) {
        for (PlanId plan : N::plans)
            planner_.register_to_plan(plan, n->loc(), n->id());
    }
    return *n;
}

template <typename... Rs>
template <PlanNode N, typename... Ss, typename... Args>
N &FeatureLayer<Rs...>::make_impl(type_list<Ss...>, Args &&...args) {
    return emplace<N>(resource<Ss>()..., std::forward<Args>(args)...);
}

template <typename... Rs> template <typename S> auto &FeatureLayer<Rs...>::resource() {
    // ClockInfo is owned by the caller and shared with the parser, so it isn't in resources_
    if constexpr (std::is_same_v<S, ClockInfo>)
        return clock_info_;
    else if constexpr (std::is_same_v<S, RecordSink>)
        return recording_buffer_;
    else if constexpr (std::is_same_v<S, EventData>)
        return event_;
    else
        return std::get<S>(resources_);
}

template <typename... Rs> void FeatureLayer<Rs...>::capture_event(uint16_t loc, EventData event) {
    event_ = event;
    event_.prev_tob = book().get_top_of_book(loc);
}

template <typename... Rs>
void FeatureLayer<Rs...>::capture_removal(PlanId type, uint16_t loc, uint64_t ref, uint32_t qty, bool printable) {
    const Order &order = book().get_order(ref);
    capture_event(loc, {.type = type, .side = order.side, .price = order.price, .qty = qty, .printable = printable});
}

template <typename... Rs> void FeatureLayer<Rs...>::run_plans(PlanId type, uint16_t loc) {
    if (!planner_.has_any_plan(loc))
        return;

    planner_.run_plan(type, loc);
    // Skips the book lookup for symbols nothing predicts on
    if (planner_.has_plan(PlanId::Prediction, loc) && book().get_top_of_book(loc) != event_.prev_tob)
        planner_.run_plan(PlanId::Prediction, loc);
}

template <typename... Rs> void FeatureLayer<Rs...>::build_plans() { planner_.create_plans(); }

template <typename... Rs>
void FeatureLayer<Rs...>::register_symbol([[maybe_unused]] uint64_t ts, uint16_t loc) {
    book().register_symbol(loc);
}

template <typename... Rs> bool FeatureLayer<Rs...>::is_registered(uint16_t loc) const {
    return book().is_registered(loc);
}

template <typename... Rs>
void FeatureLayer<Rs...>::on_add([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, char side, uint32_t price,
                                 uint32_t qty) {
    if (planner_.has_any_plan(loc))
        capture_event(loc, {.type = PlanId::Add,
                            .side = side == 'B' ? Side::Bid : Side::Ask,
                            .price = price,
                            .qty = qty});
    book().add_order(ref, loc, side, price, qty);
    run_plans(PlanId::Add, loc);
}

template <typename... Rs>
void FeatureLayer<Rs...>::on_execute([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    if (planner_.has_any_plan(loc))
        capture_removal(PlanId::Execute, loc, ref, qty);
    book().execute_order(ref, loc, qty);
    run_plans(PlanId::Execute, loc);
}

template <typename... Rs>
void FeatureLayer<Rs...>::on_execute_with_price([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc,
                                                uint32_t qty, [[maybe_unused]] uint32_t price, bool printable) {
    if (planner_.has_any_plan(loc))
        capture_removal(PlanId::ExecuteWithPrice, loc, ref, qty, printable);
    // Auction fills can arrive out of price priority; reduce the resting order at its own price
    book().execute_order(ref, loc, qty);
    run_plans(PlanId::ExecuteWithPrice, loc);
}

template <typename... Rs>
void FeatureLayer<Rs...>::on_cancel([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    if (planner_.has_any_plan(loc))
        capture_removal(PlanId::Cancel, loc, ref, qty);
    book().execute_order(ref, loc, qty);
    run_plans(PlanId::Cancel, loc);
}

template <typename... Rs>
void FeatureLayer<Rs...>::on_replace([[maybe_unused]] uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc,
                                     uint32_t price, uint32_t qty) {
    if (planner_.has_any_plan(loc)) {
        const Order &old = book().get_order(ref);
        capture_event(loc, {.type = PlanId::Replace,
                            .side = old.side,
                            .price = price,
                            .qty = qty,
                            .old_price = old.price,
                            .old_qty = old.qty});
    }
    book().replace_order(ref, new_ref, loc, price, qty);
    run_plans(PlanId::Replace, loc);
}

template <typename... Rs>
void FeatureLayer<Rs...>::on_delete([[maybe_unused]] uint64_t ts, uint16_t loc, uint64_t ref) {
    if (planner_.has_any_plan(loc))
        capture_removal(PlanId::Delete, loc, ref, book().get_order(ref).qty);
    book().delete_order(loc, ref);
    run_plans(PlanId::Delete, loc);
}

// Non-displayed trades don't touch the book, so this never reaches the Prediction plan
template <typename... Rs>
void FeatureLayer<Rs...>::on_trade([[maybe_unused]] uint64_t ts, uint16_t loc, uint32_t price, uint32_t qty) {
    if (!planner_.has_any_plan(loc))
        return;
    capture_event(loc, {.type = PlanId::Trade, .price = price, .qty = qty});
    planner_.run_plan(PlanId::Trade, loc);
}

// Trading-state changes don't touch the book and have no plan
template <typename... Rs>
void FeatureLayer<Rs...>::on_action([[maybe_unused]] uint64_t ts, [[maybe_unused]] uint16_t loc,
                                    [[maybe_unused]] char trading_state) {}
