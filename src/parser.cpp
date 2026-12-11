// How do we want to architect the parser?
// Core loop looks like:
// - Read two byte header describing how large the next message is
// - First four fields are _always_:
//      1. Message type: 1 byte length, offset 0
//      2. Stock locate: 2 byte length, offset 1
//      3. Tracking length: 2 byte length, offset 3
//      4. Timestamp: 6 byte length, offset 5
// - Based on the header, parse the rest of the message (so splitting into cases after the first four fields)

// Impl notes:
// - We need to convert from big to little endian. We can use std::byteswap for most of this, except the timestamp we'll
// need to handle since it's 6 bytes, may still be able to use byteswap though placing inside uint64_t

#include "parser.hpp"

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

// Only used in this file, so keep it out of the header
static uint64_t read_arb_byteswap(const void *src, size_t offset, size_t num_bytes) {
    assert(1 <= num_bytes && num_bytes <= 8);

    const std::byte *ptr = static_cast<const std::byte *>(src) + offset;

    uint64_t val = 0;
    std::memcpy(&val, ptr, num_bytes);

    if constexpr (std::endian::native == std::endian::little)
        val = std::byteswap(val);

    // Shift out the leftover zeroes
    return val >> ((8 - num_bytes) * 8);
}

ItchParser::ItchParser(const std::filesystem::path &itch_path) : itch_path(itch_path) {}

int ItchParser::parse() {
    std::ifstream file(itch_path, std::ios::binary);
    if (!file) {
        std::cerr << "Failed to read file";
        return -1;
    }
    const auto file_size = std::filesystem::file_size(itch_path);
    std::vector<char> buffer(file_size);

    if (file.read(buffer.data(), file_size)) {
        std::cout << "Successfully read " << file.gcount() << " bytes.\n";
    } else {
        std::cerr << "Failed to read file";
        return -1;
    }

    size_t offset = 0;
    while (offset + 2 <= buffer.size()) {
        size_t msg_len = read_arb_byteswap(buffer.data(), offset, 2);
        offset += 2;

        if (msg_len == 0) {
            printf("Empty message received\n");
            break;
        }
        if (offset + msg_len > buffer.size()) {
            printf("Truncrated final message\n");
            break;
        }

        char msg_type = buffer[offset];
        ++type_count[msg_type];

        uint16_t stock = read_arb_byteswap(buffer.data(), offset + 1, 2);
        // 'R' does the registering, and 'S' is market-wide so it always has a locate of 0
        if (!book.is_registered(stock) && msg_type != 'R' && msg_type != 'S') {
            offset += msg_len;
            continue;
        }

        uint64_t timestamp = read_arb_byteswap(buffer.data(), offset + 5, 6);
        if (msg_type == 'A' || msg_type == 'F') {
            uint64_t order_ref = read_arb_byteswap(buffer.data(), offset + 11, 8);
            Side side = read_arb_byteswap(buffer.data(), offset + 19, 1) == 'B' ? Side::Bid : Side::Ask;
            uint32_t qty = read_arb_byteswap(buffer.data(), offset + 20, 4);
            uint32_t price = read_arb_byteswap(buffer.data(), offset + 32, 4);

            book.add_order(order_ref, stock, side, price, qty);
        } else if (msg_type == 'D') {
            uint64_t order_ref = read_arb_byteswap(buffer.data(), offset + 11, 8);

            book.delete_order(order_ref, stock);
        } else if (msg_type == 'E' || msg_type == 'X') {
            uint64_t order_ref = read_arb_byteswap(buffer.data(), offset + 11, 8);
            uint32_t exec_qty = read_arb_byteswap(buffer.data(), offset + 19, 4);

            book.update_order(order_ref, stock, exec_qty);
        } else if (msg_type == 'C') {
            uint64_t order_ref = read_arb_byteswap(buffer.data(), offset + 11, 8);
            uint32_t exec_qty = read_arb_byteswap(buffer.data(), offset + 19, 4);

            // NOTE: Not needed by the book, but we'll use these later for the feature layer
            [[maybe_unused]] char printable = buffer[offset + 31];
            [[maybe_unused]] uint32_t exec_price = read_arb_byteswap(buffer.data(), offset + 32, 4);

            book.update_order(order_ref, stock, exec_qty);
        } else if (msg_type == 'U') {
            uint64_t old_ref = read_arb_byteswap(buffer.data(), offset + 11, 8);
            uint64_t new_ref = read_arb_byteswap(buffer.data(), offset + 19, 8);
            uint32_t new_qty = read_arb_byteswap(buffer.data(), offset + 27, 4);
            uint32_t new_price = read_arb_byteswap(buffer.data(), offset + 31, 4);

            book.replace_order(stock, old_ref, new_ref, new_price, new_qty);
        } else if (msg_type == 'H') {
            // NOTE: Doesn't affect the book, since we apply every order regardless of state. We'll use this later for the
            // feature layer and validation (i.e. only check for a crossed book while trading)
            // - 'H' = halted, 'P' = paused, 'Q' = quotation only, 'T' = trading
            [[maybe_unused]] char trading_state = buffer[offset + 19];
        } else if (msg_type == 'S') {
            // NOTE: Doesn't affect the book. We'll use this later for validation, the feature layer, and the timing harness
            // - 'O'/'C' = start/end of messages, 'S'/'E' = start/end of system hours, 'Q'/'M' = start/end of market hours
            [[maybe_unused]] char event_code = buffer[offset + 11];
        } else if (msg_type == 'R') {
            char market_category = buffer[offset + 19];

            if (market_category == 'Q')
                book.register_symbol(stock);
        }

        offset += msg_len;
    }

    for (const auto &[msg_type, cnt] : type_count) {
        printf("msg_type = %c, count = %zu\n", msg_type, cnt);
    }

    return 1;
}
