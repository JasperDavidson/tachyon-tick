#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <utility>

using NodeId = uint16_t;
// Prediction runs after a book event's own plan, only when that event changed the symbol's top of book
enum class PlanId : uint8_t { Add, Execute, ExecuteWithPrice, Cancel, Delete, Replace, Trade, Prediction, Count };
// Requires PlanId values to be contiguous from 0 with Count last
template <std::size_t... Is> constexpr auto make_plan_ids(std::index_sequence<Is...>) {
    return std::array{static_cast<PlanId>(Is)...};
}
inline constexpr auto plan_ids = make_plan_ids(std::make_index_sequence<static_cast<std::size_t>(PlanId::Count)>{});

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

struct ClockInfo {
    uint64_t last_exchange_ts;
    std::chrono::steady_clock::time_point last_recv;
};
