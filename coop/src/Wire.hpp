#pragma once

#include "coop/LanSession.hpp"

#include <string_view>

namespace coop::wire {

constexpr std::size_t kMaxPayload = 64 * 1024;

struct Hello {};
struct ChooseHero { Hero hero; };
struct Ready { bool ready; };
struct Move {
    std::uint32_t revision;
    BattleAction action;
};
struct Notice { std::string text; };

using Message = std::variant<Hello, ChooseHero, Ready, Move, Snapshot, Notice>;

std::string encode(const Message& message);
Message decode(std::string_view payload);

}  // namespace coop::wire
