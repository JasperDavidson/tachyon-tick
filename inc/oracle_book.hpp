#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

#include "concepts.hpp"

enum class Side : uint8_t { Bid, Ask };

// Best price and resting qty on each side; an empty side has no price and qty 0
struct TopOfBook {
    std::optional<uint32_t> bid_price;
    uint64_t bid_qty = 0;
    std::optional<uint32_t> ask_price;
    uint64_t ask_qty = 0;

    bool operator==(const TopOfBook &) const = default;
};

struct Order {
    uint32_t price;
    uint32_t qty;
    Side side;

    explicit Order(Side side, uint32_t price, uint32_t qty) : price(price), qty(qty), side(side) {}
};

class SymbolInfo {
  public:
    std::optional<uint32_t> get_best_bid() const;
    std::optional<uint32_t> get_best_ask() const;

    std::optional<uint64_t> get_bid_level_size(uint32_t price) const;
    std::optional<uint64_t> get_ask_level_size(uint32_t price) const;

    void update_side(Side side, uint32_t price, int64_t delta);

    const std::map<uint32_t, uint64_t> &get_bid_levels() const { return bid_levels_; }
    const std::map<uint32_t, uint64_t> &get_ask_levels() const { return ask_levels_; }

  private:
    std::map<uint32_t, uint64_t> bid_levels_; // <price, qty>
    std::map<uint32_t, uint64_t> ask_levels_;
};

class OracleBook {
  public:
    void register_symbol(uint16_t loc);
    bool is_registered(uint16_t loc) const;

    void add_order(uint64_t order_ref, uint16_t loc, char side, uint32_t price, uint32_t qty);
    void execute_order(uint64_t order_ref, uint16_t loc, uint32_t exec_qty);
    void replace_order(uint64_t old_ref, uint64_t new_ref, uint16_t loc, uint32_t new_price, uint32_t new_qty);
    void delete_order(uint16_t loc, uint64_t order_ref);

    std::optional<uint32_t> get_best_bid(uint16_t loc) const;
    std::optional<uint32_t> get_best_ask(uint16_t loc) const;
    TopOfBook get_top_of_book(uint16_t loc) const;

    std::vector<uint64_t> get_refs() const;
    std::vector<uint16_t> get_locs() const;
    bool contains_order(uint64_t ref) const { return order_map_.contains(ref); }

    const Order &get_order(uint64_t ref) const { return order_map_.at(ref); }
    char get_order_side(uint64_t ref) const { return get_order(ref).side == Side::Bid ? 'B' : 'S'; }
    uint32_t get_order_price(uint64_t ref) const { return get_order(ref).price; }
    uint32_t get_order_qty(uint64_t ref) const { return get_order(ref).qty; }

    const std::map<uint32_t, uint64_t> &get_bid_levels(uint16_t loc) const;
    const std::map<uint32_t, uint64_t> &get_ask_levels(uint16_t loc) const;

  private:
    void insert_order(uint64_t order_ref, uint16_t loc, Side side, uint32_t price, uint32_t qty);

    std::unordered_map<uint64_t, Order> order_map_;
    std::unordered_map<uint16_t, SymbolInfo> symbol_map_;
};

static_assert(InspectableBook<OracleBook>, "Oracle must satisfy the Inspectable Book concept");
