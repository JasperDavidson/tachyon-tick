#pragma once

#include <cstdint>

using FeatureId = uint16_t;
enum class PlanId : uint8_t { Add, Execute, ExecuteWithPrice, Cancel, Delete, Replace, Trade, Count };

template <typename... Ts> struct type_list {};

using Fn = void (*)(void *);
struct Step {
    Fn fn;
    void *obj;
};
struct Entry {
    Fn handler;
    Fn eval;
    void *obj;
};
