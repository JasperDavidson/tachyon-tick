#pragma once

#include <array>
#include <cassert>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "types.hpp"

class Plan {
  private:
    friend class Planner;

    std::unordered_set<FeatureId> features;

    std::vector<Step> create_plan(const std::vector<std::vector<FeatureId>> &deps_map,
                                  const std::vector<Entry> &entries) && {
        std::vector<Step> plan_steps;
        std::unordered_map<FeatureId, FeatureId>
            indegree_map; // use same FeatureId type to guarantee can represent connections
        std::unordered_map<FeatureId, std::vector<FeatureId>> deps;

        std::unordered_set<FeatureId> needed_features(features.begin(), features.end());
        std::vector<FeatureId> f_stack(features.begin(), features.end());
        while (!f_stack.empty()) {
            FeatureId cur_f = f_stack.back();
            f_stack.pop_back();
            for (FeatureId dep : deps_map[cur_f]) {
                if (needed_features.insert(dep).second)
                    f_stack.push_back(dep);
            }
        }

        for (FeatureId f_id : needed_features) {
            indegree_map[f_id] = 0;
        }

        for (FeatureId f_id : needed_features) {
            for (FeatureId parent : deps_map.at(f_id)) {
                assert(indegree_map.contains(parent)); // Ensure that all a childs parent is contained in the graph
                deps[parent].push_back(f_id);
                ++indegree_map[f_id];
            }
        }

        std::deque<FeatureId> topo_queue;
        size_t f_count = 0;
        for (const auto &[f_id, cnt] : indegree_map) {
            if (cnt == 0)
                topo_queue.push_back(f_id);
        }
        while (!topo_queue.empty()) {
            FeatureId next_fid = topo_queue.front();
            topo_queue.pop_front();
            ++f_count;

            const Entry &next_entry = entries[next_fid];
            if (features.contains(next_fid) && next_entry.handler != nullptr) {
                plan_steps.push_back({next_entry.handler, next_entry.obj});
            }
            if (deps[next_fid].size() > 0) {
                plan_steps.push_back({next_entry.eval, next_entry.obj});
            }

            for (FeatureId child_fid : deps[next_fid]) {
                --indegree_map[child_fid];
                if (indegree_map[child_fid] == 0) {
                    topo_queue.push_back(child_fid);
                }
            }
        }
        assert(f_count ==
               needed_features.size()); // Ensure all visited features have been added, meaning there are no cycles

        return plan_steps;
    }
};

class Planner {
  public:
    template <FeatureNode F> void register_feature(F &f, std::vector<FeatureId> &&deps) {
        assert(f.id() == deps_map_.size());
        Fn h = nullptr;
        if constexpr (HasHandler<F>) {
            h = +[](void *p) { return static_cast<F *>(p)->handler(); };
        }
        Fn e = +[](void *p) { return static_cast<F *>(p)->eval(); };
        entries_.push_back({h, e, &f});
        deps_map_.push_back(std::move(deps));
    }

    void register_to_plan(PlanId plan, FeatureId id) { event_plans_[static_cast<size_t>(plan)].features.insert(id); }

    void create_plans() {
        for (PlanId id : plan_ids) {
            size_t idx = static_cast<size_t>(id);
            Plan &p = event_plans_[idx];
            plan_steps_[idx] = std::move(p).create_plan(deps_map_, entries_);
        }
    }

  private:
    std::array<Plan, static_cast<size_t>(PlanId::Count)> event_plans_;
    std::array<std::vector<Step>, static_cast<size_t>(PlanId::Count)> plan_steps_;

    // Below indexed by FeatureId
    std::vector<Entry> entries_;
    std::vector<std::vector<FeatureId>> deps_map_;
};
