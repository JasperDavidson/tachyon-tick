#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "types.hpp"

class Plan {
  private:
    friend class Planner;

    std::unordered_set<NodeId> nodes;

    std::vector<Step> create_plan(const std::vector<std::vector<NodeId>> &deps_map,
                                  const std::vector<Entry> &entries) &&;
};

class Planner {
  public:
    template <PlanNode N> void register_node(N &n, std::vector<NodeId> &&deps);

    void register_to_plan(PlanId plan, uint16_t loc, NodeId n_id);

    void create_plans();

    bool has_plan(PlanId plan, uint16_t loc) const {
        const std::vector<std::vector<Step>> &by_loc = plan_steps_[static_cast<size_t>(plan)];
        return loc < by_loc.size() && !by_loc[loc].empty();
    }

    bool has_any_plan(uint16_t loc) const {
        assert(plans_created_);
        return loc < active_locs_.size() && active_locs_[loc];
    }

    // runs once per event on the hot path
    void run_plan(PlanId plan, uint16_t loc) {
        assert(plans_created_);

        const std::vector<std::vector<Step>> &by_loc = plan_steps_[static_cast<size_t>(plan)];
        if (loc >= by_loc.size()) // nothing registered at or above this loc for this event type
            return;
        for (const Step &s : by_loc[loc]) {
            s.fn(s.obj);
        }
    }

  private:
    bool plans_created_ = false;
    // Build-time only, cleared by create_plans()
    std::map<std::pair<PlanId, uint16_t>, Plan> event_plans_;
    // Indexed by [PlanId][loc]; each inner vector is sized to the largest registered loc + 1 for that PlanId
    std::array<std::vector<std::vector<Step>>, static_cast<size_t>(PlanId::Count)> plan_steps_;

    // Indexed by loc; true if the loc has a plan of any type
    std::vector<bool> active_locs_;

    // Below indexed by NodeId
    std::vector<Entry> entries_;
    std::vector<std::vector<NodeId>> deps_map_;
};

#include "planner.tpp"
