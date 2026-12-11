#include "parser.hpp"

#include <filesystem>

int main() {
    const std::filesystem::path itch_path = "data/raw/S120825.slice500M.itch";

    ItchParser parser(itch_path);
    parser.parse();

    return 0;
}
