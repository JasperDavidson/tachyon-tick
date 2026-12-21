#pragma once

#include <cassert>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "planner.hpp"
#include "types.hpp"

template <PlanNode N> void Planner::register_node(N &n, std::vector<NodeId> &&deps) {
    assert(n.id() == deps_map_.size());
    assert(!plans_created_);

    Fn h = nullptr;
    if constexpr (HasHandler<N>) {
        h = +[](void *p) { return static_cast<N *>(p)->handler(); };
    }
    Fn e = nullptr;
    if constexpr (HasValue<N>) {
        e = +[](void *p) { return static_cast<N *>(p)->eval(); };
    }
    entries_.push_back({h, e, &n});
    deps_map_.push_back(std::move(deps));
}
