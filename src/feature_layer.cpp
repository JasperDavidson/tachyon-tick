#include <algorithm>
#include <cstddef>
#include <memory>

#include "feature_layer.hpp"

void *Arena::allocate(std::size_t size, std::size_t align) {
    void *p = cur_;
    if (!std::align(align, size, p, left_)) { // doesn't fit in this block
        // NOTE: This currently wastes the current allocated block if the new node is too large. Optimize to keep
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

static_assert(EventSink<FeatureLayer<OracleBook>>, "FeatureLayer must satisfy the Event Sink concept");
