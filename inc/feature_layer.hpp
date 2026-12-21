#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "concepts.hpp"
#include "model_nodes.hpp"
#include "oracle_book.hpp"
#include "planner.hpp"
#include "record_sink.hpp"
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

// Rs are the resources nodes can request by type through their `resources` list; the layer owns them. OracleBook is
// required since the EventSink handlers write every event into it
template <typename... Rs> class FeatureLayer {
    static_assert((std::is_same_v<Rs, OracleBook> + ...) == 1, "FeatureLayer needs exactly one OracleBook resource");

  public:
    template <PlanNode N, typename... Args> N &make(Args &&...args);
    // Mid is the Recorder's required input and sets its symbol; nodes are the extra features in each record. The
    // recorder is registered on that symbol's Prediction plan, so it records every top-of-book change for it
    template <typename... Ns> Recorder<Ns...> &make_recorder(const Mid &mid, const Ns &...nodes) {
        // Every recorder writes into the one sink, so records of different sizes would interleave
        if (recorder_made_)
            throw std::logic_error("FeatureLayer supports only one Recorder");
        recorder_made_ = true;
        Recorder<Ns...> &r = make<Recorder<Ns...>>(mid, nodes...);
        register_to_plan(PlanId::Prediction, mid.loc(), r.id());
        return r;
    };

    void register_to_plan(PlanId plan, uint16_t loc, NodeId n_id);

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
    // Node objects own a reference to objects in resources_, and if the FeatureLayer was copied these addreses would
    // be invalidated
    FeatureLayer(const ClockInfo &clock_info, const std::filesystem::path &record_path)
        : clock_info_(clock_info), recording_buffer_(record_path) {}
    FeatureLayer(const FeatureLayer &) = delete;
    FeatureLayer &operator=(const FeatureLayer &) = delete;

  private:
    NodeId next_id_ = 0;
    std::tuple<Rs...> resources_;
    Arena arena_;
    const ClockInfo &clock_info_;
    RecordSink recording_buffer_;
    bool recorder_made_ = false;
    // Last top of book seen per symbol that has a Prediction plan
    std::unordered_map<uint16_t, TopOfBook> tob_cache_;

    Planner planner_;

    template <PlanNode N, typename... Args> N &emplace(Args &&...args);

    template <PlanNode N, typename... Ss, typename... Args> N &make_impl(type_list<Ss...>, Args &&...args);

    template <typename S> auto &resource();

    // Runs the Prediction plan for loc if this event changed its best price or qty on either side
    void check_top_of_book(uint16_t loc);

    OracleBook &book() { return std::get<OracleBook>(resources_); }
    const OracleBook &book() const { return std::get<OracleBook>(resources_); }
};

#include "feature_layer.tpp"
