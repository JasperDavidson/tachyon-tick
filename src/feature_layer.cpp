#include "concepts.hpp"
#include "oracle_book.hpp"
#include "planner.hpp"
#include "types.hpp"
#include <algorithm>
#include <cstddef>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

class Arena {
    // Vector growing moves pointer addresses around, not underlying block addresses
    std::vector<std::unique_ptr<std::byte[]>> blocks_;
    std::byte *cur_ = nullptr;
    std::size_t left_ = 0;
    static constexpr std::size_t kBlock = 64 * 1024;

  public:
    void *allocate(std::size_t size, std::size_t align) {
        void *p = cur_;
        if (!std::align(align, size, p, left_)) { // doesn't fit in this block
            // NOTE: This currently wastes the current allocated block if the new feature is too large. Optimize to keep
            // behind the block that doesn't fit in the future
            std::size_t n = std::max(kBlock, size + align);
            blocks_.push_back(std::make_unique<std::byte[]>(n));
            cur_ = blocks_.back().get();
            left_ = n;
            p = cur_;
            std::align(align, size, p, left_);
        }
        cur_ = static_cast<std::byte *>(p) + size;
        left_ -= size;
        return p;
    }
};

class FeatureLayer {
  public:
    template <FeatureNode F, typename... Args> F &emplace(Args &&...args) {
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

    template <FeatureNode F, typename... Ss, typename... Args> F &make_impl(type_list<Ss...>, Args &&...args) {
        return emplace<F>(std::get<Ss>(sources_)..., std::forward<Args>(args)...);
    }

    template <FeatureNode F, typename... Args> F &make(Args &&...args) {
        return make_impl<F>(typename F::sources{}, std::forward<Args>(args)...);
    }

  private:
    FeatureId next_id_ = 0;
    std::tuple<OracleBook> sources_;
    Arena arena_;
    Planner planner_;
};
