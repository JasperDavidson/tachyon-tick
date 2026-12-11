#pragma once

#include <cstddef>
#include <filesystem>
#include <unordered_map>

#include "order_book.hpp"

class ItchParser {
  public:
    ItchParser(const std::filesystem::path &itch_path);

    int parse();

  private:
    const std::filesystem::path itch_path;
    std::unordered_map<char, size_t> type_count;
    OrderBook book;
};
