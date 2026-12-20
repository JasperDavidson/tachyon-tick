#pragma once

#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "feature_layer.hpp"
#include "types.hpp"

template <PlanNode N, typename... Args> N &FeatureLayer::make(Args &&...args) {
    return make_impl<N>(typename N::sources{}, std::forward<Args>(args)...);
}

template <PlanNode N, typename... Args> N &FeatureLayer::emplace(Args &&...args) {
    static_assert(std::is_trivially_destructible_v<N>);

    std::vector<NodeId> deps;
    auto record = [&](const auto &a) {
        using A = std::remove_cvref_t<decltype(a)>;
        if constexpr (PlanNode<A>) {
            deps.push_back(a.id());
        }
    };

    (record(args), ...);

    void *node_addr = arena_.allocate(sizeof(N), alignof(N));
    N *n = std::construct_at(static_cast<N *>(node_addr), std::forward<Args>(args)...);

    n->id_ = next_id_++;
    planner_.register_node(*n, std::move(deps));
    return *n;
}

template <PlanNode N, typename... Ss, typename... Args>
N &FeatureLayer::make_impl(type_list<Ss...>, Args &&...args) {
    return emplace<N>(std::get<Ss>(sources_)..., std::forward<Args>(args)...);
}
