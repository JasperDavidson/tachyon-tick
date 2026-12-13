#pragma once

#include <concepts>
#include <cstdint>
#include <optional>

template <typename S>
concept EventSink = requires(S s, uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc, char side, uint32_t price,
                             uint32_t qty, char trading_state) {
    { s.register_symbol(ts, loc) } -> std::same_as<void>;
    { s.is_registered(loc) } -> std::same_as<bool>;

    s.on_add(ts, ref, loc, side, price, qty);
    s.on_execute(ts, ref, loc, qty);
    s.on_cancel(ts, ref, loc, qty);
    s.on_replace(ts, ref, new_ref, loc, price, qty);
    s.on_delete(ts, loc, ref);

    s.on_action(ts, loc, trading_state);
};

template <typename B>
concept Book = requires(B b, uint64_t ref, uint64_t new_ref, uint16_t loc, char side, uint32_t price, uint32_t qty) {
    b.add_order(ref, loc, side, price, qty);
    b.execute_order(ref, loc, qty);
    b.replace_order(ref, new_ref, loc, price, qty);
    b.delete_order(loc, ref);

    { b.get_best_bid(loc) } -> std::same_as<std::optional<uint32_t>>;
    { b.get_best_ask(loc) } -> std::same_as<std::optional<uint32_t>>;
};
