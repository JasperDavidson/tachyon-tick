#pragma once

#include "concepts.hpp"
#include "oracle_book.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <utility>

#ifdef NDEBUG
#define INVARIANT_MSG(cond, fmt, ...) ((void)0)
#else
#define INVARIANT_MSG(cond, fmt, ...)                                                                                  \
    do {                                                                                                               \
        if (__builtin_expect(!(cond), 0)) {                                                                            \
            std::fprintf(stderr, "Invariant failed (%s:%d): " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__);            \
            std::abort();                                                                                              \
        }                                                                                                              \
    } while (false)
#endif

// The oracle validator will replay the parsed messages and check the two core invariants

class OracleValidator {
  public:
    void register_symbol(uint64_t ts, uint16_t loc);
    bool is_registered(uint16_t loc) const;

    void on_add(uint64_t ts, uint64_t ref, uint16_t loc, char side, uint32_t price, uint32_t qty);
    void on_execute(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty);
    void on_execute_with_price(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty, uint32_t exec_price,
                               bool printable);
    void on_cancel(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty);
    void on_replace(uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc, uint32_t price, uint32_t qty);
    void on_delete(uint64_t ts, uint16_t loc, uint64_t ref);
    void on_trade(uint64_t ts, uint16_t loc, uint32_t price, uint32_t qty);
    void on_action(uint64_t ts, uint16_t loc, char trading_state);

  private:
    struct SymbolActivity {
        bool trading;
        uint64_t last_resumed;
    };

    std::unordered_map<uint32_t, SymbolActivity> activity_map_;
    OracleBook oracle_;

    void uncrossed_invariant_check(uint64_t ts, const char *caller, uint16_t loc);
    void matching_invariant_check(uint64_t ts, uint64_t ref, uint16_t loc);
};

// The differential validator will replay the parsed messages between both the oracle book and a constructed Book and
// check set equality

template <InspectableBook B> class DiffValidator {
  public:
    explicit DiffValidator(B &&book) : book_(std::move(book)) {}

    void diff_check(uint16_t loc);

    void register_symbol(uint64_t ts, uint16_t loc);
    bool is_registered(uint16_t loc) const;

    void on_add(uint64_t ts, uint64_t ref, uint16_t loc, char side, uint32_t price, uint32_t qty);
    void on_execute(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty);
    void on_execute_with_price(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty, uint32_t exec_price,
                               bool printable);
    void on_cancel(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty);
    void on_replace(uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc, uint32_t price, uint32_t qty);
    void on_delete(uint64_t ts, uint16_t loc, uint64_t ref);
    void on_trade(uint64_t ts, uint16_t loc, uint32_t price, uint32_t qty);
    void on_action(uint64_t ts, uint16_t loc, char trading_state);

  private:
    OracleBook oracle_;
    B book_;
};

#include "validator.tpp"
