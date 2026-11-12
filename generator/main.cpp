#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include "generator/FrameWriter.h"
#include "generator/Generator.h"
#include "reader/UniqueFd.h"

namespace {

using ll::UniqueFd;
using ll::itch50::FrameWriter;
using ll::itch50::Generator;
using ll::itch50::Symbol;

struct Options {
    std::string host = "127.0.0.1";
    uint16_t port = 8080;
    std::size_t symbols = 8000;
    ll::itch50::GeneratorConfig generator;
    uint64_t rate = 0; // messages per second; 0 means as fast as the client reads
    uint64_t seed = std::random_device{}();
};

void printUsage(std::ostream& out, const char* program) {
    const Options defaults;
    out << "usage: " << program << " [options]\n"
        << "Serves an endless random ITCH 5.0 feed over TCP, one client at a time.\n"
        << "  --host ADDR          IPv4 address to listen on (default " << defaults.host << ")\n"
        << "  --port N             port to listen on (default " << defaults.port << ")\n"
        << "  --symbols N          symbols in the directory, 1-65535 (default "
        << defaults.symbols << ")\n"
        << "  --max-orders N       cap on live orders (default "
        << defaults.generator.maxLiveOrders << ")\n"
        << "  --price-stddev PCT   price spread as a percent of each symbol's median (default "
        << defaults.generator.priceStddevPercent << ")\n"
        << "  --rate N             messages per second, 0 for unlimited (default 0)\n"
        << "  --seed N             random seed (default: random)\n";
}

template <typename T>
T parseNumber(std::string_view text, std::string_view flag) {
    T value{};
    const char* last = text.data() + text.size();
    const auto [end, ec] = std::from_chars(text.data(), last, value);
    if (ec != std::errc{} || end != last) {
        throw std::invalid_argument("bad value for " + std::string(flag) + ": " + std::string(text));
    }
    return value;
}

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; i++) {
        const std::string_view flag = argv[i];
        if (i + 1 >= argc) {
            throw std::invalid_argument("missing value for " + std::string(flag));
        }
        const std::string_view value = argv[++i];

        if (flag == "--host") {
            options.host = value;
        } else if (flag == "--port") {
            options.port = parseNumber<uint16_t>(value, flag);
        } else if (flag == "--symbols") {
            options.symbols = parseNumber<std::size_t>(value, flag);
        } else if (flag == "--max-orders") {
            options.generator.maxLiveOrders = parseNumber<std::size_t>(value, flag);
        } else if (flag == "--price-stddev") {
            options.generator.priceStddevPercent = parseNumber<double>(value, flag);
        } else if (flag == "--rate") {
            options.rate = parseNumber<uint64_t>(value, flag);
        } else if (flag == "--seed") {
            options.seed = parseNumber<uint64_t>(value, flag);
        } else {
            throw std::invalid_argument("unknown option: " + std::string(flag));
        }
    }

    if (options.symbols == 0 || options.symbols > UINT16_MAX) {
        throw std::invalid_argument("--symbols must be in 1..65535");
    }
    if (options.generator.maxLiveOrders == 0) {
        throw std::invalid_argument("--max-orders must be at least 1");
    }
    if (options.generator.priceStddevPercent < 0) {
        throw std::invalid_argument("--price-stddev can't be negative");
    }
    return options;
}

UniqueFd listenOn(const std::string& host, uint16_t port) {
    UniqueFd fd(socket(AF_INET, SOCK_STREAM, 0));
    if (!fd) {
        throw std::system_error(errno, std::generic_category(), "socket");
    }

    const int one = 1;
    setsockopt(fd.get(), SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        throw std::invalid_argument("bad IPv4 address: " + host);
    }
    if (bind(fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        throw std::system_error(errno, std::generic_category(), "bind " + host);
    }
    if (listen(fd.get(), 1) < 0) {
        throw std::system_error(errno, std::generic_category(), "listen");
    }
    return fd;
}

// Returns false if the client has gone away.
bool sendAll(int fd, const std::byte* data, std::size_t size) {
    while (size > 0) {
        const ssize_t n = send(fd, data, size, MSG_NOSIGNAL);
        if (n > 0) {
            data += n;
            size -= static_cast<std::size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else if (n < 0 && (errno == EPIPE || errno == ECONNRESET)) {
            return false;
        } else {
            throw std::system_error(errno, std::generic_category(), "send");
        }
    }
    return true;
}

// Streams one session to a connected client until it disconnects.
void serve(int client, const std::vector<Symbol>& symbols, const Options& options,
           std::mt19937_64& rng) {
    using Clock = std::chrono::steady_clock;
    constexpr uint64_t BATCH = 1024; // messages per send()

    Generator generator(symbols, options.generator, rng);
    FrameWriter out;
    generator.writeSessionStart(out);
    if (!sendAll(client, out.data(), out.size())) {
        return;
    }

    const auto start = Clock::now();
    uint64_t sent = 0;
    for (;;) {
        uint64_t target = sent + BATCH;
        if (options.rate > 0) {
            const double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
            const auto due = static_cast<uint64_t>(elapsed * static_cast<double>(options.rate));
            target = std::min(target, due);
            if (target <= sent) {
                std::this_thread::sleep_for(std::chrono::microseconds(100));
                continue;
            }
        }

        out.clear();
        const uint64_t batchStart = sent;
        for (; sent < target; sent++) {
            generator.writeNext(out);
        }
        if (!sendAll(client, out.data(), out.size())) {
            sent = batchStart; // that batch may not have arrived
            break;
        }
    }

    const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << "client disconnected after " << sent << " order messages in " << seconds
              << " s (" << static_cast<double>(sent) / seconds / 1e6 << " M msgs/s), "
              << generator.liveOrders() << " live orders\n";
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (std::string_view(argv[i]) == "--help" || std::string_view(argv[i]) == "-h") {
            printUsage(std::cout, argv[0]);
            return 0;
        }
    }

    Options options;
    try {
        options = parseOptions(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        printUsage(std::cerr, argv[0]);
        return 2;
    }

    std::cout << std::unitbuf; // status lines are rare; show them immediately even when piped

    try {
        std::mt19937_64 rng(options.seed);
        const std::vector<Symbol> symbols = ll::itch50::makeSymbols(options.symbols, rng);
        const UniqueFd listener = listenOn(options.host, options.port);

        std::cout << "listening on " << options.host << ':' << options.port << " with "
                  << options.symbols << " symbols, max " << options.generator.maxLiveOrders
                  << " live orders, rate "
                  << (options.rate ? std::to_string(options.rate) + " msgs/s" : "unlimited")
                  << ", seed " << options.seed << '\n';

        for (;;) {
            UniqueFd client(accept(listener.get(), nullptr, nullptr));
            if (!client) {
                if (errno == EINTR) {
                    continue;
                }
                throw std::system_error(errno, std::generic_category(), "accept");
            }
            const int one = 1;
            setsockopt(client.get(), IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

            std::cout << "client connected, sending directory and orders\n";
            serve(client.get(), symbols, options, rng);
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
