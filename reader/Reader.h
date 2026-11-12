//
// Created by davidson on 11/11/26.
//

#ifndef LOW_LATENCY_FILEREADER_H
#define LOW_LATENCY_FILEREADER_H

namespace ll {

template <typename R, typename Handler>
concept Reader = std::constructible_from<R, const std::string&, Handler&> &&
    requires(R reader) {
        { reader.poll() } -> std::same_as<bool>;
    };
}

#endif // LOW_LATENCY_FILEREADER_H
