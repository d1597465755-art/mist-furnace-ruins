#include "Tcp.hpp"
#include "Link.hpp"
#include "Addresses.hpp"
#include <cwctype>
#include "Wire.hpp"
#include <chrono>
#include <deque>
#include <stdexcept>
#ifdef _WIN32
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#endif

namespace ember::lan {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto hello = "EMBER_EXPEDITION_5";
constexpr auto ping = "KEEP";
std::string localIPv4() {
    std::vector<LanAddress> addresses;
    auto add = [&](in_addr ip, bool physical, bool gateway, bool wifi, unsigned long metric) {
        char name[INET_ADDRSTRLEN] = {};
        if (!inet_ntop(AF_INET, &ip, name, sizeof name)) return;
        std::string value = name;
        if (value.rfind("127.", 0) == 0 || value.rfind("169.254.", 0) == 0 || value == "0.0.0.0") return;
        addresses.push_back({value, physical, gateway, wifi, metric});
    };
#ifdef _WIN32
    ULONG size = 15000;
    constexpr ULONG flags = GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST |
                            GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    for (int attempt = 0; attempt < 3; ++attempt) {
        std::vector<unsigned char> buffer(size);
        auto list = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data());
        const auto result = GetAdaptersAddresses(AF_INET, flags, nullptr, list, &size);
        if (result == ERROR_BUFFER_OVERFLOW) continue;
        if (result != NO_ERROR) break;
        for (auto a = list; a; a = a->Next) {
            if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK ||
                a->IfType == IF_TYPE_TUNNEL) continue;
            std::wstring label = a->Description ? a->Description : L"";
            for (auto &ch : label) ch = static_cast<wchar_t>(std::towlower(ch));
            const bool wifi = a->IfType == IF_TYPE_IEEE80211;
            bool physical = wifi || a->IfType == IF_TYPE_ETHERNET_CSMACD;
            for (const auto marker : {L"vmware",L"virtualbox",L"host-only",L"wireguard",L"wintun",
                                      L"tap-windows",L"wi-fi direct",L"zerotier",L"tailscale"})
                if (label.find(marker) != std::wstring::npos) physical = false;
            for (auto u = a->FirstUnicastAddress; u; u = u->Next) {
                auto sa = u->Address.lpSockaddr;
                if (!sa || sa->sa_family != AF_INET || u->DadState != IpDadStatePreferred) continue;
                add(reinterpret_cast<sockaddr_in *>(sa)->sin_addr, physical, a->FirstGatewayAddress != nullptr,
                    wifi, a->Ipv4Metric);
            }
        }
        break;
    }
#else
    ifaddrs *interfaces = nullptr;
    if (getifaddrs(&interfaces) == 0) {
        for (auto *i = interfaces; i; i = i->ifa_next) {
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP))
                add(reinterpret_cast<sockaddr_in *>(i->ifa_addr)->sin_addr, true, false, false, 0);
        }
        freeifaddrs(interfaces);
    }
#endif
    return roomAddresses(std::move(addresses));
}
} // namespace

struct Link::Impl {
    std::optional<tcp::Listener> listener;
    std::optional<tcp::Channel> channel;
    std::optional<Party> party;
    std::deque<Snapshot> inbox;
    std::string address;
    bool welcomed = false;
    uint64_t outstanding = 0;
    Clock::time_point heard = Clock::now(), sent = heard;

    void push(Snapshot state) {
        if (inbox.size() >= 64) throw std::runtime_error("room backlog");
        inbox.push_back(std::move(state));
    }
    void publish() {
        push(party->view(0));
        if (welcomed) channel->queue(wire::encode(party->view(1)));
    }
    void process(const std::string &packet) {
        if (!welcomed && party) {
            if (packet != hello) throw std::runtime_error("room handshake");
            welcomed = true;
            party->connect(true);
            publish();
        } else if (packet == ping && welcomed) {
            return;
        } else if (party) {
            const auto error = party->apply(1, wire::request(packet));
            if (error.empty())
                publish();
            else {
                auto state = party->view(1);
                state.error = error;
                state.enemyPhase = false;
                state.played = -1;
                channel->queue(wire::encode(state));
            }
        } else {
            auto state = wire::snapshot(packet);
            if (state.seat != 1 || !state.connected) throw std::runtime_error("wrong seat");
            welcomed = true;
            push(std::move(state));
        }
    }
    void poll() {
        const auto now = Clock::now();
        if (listener) {
            auto next = listener->acceptOne();
            if (next && !channel) {
                channel = std::move(next);
                heard = sent = now;
            } // Extra connections close here.
        }
        if (!channel) return;
        // Deliver the final result even if the other player closed immediately.
        if (channel->peerClosed() && !inbox.empty()) return;
        try {
            auto packets = channel->poll();
            for (const auto &packet : packets) {
                process(packet);
                heard = now;
            }
            if (channel->peerClosed() && !inbox.empty()) return;
            if (channel->peerClosed()) throw std::runtime_error("peer left");
            if (now - heard > std::chrono::seconds(welcomed ? 25 : 8)) {
                if (!welcomed) throw JoinError("连接超时。检查房主 IP、同网设备能否互访及防火墙 TCP 42760。");
                throw std::runtime_error("peer timed out");
            }
            if (welcomed && now - sent > std::chrono::seconds(2)) {
                channel->queue(ping);
                sent = now;
            }
        } catch (const std::exception &) {
            if (!party || party->view(0).self.phase != Phase::Menu) throw;
            channel.reset();
            welcomed = false;
            party->connect(false);
            publish();
        }
    }
};

Link::Link() = default;
Link::~Link() = default;
void Link::host(uint16_t requested) {
    auto p = std::make_unique<Impl>();
    p->listener.emplace(requested);
    p->address = localIPv4();
    p->party.emplace(static_cast<uint32_t>(Clock::now().time_since_epoch().count()));
    p->publish();
    impl_ = std::move(p);
}
uint16_t Link::boundPort() const {
    return impl_ && impl_->listener ? impl_->listener->port() : 0;
}
void Link::join(const std::string &address, uint16_t requested) {
    auto p = std::make_unique<Impl>();
    p->address = address;
    p->channel = tcp::Channel::connect(address, requested);
    p->channel->queue(hello);
    impl_ = std::move(p);
}
void Link::close() {
    impl_.reset();
}
void Link::poll() {
    if (impl_) impl_->poll();
}
std::string Link::address() const {
    return impl_ ? impl_->address : "";
}
bool Link::pending() const {
    return impl_ && impl_->outstanding;
}
std::optional<Snapshot> Link::next() {
    if (!impl_ || impl_->inbox.empty()) return {};
    Snapshot s = std::move(impl_->inbox.front());
    impl_->inbox.pop_front();
    if (s.ticket != impl_->outstanding || !s.error.empty()) impl_->outstanding = 0;
    return s;
}
bool Link::submit(const Request &a) {
    if (!impl_ || pending()) return false;
    if (impl_->party) {
        auto error = impl_->party->apply(0, a);
        if (error.empty())
            impl_->publish();
        else {
            auto state = impl_->party->view(0);
            state.error = error;
            state.enemyPhase = false;
            state.played = -1;
            impl_->push(std::move(state));
            return false;
        }
    } else {
        if (!impl_->welcomed) return false;
        impl_->channel->queue(wire::encode(a));
        impl_->outstanding = a.ticket;
    }
    return true;
}
} // namespace ember::lan
