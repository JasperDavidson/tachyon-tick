#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <unordered_map>

enum class Side : uint8_t { Bid, Ask };

struct Order {
    Side side;
    uint32_t price;
    uint32_t qty;

    explicit Order(Side side, uint32_t price, uint32_t qty) : side(side), price(price), qty(qty) {}
};

class SymbolInfo {
  public:
    std::optional<uint32_t> get_best_bid();
    std::optional<uint32_t> get_best_ask();

    std::optional<uint64_t> get_bid_level_size(uint32_t price);
    std::optional<uint64_t> get_ask_level_size(uint32_t price);

    void update_side(Side side, uint32_t price, int64_t delta);

  private:
    std::map<uint32_t, uint64_t> bid_levels; // <price, qty>
    std::map<uint32_t, uint64_t> ask_levels;
};

class OrderBook {
  public:
    void register_symbol(uint16_t stock);
    bool is_registered(uint16_t stock);

    void add_order(uint64_t order_ref, uint16_t stock, Side side, uint32_t price, uint32_t qty);
    void delete_order(uint64_t order_ref, uint16_t stock);
    void update_order(uint64_t order_ref, uint16_t stock, uint32_t exec_qty);
    void replace_order(uint16_t stock, uint64_t old_ref, uint64_t new_ref, uint32_t new_price, uint32_t new_qty);

  private:
    std::unordered_map<uint64_t, Order> order_map;
    std::unordered_map<uint16_t, SymbolInfo> symbol_map;
};
