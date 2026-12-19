#pragma once

#include <concepts>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <vector>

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

template <typename F>
concept Feature = requires(F &f, const F &cf) {
    typename F::value_type;
    typename F::sources;
    f.eval();
    { cf.get() } -> std::convertible_to<const typename F::value_type>;
    { cf.dependencies() } -> std::same_as<std::span<const uint16_t>>;
};

template <typename F>
concept HasHandler = Feature<F> && requires(F &f) { f.handler(); };

template <typename L>
concept FeatureLayer = EventSink<L> && requires(L &l) {
    l.order_book;
    // will have stuff like add to plan, etc. as well
};

template <typename... Ts> struct type_list {};
