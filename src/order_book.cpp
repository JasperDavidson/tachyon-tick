// Stage One: Impl naive order book
// We don't perform any matching ourselves, just update the book based on messages received
// What structure do we actually need?
// - Buy/Side levels (full book) for each signal
// -- Note that we receive the integer id at market start via stock directory messages -> capped at 2 byte int
// -- Don't want to store a full book inside the vec though since this may be sparse (not all possible active at once)
// so instead redirect to an index in a separate order book backing vector
// --- This has the additional benefit of making the rejection of symbols outside of our subset extremely cheap, since
// we only check the initial vector
//
// What should the naive book look like?
// - A simple start is maintaining a mapping from order reference id -> {side, price, qty, locate}
// -- We should also maintain some basic features the models will need (best bid/ask, size at a given price level, etc.)
// - Note that order reference numbers are unique, so we can maintain a global mapping
// -- Use a naive hashmap for now but, impl a mapping to dense ids in the future

#include "order_book.hpp"
#include <cstdint>

// SymbolInfo

std::optional<uint32_t> SymbolInfo::get_best_bid() {
    if (bid_levels.empty())
        return std::nullopt;
    return bid_levels.rbegin()->first;
}

std::optional<uint32_t> SymbolInfo::get_best_ask() {
    if (ask_levels.empty())
        return std::nullopt;
    return ask_levels.begin()->first;
}

std::optional<uint64_t> SymbolInfo::get_bid_level_size(uint32_t price) {
    auto price_it = bid_levels.find(price);
    if (price_it == bid_levels.end())
        return std::nullopt;
    return price_it->second;
}

std::optional<uint64_t> SymbolInfo::get_ask_level_size(uint32_t price) {
    auto price_it = ask_levels.find(price);
    if (price_it == ask_levels.end())
        return std::nullopt;
    return price_it->second;
}

void SymbolInfo::update_side(Side side, uint32_t price, int64_t delta) {
    auto &levels = side == Side::Bid ? bid_levels : ask_levels;
    levels[price] += delta;

    if (levels[price] == 0)
        levels.erase(price);
}

// OrderBook

void OrderBook::register_symbol(uint16_t stock) { symbol_map.try_emplace(stock); }
bool OrderBook::is_registered(uint16_t stock) { return symbol_map.contains(stock); };

void OrderBook::add_order(uint64_t order_ref, uint16_t stock, Side side, uint32_t price, uint32_t qty) {
    SymbolInfo &order_sym = symbol_map.at(stock);
    order_sym.update_side(side, price, qty);

    order_map.try_emplace(order_ref, side, price, qty);
}

void OrderBook::delete_order(uint64_t order_ref, uint16_t stock) {
    Order &del_order = order_map.at(order_ref);
    SymbolInfo &order_sym = symbol_map.at(stock);

    order_sym.update_side(del_order.side, del_order.price, -static_cast<int64_t>(del_order.qty));
    order_map.erase(order_ref);
}

void OrderBook::update_order(uint64_t order_ref, uint16_t stock, uint32_t exec_qty) {
    Order &updated_order = order_map.at(order_ref);
    if (updated_order.qty == exec_qty) {
        delete_order(order_ref, stock);
        return;
    }
    SymbolInfo &order_sym = symbol_map.at(stock);

    order_sym.update_side(updated_order.side, updated_order.price, -static_cast<int64_t>(exec_qty));
    updated_order.qty -= exec_qty;
}

void OrderBook::replace_order(uint16_t stock, uint64_t old_ref, uint64_t new_ref, uint32_t new_price,
                              uint32_t new_qty) {
    Order &rep_order = order_map.at(old_ref);
    add_order(new_ref, stock, rep_order.side, new_price, new_qty);
    delete_order(old_ref, stock);
}
