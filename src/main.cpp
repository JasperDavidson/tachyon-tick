#include "parser.hpp"
#include "validator.hpp"

#include <filesystem>

int main(int argc, char **argv) {
    // Defaults to the slice if no path is given
    const std::filesystem::path itch_path = argc > 1 ? argv[1] : "data/raw/S120825.slice500M.itch";

    ItchParser parser(itch_path);
    OracleValidator validator;
    parser.parse(validator);

    return 0;
}
