#pragma once

#include "concepts.hpp"
#include "oracle_book.hpp"
#include "validator.hpp"
#include <bitset>
#include <cinttypes>
#include <cstdint>
#include <ranges>

/*
 * How will we perform the differential check?
 * - Make every book have a function to report all of its order reference numbers
 *   - Then, every order in the oracle against every order in the checked, and every order in the checked in the order
 * (set equality)
 * - Make every book have a function to report all of it's locators
 *   - Ensure set equality on the locators
 *   - For every locator check that the price maps are equivalent for every locator
 */

static_assert(EventSink<DiffValidator<OracleBook>>, "The differential validator must satisfy the Event Sink concept");

template <InspectableBook B> void DiffValidator<B>::diff_check([[maybe_unused]] uint16_t loc) {
#ifndef NDEBUG
    const auto oracle_refs = oracle_.get_refs();
    const auto book_refs = book_.get_refs();
    INVARIANT_MSG(oracle_refs.size() == book_refs.size(),
                  "Order count mismatch (event loc=%u, oracle=%zu, candidate=%zu)", loc, oracle_refs.size(),
                  book_refs.size());

    for (uint64_t ref : oracle_refs) {
        INVARIANT_MSG(book_.contains_order(ref), "Candidate missing order (event loc=%u, ref=%" PRIu64 ")", loc, ref);

        const auto oracle_side = oracle_.get_order_side(ref);
        const auto book_side = book_.get_order_side(ref);
        INVARIANT_MSG(oracle_side == book_side,
                      "Order side mismatch (event loc=%u, ref=%" PRIu64 ", oracle=%c, candidate=%c)", loc, ref,
                      oracle_side, book_side);

        const auto oracle_price = oracle_.get_order_price(ref);
        const auto book_price = book_.get_order_price(ref);
        INVARIANT_MSG(oracle_price == book_price,
                      "Order price mismatch (event loc=%u, ref=%" PRIu64 ", oracle=%u, candidate=%u)", loc, ref,
                      oracle_price, book_price);

        const auto oracle_qty = oracle_.get_order_qty(ref);
        const auto book_qty = book_.get_order_qty(ref);
        INVARIANT_MSG(oracle_qty == book_qty,
                      "Order quantity mismatch (event loc=%u, ref=%" PRIu64 ", oracle=%u, candidate=%u)", loc, ref,
                      oracle_qty, book_qty);
    }

    const auto oracle_locs = oracle_.get_locs();
    const auto book_locs = book_.get_locs();
    INVARIANT_MSG(oracle_locs.size() == book_locs.size(),
                  "Symbol count mismatch (event loc=%u, oracle=%zu, candidate=%zu)", loc, oracle_locs.size(),
                  book_locs.size());

    std::bitset<UINT16_MAX + 1> candidate_locs;
    for (uint16_t symbol : book_locs)
        candidate_locs.set(symbol);

    const auto check_levels = [loc](uint16_t symbol, const char *side, const auto &expected, const auto &actual) {
        INVARIANT_MSG(expected.size() == actual.size(),
                      "%s level count mismatch (event loc=%u, loc=%u, oracle=%zu, candidate=%zu)", side, loc, symbol,
                      expected.size(), actual.size());
        for (const auto &[o_pair, b_pair] : std::views::zip(expected, actual)) {
            const auto &[o_price, o_qty] = o_pair;
            const auto &[b_price, b_qty] = b_pair;
            INVARIANT_MSG(o_price == b_price && o_qty == b_qty,
                          "%s level mismatch (event loc=%u, loc=%u, oracle price=%u qty=%" PRIu64
                          ", candidate price=%u qty=%" PRIu64 ")",
                          side, loc, symbol, o_price, o_qty, b_price, b_qty);
        }
    };
    for (uint16_t symbol : oracle_locs) {
        INVARIANT_MSG(candidate_locs.test(symbol), "Candidate missing symbol (event loc=%u, loc=%u)", loc, symbol);
        check_levels(symbol, "Ask", oracle_.get_ask_levels(symbol), book_.get_ask_levels(symbol));
        check_levels(symbol, "Bid", oracle_.get_bid_levels(symbol), book_.get_bid_levels(symbol));
    }
#endif
}

template <InspectableBook B> void DiffValidator<B>::register_symbol([[maybe_unused]] uint64_t ts, uint16_t loc) {
    oracle_.register_symbol(loc);
    book_.register_symbol(loc);
    diff_check(loc);
}

template <InspectableBook B> bool DiffValidator<B>::is_registered(uint16_t loc) const {
    const bool registered = oracle_.is_registered(loc);
#ifndef NDEBUG
    const bool candidate_registered = book_.is_registered(loc);
    INVARIANT_MSG(registered == candidate_registered, "Registration mismatch (loc=%u, oracle=%d, candidate=%d)", loc,
                  registered, candidate_registered);
#endif
    return registered;
}

template <InspectableBook B>
void DiffValidator<B>::on_add([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, char side, uint32_t price,
                              uint32_t qty) {
    oracle_.add_order(ref, loc, side, price, qty);
    book_.add_order(ref, loc, side, price, qty);
    diff_check(loc);
}

template <InspectableBook B>
void DiffValidator<B>::on_execute([[maybe_unused]] uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    oracle_.execute_order(ref, loc, qty);
    book_.execute_order(ref, loc, qty);
    diff_check(loc);
}

template <InspectableBook B>
void DiffValidator<B>::on_execute_with_price(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty,
                                             [[maybe_unused]] uint32_t exec_price, [[maybe_unused]] bool printable) {
    on_execute(ts, ref, loc, qty);
}

template <InspectableBook B> void DiffValidator<B>::on_cancel(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty) {
    on_execute(ts, ref, loc, qty);
}

template <InspectableBook B>
void DiffValidator<B>::on_replace([[maybe_unused]] uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc,
                                  uint32_t price, uint32_t qty) {
    oracle_.replace_order(ref, new_ref, loc, price, qty);
    book_.replace_order(ref, new_ref, loc, price, qty);
    diff_check(loc);
}

template <InspectableBook B>
void DiffValidator<B>::on_delete([[maybe_unused]] uint64_t ts, uint16_t loc, uint64_t ref) {
    oracle_.delete_order(loc, ref);
    book_.delete_order(loc, ref);
    diff_check(loc);
}

// Non-displayed trades don't touch the book
template <InspectableBook B>
void DiffValidator<B>::on_trade([[maybe_unused]] uint64_t ts, [[maybe_unused]] uint16_t loc,
                                [[maybe_unused]] uint32_t price, [[maybe_unused]] uint32_t qty) {}

template <InspectableBook B>
void DiffValidator<B>::on_action([[maybe_unused]] uint64_t ts, [[maybe_unused]] uint16_t loc,
                                 [[maybe_unused]] char trading_state) {}
