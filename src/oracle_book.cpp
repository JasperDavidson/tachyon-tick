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

#include "oracle_book.hpp"
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <vector>

// SymbolInfo

std::optional<uint32_t> SymbolInfo::get_best_bid() const {
    if (bid_levels_.empty())
        return std::nullopt;
    return bid_levels_.rbegin()->first;
}

std::optional<uint32_t> SymbolInfo::get_best_ask() const {
    if (ask_levels_.empty())
        return std::nullopt;
    return ask_levels_.begin()->first;
}

std::optional<uint64_t> SymbolInfo::get_bid_level_size(uint32_t price) const {
    auto price_it = bid_levels_.find(price);
    if (price_it == bid_levels_.end())
        return std::nullopt;
    return price_it->second;
}

std::optional<uint64_t> SymbolInfo::get_ask_level_size(uint32_t price) const {
    auto price_it = ask_levels_.find(price);
    if (price_it == ask_levels_.end())
        return std::nullopt;
    return price_it->second;
}

void SymbolInfo::update_side(Side side, uint32_t price, int64_t delta) {
    auto &levels = side == Side::Bid ? bid_levels_ : ask_levels_;
    if (delta >= 0) {
        if (delta > 0)
            levels[price] += static_cast<uint64_t>(delta);
        return;
    }

    auto level = levels.find(price);
    // Negate in unsigned arithmetic so INT64_MIN is safe.
    const uint64_t decrement = -static_cast<uint64_t>(delta);
    if (level == levels.end() || level->second < decrement)
        throw std::underflow_error("Price level quantity underflow");

    level->second -= decrement;
    if (level->second == 0)
        levels.erase(level);
}

// OracleBook

void OracleBook::register_symbol(uint16_t loc) { symbol_map_.try_emplace(loc); }
bool OracleBook::is_registered(uint16_t loc) const { return symbol_map_.contains(loc); };

void OracleBook::add_order(uint64_t order_ref, uint16_t loc, char side, uint32_t price, uint32_t qty) {
    insert_order(order_ref, loc, side == 'B' ? Side::Bid : Side::Ask, price, qty);
}

void OracleBook::insert_order(uint64_t order_ref, uint16_t loc, Side side, uint32_t price, uint32_t qty) {
    SymbolInfo &order_sym = symbol_map_.at(loc);
    order_sym.update_side(side, price, qty);

    order_map_.try_emplace(order_ref, side, price, qty);
}

void OracleBook::execute_order(uint64_t order_ref, uint16_t loc, uint32_t exec_qty) {
    Order &updated_order = order_map_.at(order_ref);
    if (exec_qty > updated_order.qty)
        throw std::underflow_error("Execution exceeds remaining order quantity");
    if (updated_order.qty == exec_qty) {
        delete_order(loc, order_ref);
        return;
    }
    SymbolInfo &order_sym = symbol_map_.at(loc);

    order_sym.update_side(updated_order.side, updated_order.price, -static_cast<int64_t>(exec_qty));
    updated_order.qty -= exec_qty;
}

void OracleBook::replace_order(uint64_t old_ref, uint64_t new_ref, uint16_t loc, uint32_t new_price, uint32_t new_qty) {
    Order &rep_order = order_map_.at(old_ref);
    insert_order(new_ref, loc, rep_order.side, new_price, new_qty);
    delete_order(loc, old_ref);
}

void OracleBook::delete_order(uint16_t loc, uint64_t order_ref) {
    Order &del_order = order_map_.at(order_ref);
    SymbolInfo &order_sym = symbol_map_.at(loc);

    order_sym.update_side(del_order.side, del_order.price, -static_cast<int64_t>(del_order.qty));
    order_map_.erase(order_ref);
}

std::optional<uint32_t> OracleBook::get_best_bid(uint16_t loc) const {
    const SymbolInfo &sym_info = symbol_map_.at(loc);
    return sym_info.get_best_bid();
}

std::optional<uint32_t> OracleBook::get_best_ask(uint16_t loc) const {
    const SymbolInfo &sym_info = symbol_map_.at(loc);
    return sym_info.get_best_ask();
}

TopOfBook OracleBook::get_top_of_book(uint16_t loc) const {
    const SymbolInfo &sym_info = symbol_map_.at(loc);
    const std::map<uint32_t, uint64_t> &bids = sym_info.get_bid_levels();
    const std::map<uint32_t, uint64_t> &asks = sym_info.get_ask_levels();

    TopOfBook tob;
    if (!bids.empty()) {
        tob.bid_price = bids.rbegin()->first;
        tob.bid_qty = bids.rbegin()->second;
    }
    if (!asks.empty()) {
        tob.ask_price = asks.begin()->first;
        tob.ask_qty = asks.begin()->second;
    }
    return tob;
}

std::vector<uint64_t> OracleBook::get_refs() const {
    std::vector<uint64_t> order_refs;
    order_refs.reserve(order_map_.size());

    for (const auto &[ref, order] : order_map_)
        order_refs.push_back(ref);

    return order_refs;
}

std::vector<uint16_t> OracleBook::get_locs() const {
    std::vector<uint16_t> locs;
    locs.reserve(symbol_map_.size());

    for (const auto &[loc, symbol] : symbol_map_)
        locs.push_back(loc);

    return locs;
}

const std::map<uint32_t, uint64_t> &OracleBook::get_bid_levels(uint16_t loc) const {
    const auto &sym_info = symbol_map_.at(loc);
    return sym_info.get_bid_levels();
}

const std::map<uint32_t, uint64_t> &OracleBook::get_ask_levels(uint16_t loc) const {
    const auto &sym_info = symbol_map_.at(loc);
    return sym_info.get_ask_levels();
}
