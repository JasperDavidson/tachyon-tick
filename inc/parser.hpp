#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <unordered_map>

#include "concepts.hpp"

class ItchParser {
  public:
    ItchParser(const std::filesystem::path &itch_path) : itch_path_(itch_path) {}

    int parse(EventSink auto &s);

  private:
    static uint64_t read_arb_byteswap(const void *src, size_t offset, size_t num_bytes);

    const std::filesystem::path itch_path_;
    std::unordered_map<char, size_t> type_count_;
};

#include "parser.tpp"
