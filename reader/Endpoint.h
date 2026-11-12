//
// Created by davidson on 11/11/26.
//

#ifndef LOW_LATENCY_ENDPOINT_H
#define LOW_LATENCY_ENDPOINT_H

struct Endpoint {
    std::string host;
    uint16_t port;
};

inline Endpoint parseEndpoint(std::string_view path) {
    const size_t idx = path.find(':');
    if (idx == std::string::npos) {
        throw std::invalid_argument("expected host:port, got: " + std::string(path));
    }

    const std::string_view host = path.substr(0, idx);
    const std::string_view portText = path.substr(idx + 1);

    uint16_t port = 0;
    const char* last = portText.data() + portText.size();
    const auto [end, ec] = std::from_chars(portText.data(), last, port);
    if (ec != std::errc() || end != last || port == 0) {
        throw std::invalid_argument("bad port number");
    }
    return {.host = std::string(host), .port = port};
}

#endif // LOW_LATENCY_ENDPOINT_H
