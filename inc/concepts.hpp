#pragma once

#include <concepts>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <vector>

#include "types.hpp"

template <typename S>
concept EventSink = requires(S &s, const S &cs, uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc, char side,
                             uint32_t price, uint32_t qty, bool printable, char trading_state) {
    { s.register_symbol(ts, loc) } -> std::same_as<void>;
    { cs.is_registered(loc) } -> std::same_as<bool>;

    s.on_add(ts, ref, loc, side, price, qty);
    s.on_execute(ts, ref, loc, qty);
    s.on_execute_with_price(ts, ref, loc, qty, price, printable);
    s.on_cancel(ts, ref, loc, qty);
    s.on_replace(ts, ref, new_ref, loc, price, qty);
    s.on_delete(ts, loc, ref);
    s.on_trade(ts, loc, price, qty);

    s.on_action(ts, loc, trading_state);
};

template <typename B>
concept Book =
    requires(B &b, const B &cb, uint64_t ref, uint64_t new_ref, uint16_t loc, char side, uint32_t price, uint32_t qty) {
        b.register_symbol(loc);
        { cb.is_registered(loc) } -> std::same_as<bool>;

        b.add_order(ref, loc, side, price, qty);
        b.execute_order(ref, loc, qty);
        b.replace_order(ref, new_ref, loc, price, qty);
        b.delete_order(loc, ref);

        { cb.get_best_bid(loc) } -> std::same_as<std::optional<uint32_t>>;
        { cb.get_best_ask(loc) } -> std::same_as<std::optional<uint32_t>>;
    };

template <typename B>
concept InspectableBook = Book<B> && requires(const B &b, uint64_t ref, uint16_t loc) {
    { b.get_refs() } -> std::same_as<std::vector<uint64_t>>;
    { b.get_locs() } -> std::same_as<std::vector<uint16_t>>;
    { b.contains_order(ref) } -> std::same_as<bool>;
    { b.get_order_side(ref) } -> std::same_as<char>;
    { b.get_order_price(ref) } -> std::same_as<uint32_t>;
    { b.get_order_qty(ref) } -> std::same_as<uint32_t>;
    { b.get_bid_levels(loc) } -> std::same_as<const std::map<uint32_t, uint64_t> &>;
    { b.get_ask_levels(loc) } -> std::same_as<const std::map<uint32_t, uint64_t> &>;
};

template <typename N>
concept PlanNode = requires(const N &cn) {
    typename N::resources;
    { cn.id() } -> std::same_as<NodeId>;
};

// Nodes that produce a value for dependents: eval() caches it, get() returns the cache
template <typename N>
concept HasValue = PlanNode<N> && requires(N &n, const N &cn) {
    typename N::value_type;
    n.eval();
    { cn.get() } -> std::convertible_to<const typename N::value_type>;
};

template <typename N>
concept HasHandler = PlanNode<N> && requires(N &n) { n.handler(); };

// Nodes with a handler() list the plans it runs on for loc(); FeatureLayer::make registers them
template <typename N>
concept DeclaresPlans = PlanNode<N> && requires(const N &cn) {
    { *std::begin(N::plans) } -> std::convertible_to<PlanId>;
    { cn.loc() } -> std::same_as<uint16_t>;
};
