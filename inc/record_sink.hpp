#pragma once

#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>

// Fixed-capacity byte buffer that writes to a file whenever the next record wouldn't fit, and once more on destruction.
// Records are appended raw, so the file is just records back to back with no header
class RecordSink {
  public:
    static constexpr std::size_t kCapacity = 1 << 20;

    explicit RecordSink(const std::filesystem::path &path)
        : buf_(std::make_unique<std::byte[]>(kCapacity)), file_(std::fopen(path.c_str(), "wb")) {
        if (!file_)
            throw std::runtime_error("Failed to open record file " + path.string());
    }

    ~RecordSink() {
        flush();
        std::fclose(file_);
    }

    RecordSink(const RecordSink &) = delete;
    RecordSink &operator=(const RecordSink &) = delete;

    void append(const void *src, std::size_t size) {
        assert(size <= kCapacity);
        if (used_ + size > kCapacity)
            flush();
        std::memcpy(buf_.get() + used_, src, size);
        used_ += size;
    }

  private:
    void flush() {
        if (std::fwrite(buf_.get(), 1, used_, file_) != used_)
            throw std::runtime_error("Failed to write records");
        used_ = 0;
    }

    std::unique_ptr<std::byte[]> buf_;
    std::size_t used_ = 0;
    std::FILE *file_;
};
