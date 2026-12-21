#include "feature_layer.hpp"
#include "features.hpp"
#include "oracle_book.hpp"
#include "parser.hpp"

#include <cstdint>
#include <filesystem>
#include <print>

int main(int argc, char **argv) {
    // Defaults to the slice if no path is given
    const std::filesystem::path itch_path = argc > 1 ? argv[1] : "data/raw/S120825.slice500M.itch";

    ClockInfo clock_info{};
    ItchParser parser(itch_path, clock_info);
    FeatureLayer<OracleBook> layer(clock_info, "data/records.bin");

    constexpr uint16_t kAaplLoc = 24; // AAPL's stock locate in S120825
    Mid &aapl_mid = layer.make<Mid>(kAaplLoc);
    layer.make_recorder(aapl_mid);

    layer.build_plans(); // plans must exist before any event runs one
    parser.parse(layer);

    // The Prediction plan evals Mid on every AAPL top-of-book change, and the mid can't move without one, so the cache
    // holds the final mid
    if (auto mid = aapl_mid.get())
        std::println("AAPL final mid = {}", *mid);
    else
        std::println("AAPL final mid = none (one side empty)");

    return 0;
}
