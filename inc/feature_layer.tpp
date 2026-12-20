#pragma once

#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "concepts.hpp"
#include "feature_layer.hpp"
#include "types.hpp"

template <FeatureNode F, typename... Args> F &FeatureLayer::make(Args &&...args) {
    return make_impl<F>(typename F::sources{}, std::forward<Args>(args)...);
}

template <FeatureNode F, typename... Args> F &FeatureLayer::emplace(Args &&...args) {
    static_assert(std::is_trivially_destructible_v<F>);

    std::vector<FeatureId> deps;
    auto record = [&](const auto &a) {
        using A = std::remove_cvref_t<decltype(a)>;
        if constexpr (FeatureNode<A>) {
            deps.push_back(a.id());
        }
    };

    (record(args), ...);

    void *feature_addr = arena_.allocate(sizeof(F), alignof(F));
    F *f = std::construct_at(static_cast<F *>(feature_addr), std::forward<Args>(args)...);

    f->id_ = next_id_++;
    planner_.register_feature(*f, std::move(deps));
    return *f;
}

template <FeatureNode F, typename... Ss, typename... Args>
F &FeatureLayer::make_impl(type_list<Ss...>, Args &&...args) {
    return emplace<F>(std::get<Ss>(sources_)..., std::forward<Args>(args)...);
}
