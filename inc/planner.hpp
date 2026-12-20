#pragma once

#include <array>
#include <cassert>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "types.hpp"

class Plan {
  public:
    std::vector<Step> get_plan_steps();

  private:
    std::vector<FeatureId> features;
    friend class Planner;
};

class Planner {
  public:
    template <FeatureNode F> void register_feature(const F &f, std::vector<FeatureId> &&deps) {
        assert(f.id() == deps_map_.size());
        Fn h = nullptr;
        if constexpr (HasHandler<F>) {
            h = +[](void *p) { return static_cast<F *>(p)->handler(); };
        }
        Fn e = +[](void *p) { return static_cast<F *>(p)->eval(); };
        entries_.push_back({h, e, &f});
        deps_map_.push_back(std::move(deps));
    }

    void register_to_plan(PlanId plan, FeatureId id) { event_plans_[static_cast<size_t>(plan)].features.push_back(id); }

  private:
    std::array<Plan, static_cast<size_t>(PlanId::Count)> event_plans_;

    // Below indexed by FeatureId
    std::vector<Entry> entries_;
    std::vector<std::vector<FeatureId>> deps_map_;
};
