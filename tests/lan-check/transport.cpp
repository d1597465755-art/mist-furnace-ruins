// Exercise the same Channel implementations used in the two LAN modes.
// Queue before the nonblocking connect finishes. A pending connect must not
// lose a frame, nor set TCP_NODELAY until Winsock reports success.
#include "Tcp.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#ifdef CHECK_EXPEDITION
namespace net = ember::lan::tcp;
#else
namespace net = coop::tcp;
#endif

int main() {
    using namespace std::chrono_literals;
    try {
        net::Listener listener(0);
        for (int trial = 0; trial < 8; ++trial) {
            auto guest = net::Channel::connect("127.0.0.1", listener.port());
            const std::vector<std::string> expected{
                "first-" + std::to_string(trial), std::string(16384, 'x'), "last"};
            for (const auto &s : expected) guest.queue(s);
            std::optional<net::Channel> host;
            std::vector<std::string> arrived, replies;
            auto until = std::chrono::steady_clock::now() + 3s;
            while (std::chrono::steady_clock::now() < until && replies.size() < expected.size()) {
                if (!host) host = listener.acceptOne();
                if (host) {
                    for (const auto &s : host->poll()) {
                        arrived.push_back(s);
                        host->queue(s);
                    }
                }
                for (const auto &s : guest.poll()) replies.push_back(s);
                std::this_thread::sleep_for(1ms);
            }
            if (arrived != expected || replies != expected)
                throw std::runtime_error("TCP loopback: missing or misordered frames");
        }
        std::cout << "8 TCP loopback connections passed, including pre-connect queue and multiframe echo\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
