#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace ember::lan {
struct LanAddress {
    std::string ip;
    bool physical, gateway, wifi;
    unsigned long metric;
};

// Prefer real network interfaces even when a VPN owns the default route.
// Never prioritize an address by its prefix: campus WLANs can use 100.64/10.
inline std::string roomAddresses(std::vector<LanAddress> all) {
    std::stable_sort(all.begin(), all.end(), [](const LanAddress &a, const LanAddress &b) {
        if (a.physical != b.physical) return a.physical;
        if (a.gateway != b.gateway) return a.gateway;
        if (a.wifi != b.wifi) return a.wifi;
        return a.metric < b.metric;
    });
    std::string first;
    for (const auto &item : all) {
        if (!item.physical) continue;
        if (first.empty()) first = item.ip;
        else if (first != item.ip) return first + " / " + item.ip;
    }
    return first.empty() ? "127.0.0.1" : first;
}
} // namespace ember::lan
