#include "feature_layer.hpp"
#include "features.hpp"
#include "parser.hpp"

#include <cstdint>
#include <filesystem>
#include <print>

int main(int argc, char **argv) {
    // Defaults to the slice if no path is given
    const std::filesystem::path itch_path = argc > 1 ? argv[1] : "data/raw/S120825.slice500M.itch";

    ItchParser parser(itch_path);
    FeatureLayer layer;

    constexpr uint16_t kAaplLoc = 24; // AAPL's stock locate in S120825
    Mid &aapl_mid = layer.make<Mid>(kAaplLoc);

    layer.build_plans(); // plans must exist before any event runs one
    parser.parse(layer);

    // Nothing depends on Mid yet, so no plan evals it; pull it once by hand the way a model plan would
    aapl_mid.eval();
    if (auto mid = aapl_mid.get())
        std::println("AAPL final mid = {}", *mid);
    else
        std::println("AAPL final mid = none (one side empty)");

    return 0;
}
