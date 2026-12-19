#include "concepts.hpp"
#include "oracle_book.hpp"
#include <cstdint>
#include <vector>

struct Mid {
  public:
    using value_type = uint32_t;
    using sources = type_list<OracleBook>;

    OracleBook book;
    uint16_t loc;

    Mid(const OracleBook &book, uint16_t loc) : book(book), loc(loc) {};

    void eval() {
        std::optional<uint32_t> best_bid_opt = book.get_best_bid(loc);
        std::optional<uint32_t> best_ask_opt = book.get_best_ask(loc);

        uint32_t best_bid = best_bid_opt.has_value() ? best_bid_opt.value() : 0;
        uint32_t best_ask = best_ask_opt.has_value() ? best_ask_opt.value() : 0;

        mid = (best_bid + best_ask) / 2;
    };

    value_type get() const { return mid; }
    std::span<const uint16_t> dependencies() const { return std::span{depend_on}; };

  private:
    std::vector<uint16_t> depend_on;
    value_type mid;
};

static_assert(Feature<Mid>, "Mid must satisfy the Feature concept");
