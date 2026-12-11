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

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <vector>

uint64_t read_arb_byteswap(const void *src, size_t &offset, size_t num_bytes) {
    assert(1 <= num_bytes && num_bytes <= 8);

    const std::byte *ptr = static_cast<const std::byte *>(src) + offset;

    uint64_t val = 0;
    std::memcpy(&val, ptr, num_bytes);

    if constexpr (std::endian::native == std::endian::little)
        val = std::byteswap(val);

    // Shift out the leftover zeroes
    offset += num_bytes;
    return val >> ((8 - num_bytes) * 8);
}

class ItchParser {
  public:
    ItchParser(const std::filesystem::path &itch_path) : itch_path(itch_path) {}

    int parse() {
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

            if (msg_len == 0) {
                printf("Empty message received");
                break;
            }

            char msg_type = buffer[offset++];
            if (offset + msg_len > buffer.size()) {
                printf("Truncrated final message: type %c\n", msg_type);
                break;
            }
            ++type_count[msg_type];

            offset += (msg_len - 1);
        }

        for (const auto &[msg_type, cnt] : type_count) {
            printf("msg_type = %c, count = %zu\n", msg_type, cnt);
        }

        return 1;
    }

  private:
    const std::filesystem::path itch_path;
    std::unordered_map<char, size_t> type_count;
};

int main() {
    const std::filesystem::path itch_path = "data/raw/S120825.slice500M.itch";

    ItchParser parser(itch_path);
    parser.parse();

    return 0;
}
