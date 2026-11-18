#pragma once

#include <array>
#include <cstddef>
#include <cstring>
#include <span>
#include <fstream>
#include <ios>
#include <stdexcept>
#include <string>

#include "reader/Reader.h"

namespace ll {

// Reads length-prefixed ITCH frames from a file. Each complete frame goes to the handler
// through deliver() (see Reader.h).
template <typename Handler>
class BinaryFileReader {
public:
    BinaryFileReader(const std::string& path, Handler& handler)
        : file_(path, std::ios::binary), handler_(handler) {
        if (!file_) {
            throw std::runtime_error("Could not open ITCH file: " + path);
        }
    }

    BinaryFileReader(const BinaryFileReader&) = delete;
    BinaryFileReader& operator=(const BinaryFileReader&) = delete;

    // Reads one buffer's worth and delivers every complete frame in it.
    // Returns false once the file is exhausted.
    bool poll() {
        if (eof_) {
            return false;
        }

        // move any partial message to the front
        std::memmove(buf_.data(), buf_.data() + head_, tail_ - head_);
        tail_ -= head_;
        head_ = 0;

        file_.read(reinterpret_cast<char*>(buf_.data() + tail_),
                   static_cast<std::streamsize>(buf_.size() - tail_));
        tail_ += static_cast<std::size_t>(file_.gcount());
        eof_ = file_.eof();

        while (tail_ - head_ >= 2) {
            const auto len = static_cast<std::size_t>((std::to_integer<unsigned>(buf_[head_]) << 8) |
                                                      std::to_integer<unsigned>(buf_[head_ + 1]));
            if (tail_ - head_ < 2 + len) {
                break; // partial message
            }
            const std::byte* msg = buf_.data() + head_ + 2;
            deliver(handler_, msg, len, {msg + len, buf_.data() + tail_});
            head_ += 2 + len;
        }

        return !eof_;
    }

private:
    std::ifstream file_;
    Handler& handler_;
    std::array<std::byte, 6 * 1024> buf_{};
    std::size_t head_ = 0;
    std::size_t tail_ = 0;
    bool eof_ = false;
};

} // namespace ll::itch50
