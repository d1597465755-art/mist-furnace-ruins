// Optional two-process expedition check. Run against another test peer on a
// trusted LAN, never against a live player's room. No UI or persistent saves.
#include "lan/Link.hpp"
#include "../Bot.hpp"
#include <chrono>
#include <iostream>
#include <thread>

using namespace ember;
using namespace ember::lan;
using namespace std::chrono_literals;

int main(int argc, char **argv) {
    const bool host = argc == 2 && std::string(argv[1]) == "host";
    if (!host && !(argc == 3 && std::string(argv[1]) == "join")) {
        std::cerr << "lan_peer host   OR   lan_peer join <host IPv4>\n";
        return 2;
    }
    try {
        Link link;
        if (host) {
            link.host();
            std::cout << "Listening on TCP " << link.boundPort() << std::endl;
        } else link.join(argv[2]);
        int played = 0;
        bool entered = false, rewarded = false;
        uint64_t lastSent = 0;
        auto until = std::chrono::steady_clock::now() + 100s;
        while (std::chrono::steady_clock::now() < until) {
            link.poll();
            while (auto received = link.next()) {
                const auto &v = *received;
                if (!v.error.empty()) throw std::runtime_error(v.error);
                if (!v.connected || link.pending() || v.ticket == lastSent) continue;
                const auto &s = v.self;
                if (s.phase == Phase::Battle && v.active != v.seat && !s.hand.empty())
                    throw std::runtime_error("Unexpected hand on inactive seat");
                auto send = [&](Request r) {
                    if (!link.submit(r)) throw std::runtime_error("Request rejected");
                    lastSent = v.ticket;
                };
                if (s.phase == Phase::Menu && !v.ready) {
                    send({v.ticket,Op::Ready,1});
                } else if (s.phase == Phase::Map && !v.waiting) {
                    if (entered && rewarded) {
                        if (!played) throw std::runtime_error("No local play observed");
                        std::cout << "PASS seat=" << v.seat << " stage=" << s.stage
                                  << " localPlays=" << played << " P1=" << (host?s.hp:v.mate.hp)
                                  << " P2=" << (host?v.mate.hp:s.hp) << std::endl;
                        // Flush the final host snapshot before closing the channel.
                        if (host) {
                            link.poll();
                            std::this_thread::sleep_for(200ms);
                        }
                        return 0;
                    }
                    if (host && !entered) send({v.ticket,Op::Route,0});
                } else if (s.phase == Phase::Battle) {
                    entered = true;
                    if (v.active == v.seat) {
                        auto r=bot::choose(v);
                        if (r.op==Op::Play) ++played;
                        send(r);
                    }
                } else if (s.phase == Phase::Reward) {
                    rewarded = true;
                    send(bot::choose(v));
                } else if (s.phase == Phase::Defeat) {
                    throw std::runtime_error("Defeat");
                }
            }
            std::this_thread::sleep_for(8ms);
        }
        throw std::runtime_error("Timed out");
    } catch(const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
