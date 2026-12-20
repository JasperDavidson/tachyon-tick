#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <tuple>
#include <vector>

#include "concepts.hpp"
#include "oracle_book.hpp"
#include "planner.hpp"
#include "types.hpp"

class Arena {
    // Vector growing moves pointer addresses around, not underlying block addresses
    std::vector<std::unique_ptr<std::byte[]>> blocks_;
    std::byte *cur_ = nullptr;
    std::size_t left_ = 0;
    static constexpr std::size_t kBlock = 64 * 1024;

  public:
    void *allocate(std::size_t size, std::size_t align);
};

class FeatureLayer {
  public:
    template <FeatureNode F, typename... Args> F &make(Args &&...args);

    void register_to_plan(PlanId plan, uint16_t loc, FeatureId f_id);

    void build_plans();

    // EventSink interface
    void register_symbol(uint64_t ts, uint16_t loc);
    bool is_registered(uint16_t loc) const;

    void on_add(uint64_t ts, uint64_t ref, uint16_t loc, char side, uint32_t price, uint32_t qty);
    void on_execute(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty);
    void on_execute_with_price(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty, uint32_t price, bool printable);
    void on_cancel(uint64_t ts, uint64_t ref, uint16_t loc, uint32_t qty);
    void on_replace(uint64_t ts, uint64_t ref, uint64_t new_ref, uint16_t loc, uint32_t price, uint32_t qty);
    void on_delete(uint64_t ts, uint16_t loc, uint64_t ref);

    void on_action(uint64_t ts, uint16_t loc, char trading_state);

    // Delete FeatureLayer copy/assignment construction
    // Feature objects own a reference to objects in sources_, and if the FeatureLayer was copied these addreses would
    // be invalidated
    FeatureLayer() = default;
    FeatureLayer(const FeatureLayer &) = delete;
    FeatureLayer &operator=(const FeatureLayer &) = delete;

  private:
    FeatureId next_id_ = 0;
    std::tuple<OracleBook> sources_;
    Arena arena_;
    Planner planner_;

    template <FeatureNode F, typename... Args> F &emplace(Args &&...args);

    template <FeatureNode F, typename... Ss, typename... Args> F &make_impl(type_list<Ss...>, Args &&...args);
};

#include "feature_layer.tpp"
