#pragma once

#include <cassert>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "planner.hpp"
#include "types.hpp"

template <FeatureNode F> void Planner::register_feature(F &f, std::vector<FeatureId> &&deps) {
    assert(f.id() == deps_map_.size());
    assert(!plans_created_);

    Fn h = nullptr;
    if constexpr (HasHandler<F>) {
        h = +[](void *p) { return static_cast<F *>(p)->handler(); };
    }
    Fn e = nullptr;
    if constexpr (HasEval<F>) {
        e = +[](void *p) { return static_cast<F *>(p)->eval(); };
    }
    entries_.push_back({h, e, &f});
    deps_map_.push_back(std::move(deps));
}
