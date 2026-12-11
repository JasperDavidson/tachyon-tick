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
    std::optional<uint32_t> get_best_bid() {
        if (bid_levels.empty())
            return std::nullopt;
        return bid_levels.rbegin()->first;
    }
    std::optional<uint32_t> get_best_ask() {
        if (ask_levels.empty())
            return std::nullopt;
        return ask_levels.begin()->first;
    }

    std::optional<uint64_t> get_bid_level_size(uint32_t price) {
        auto price_it = bid_levels.find(price);
        if (price_it == bid_levels.end())
            return std::nullopt;
        return price_it->second;
    }
    std::optional<uint64_t> get_ask_level_size(uint32_t price) {
        auto price_it = ask_levels.find(price);
        if (price_it == ask_levels.end())
            return std::nullopt;
        return price_it->second;
    }

    void update_side(Side side, uint32_t price, int64_t delta) {
        auto &levels = side == Side::Bid ? bid_levels : ask_levels;
        levels[price] += delta;

        if (levels[price] == 0)
            levels.erase(price);
    }

  private:
    std::map<uint32_t, uint64_t> bid_levels; // <price, qty>
    std::map<uint32_t, uint64_t> ask_levels;
};

class OrderBook {
  public:
    void register_symbol(uint16_t stock) { symbol_map.try_emplace(stock); }

    void add_order(uint64_t order_ref, uint16_t stock, Side side, uint32_t price, uint32_t qty) {
        SymbolInfo &order_sym = symbol_map.at(stock);
        order_sym.update_side(side, price, qty);

        order_map.try_emplace(order_ref, side, price, qty);
    }

    void delete_order(uint64_t order_ref, uint16_t stock) {
        Order &del_order = order_map.at(order_ref);
        SymbolInfo &order_sym = symbol_map.at(stock);

        order_sym.update_side(del_order.side, del_order.price, -static_cast<int64_t>(del_order.qty));
        order_map.erase(order_ref);
    }

    void update_order(uint64_t order_ref, uint16_t stock, uint32_t exec_qty) {
        Order &updated_order = order_map.at(order_ref);
        if (updated_order.qty == exec_qty) {
            delete_order(order_ref, stock);
            return;
        }
        SymbolInfo &order_sym = symbol_map.at(stock);

        order_sym.update_side(updated_order.side, updated_order.price, -static_cast<int64_t>(exec_qty));
        updated_order.qty -= exec_qty;
    }

  private:
    std::unordered_map<uint64_t, Order> order_map;
    std::unordered_map<uint16_t, SymbolInfo> symbol_map;
};
