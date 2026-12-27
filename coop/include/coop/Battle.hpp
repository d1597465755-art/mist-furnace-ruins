#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace coop {

enum class Slot : std::uint8_t { Host, Guest, None };
enum class Hero : std::uint8_t { Sentinel, Alchemist };
enum class EnemyKind : std::uint8_t { RidgeHound, MossWarden, FurnaceHeart };
enum class IntentKind : std::uint8_t { Wait, Attack, Guard, Purge };
enum class Outcome : std::uint8_t { Ongoing, Victory, Defeat };

constexpr std::size_t kPlayerCount = 2;

struct Vitals {
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    int poison = 0;
};

struct EnemyIntent {
    IntentKind kind = IntentKind::Wait;
    int amount = 0;
    std::array<bool, kPlayerCount> targets{};
    int poisonOnHit = 0;
    std::string hint;
};

struct PlayerView {
    Vitals stats;
    int energy = 0;
    int handSize = 0;
    int drawSize = 0;
    int discardSize = 0;
};

struct EnemyView {
    std::uint32_t id = 0;
    std::string name;
    Vitals stats;
    EnemyIntent intent;
};

struct CardView {
    std::uint32_t id = 0;
    std::string name;
    std::string description;
    int cost = 0;
    bool targetsEnemy = false;
};

struct BattleView {
    int round = 0;
    Slot active = Slot::None;
    Outcome outcome = Outcome::Ongoing;
    std::array<PlayerView, kPlayerCount> players;
    std::vector<EnemyView> enemies;
    std::vector<CardView> hand;
    std::vector<std::string> log;
};

struct BattleSetup {
    std::array<Hero, kPlayerCount> heroes{};
    EnemyKind enemy = EnemyKind::RidgeHound;
};

struct PlayCard {
    std::uint32_t cardId;
    std::uint32_t targetId;  // 0 for a card without an enemy target.
};

struct EndTurn {};
using BattleAction = std::variant<PlayCard, EndTurn>;

class Battle {
public:
    virtual ~Battle() = default;

    // Build a view from one seat's perspective. Include only that seat's hand.
    [[nodiscard]] virtual BattleView view(Slot viewer) const = 0;

    // An empty string means success. A rejected action must leave the battle unchanged.
    [[nodiscard]] virtual std::string apply(Slot actor, const BattleAction& action) = 0;
};

using BattleFactory = std::function<std::unique_ptr<Battle>(const BattleSetup&)>;

const char* name(Slot slot);
const char* name(Hero hero);
const char* name(EnemyKind enemy);
std::string describeIntent(const EnemyIntent& intent);

}  // namespace coop
