#pragma once

#include "types.hpp"

template <typename... Rs> class FeatureLayer;

// Note that copy and move construction/assignment is deleted to ensure only node references are passed

struct NodeBase {
  public:
    NodeId id() const { return id_; }

    NodeBase() = default;
    NodeBase(const NodeBase &) = delete;
    NodeBase &operator=(const NodeBase &) = delete;

  private:
    NodeId id_ = 0;
    template <typename... Rs> friend class FeatureLayer;
};
