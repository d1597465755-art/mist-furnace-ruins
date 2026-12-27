#pragma once
#include "Party.hpp"
#include <string_view>

namespace ember::lan::wire {
constexpr std::size_t kMaxPayload = 65536;
std::string encode(const Snapshot &state);
Snapshot snapshot(const std::string &bytes);
std::string encode(Request command);
Request request(const std::string &bytes);
} // namespace ember::lan::wire
