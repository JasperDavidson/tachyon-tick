#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <unordered_set>
#include <vector>

#include "concepts.hpp"
#include "types.hpp"

class Plan {
  private:
    friend class Planner;

    std::unordered_set<FeatureId> features;

    std::vector<Step> create_plan(const std::vector<std::vector<FeatureId>> &deps_map,
                                  const std::vector<Entry> &entries) &&;
};

class Planner {
  public:
    template <FeatureNode F> void register_feature(F &f, std::vector<FeatureId> &&deps);

    void register_to_plan(PlanId plan, FeatureId f_id);

    void create_plans();

    // runs once per event on the hot path
    void run_plan(PlanId plan) {
        assert(plans_created_);

        for (const Step &s : plan_steps_[static_cast<size_t>(plan)]) {
            s.fn(s.obj);
        }
    }

  private:
    bool plans_created_ = false;
    std::array<Plan, static_cast<size_t>(PlanId::Count)> event_plans_;
    std::array<std::vector<Step>, static_cast<size_t>(PlanId::Count)> plan_steps_;

    // Below indexed by FeatureId
    std::vector<Entry> entries_;
    std::vector<std::vector<FeatureId>> deps_map_;
};

#include "planner.tpp"
