#include <chrono>
#include <cstdint>

#define MSG_SIZE 128

struct Packet {
    uint64_t timestamp;
    char data[MSG_SIZE];
};

constexpr static int threshold = 100;

void processPacket(Packet& p) {

    auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();

    auto elapsed = now - p.timestamp;

    if (elapsed > threshold) {
        // alert
    }
}

int main() {
    // 

}
