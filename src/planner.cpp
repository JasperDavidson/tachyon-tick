#include <cassert>
#include <cstddef>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "planner.hpp"
#include "types.hpp"

std::vector<Step> Plan::create_plan(const std::vector<std::vector<NodeId>> &deps_map,
                                    const std::vector<Entry> &entries) && {
    std::vector<Step> plan_steps;
    std::unordered_map<NodeId, NodeId>
        indegree_map; // use same NodeId type to guarantee can represent connections
    std::unordered_map<NodeId, std::vector<NodeId>> deps;

    std::unordered_set<NodeId> needed_nodes(nodes.begin(), nodes.end());
    std::vector<NodeId> n_stack(nodes.begin(), nodes.end());
    while (!n_stack.empty()) {
        NodeId cur_n = n_stack.back();
        n_stack.pop_back();
        for (NodeId dep : deps_map[cur_n]) {
            if (needed_nodes.insert(dep).second)
                n_stack.push_back(dep);
        }
    }

    for (NodeId n_id : needed_nodes) {
        indegree_map[n_id] = 0;
    }

    for (NodeId n_id : needed_nodes) {
        for (NodeId parent : deps_map.at(n_id)) {
            assert(indegree_map.contains(parent)); // Ensure that all a childs parent is contained in the graph
            deps[parent].push_back(n_id);
            ++indegree_map[n_id];
        }
    }

    std::deque<NodeId> topo_queue;
    [[maybe_unused]] size_t n_count = 0; // only read by the assert below
    for (const auto &[n_id, cnt] : indegree_map) {
        if (cnt == 0)
            topo_queue.push_back(n_id);
    }
    while (!topo_queue.empty()) {
        NodeId next_nid = topo_queue.front();
        topo_queue.pop_front();
        ++n_count;

        const Entry &next_entry = entries[next_nid];
        if (nodes.contains(next_nid) && next_entry.handler != nullptr) {
            plan_steps.push_back({next_entry.handler, next_entry.obj});
        }
        if (deps[next_nid].size() > 0) {
            plan_steps.push_back({next_entry.eval, next_entry.obj});
        }

        for (NodeId child_nid : deps[next_nid]) {
            --indegree_map[child_nid];
            if (indegree_map[child_nid] == 0) {
                topo_queue.push_back(child_nid);
            }
        }
    }
    assert(n_count ==
           needed_nodes.size()); // Ensure all visited nodes have been added, meaning there are no cycles

    return plan_steps;
}

void Planner::register_to_plan(PlanId plan, uint16_t loc, NodeId n_id) {
    assert(!plans_created_);
    event_plans_[{plan, loc}].nodes.insert(n_id);
}

void Planner::create_plans() {
    assert(!plans_created_);

    for (auto &[key, p] : event_plans_) {
        const auto [plan, loc] = key;
        std::vector<std::vector<Step>> &by_loc = plan_steps_[static_cast<size_t>(plan)];
        if (by_loc.size() <= loc)
            by_loc.resize(size_t{loc} + 1);
        by_loc[loc] = std::move(p).create_plan(deps_map_, entries_);
        if (active_locs_.size() <= loc)
            active_locs_.resize(size_t{loc} + 1);
        active_locs_[loc] = true;
    }
    event_plans_.clear();
    plans_created_ = true;
}
