#pragma once

#include "concepts.hpp"
#include "features.hpp"
#include "node.hpp"
#include "record_sink.hpp"
#include "types.hpp"
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>

inline float to_float(uint64_t num) { return static_cast<float>(num); }

inline float to_float(std::optional<uint64_t> opt) {
    if (!opt.has_value())
        return std::numeric_limits<float>::quiet_NaN();
    return to_float(opt.value());
}

// Written once at the start of the record file so readers get the stride and feature count from the file itself.
// Bump kVersion whenever the Record layout changes
struct RecordFileHeader {
    static constexpr uint32_t kVersion = 1;

    char magic[4] = {'T', 'R', 'E', 'C'};
    uint32_t version = kVersion;
    uint32_t record_size;
    uint32_t num_features;
};
static_assert(sizeof(RecordFileHeader) == 16, "Readers expect a 16-byte header");

template <typename... Ns> struct Recorder : NodeBase {
    using resources = type_list<ClockInfo, RecordSink>;

    // Want this to accept any number of other nodes as arguments
    explicit Recorder(const ClockInfo &clock_info, RecordSink &sink, const Mid &mid, const Ns &...nodes)
        : clock_info_(clock_info), sink_(sink), mid_(mid), inputs_(nodes...) {
        // Checked here because the class is only complete inside member bodies; runs once per instantiation
        static_assert(PlanNode<Recorder> && HasHandler<Recorder>, "Recorder must be a PlanNode with a handler");

        // make_recorder allows one recorder per layer, so this is the first thing in the file
        RecordFileHeader header{.record_size = sizeof(Record), .num_features = sizeof...(Ns)};
        sink_.append(&header, sizeof(header));
    }

    // NOTE: If/when top of book stops triggering predictions we need a separate stream to always broadcast the
    // exchgange timestamp and mid2
    struct Record {
        explicit Record(uint64_t exchange_ts, uint64_t pipeline_ns, uint64_t mid2)
            : exchange_ts(exchange_ts), pipeline_ns(pipeline_ns), mid2(mid2) {}

        uint64_t exchange_ts;
        uint64_t pipeline_ns;
        uint64_t mid2;
        std::array<float, sizeof...(Ns)> features; // Assumes each node outputs one float
    };

    void handler() {
        // "Iterate" through all features, calling .get() and extracting/concatenating their outputs into a
        // feature vector we then write to disk
        std::optional<uint64_t> mid2 = mid_.get();
        if (!mid2.has_value())
            return;

        auto latency_end = std::chrono::steady_clock::now();
        uint64_t elapsed_ns = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(latency_end - clock_info_.last_recv).count());
        Record rec(clock_info_.last_exchange_ts, elapsed_ns, mid2.value());

        size_t i = 0;
        std::apply([&](const Ns &...n) { ((rec.features[i++] = to_float(n.get())), ...); }, inputs_);

        sink_.append(&rec, sizeof(rec));
    }

  private:
    const ClockInfo &clock_info_;
    RecordSink &sink_;
    const Mid &mid_;
    std::tuple<const Ns &...> inputs_;
};
