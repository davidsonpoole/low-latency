//
// Created by davidson on 11/11/26.
//

#ifndef LOW_LATENCY_FILEREADER_H
#define LOW_LATENCY_FILEREADER_H

#include <concepts>
#include <cstddef>
#include <span>
#include <string>

namespace ll {

// Hands one frame to the handler. ahead is the rest of the reader's buffer after this
// frame (possibly ending mid-frame), so a handler can prefetch for the messages coming
// next. Handlers that don't take it get handler(message, length).
template <typename Handler>
void deliver(Handler& handler, const std::byte* msg, std::size_t len,
             std::span<const std::byte> ahead) {
    if constexpr (std::invocable<Handler&, const std::byte*, std::size_t,
                                 std::span<const std::byte>>) {
        handler(msg, len, ahead);
    } else {
        handler(msg, len);
    }
}

template <typename R, typename Handler>
concept Reader = std::constructible_from<R, const std::string&, Handler&> &&
    requires(R reader) {
        { reader.poll() } -> std::same_as<bool>;
    };
}

#endif // LOW_LATENCY_FILEREADER_H
