#pragma once

#include "coop/Battle.hpp"

#include <optional>

namespace coop {

constexpr std::uint16_t kDefaultPort = 42760;

enum class Connection { Offline, Hosting, Joining, Guest };
enum class Phase : std::uint8_t { Lobby, Battle, Finished };

struct Seat {
    bool occupied = false;
    bool ready = false;
    Hero hero = Hero::Sentinel;
};

struct Snapshot {
    std::uint32_t revision = 0;
    Phase phase = Phase::Lobby;
    std::array<Seat, kPlayerCount> seats;
    EnemyKind enemy = EnemyKind::RidgeHound;
    std::optional<BattleView> battle;
};

// Run all calls on the same thread. poll() is nonblocking and suitable for
// calling from a scheduled Cocos2d-x update.
class LanSession {
public:
    explicit LanSession(BattleFactory factory = {});
    ~LanSession();

    bool createRoom(std::uint16_t port = kDefaultPort);
    bool joinRoom(const std::string& ipv4, std::uint16_t port = kDefaultPort);
    void leave();
    void poll();

    void chooseHero(Hero hero);
    void chooseEnemy(EnemyKind enemy);
    void setReady(bool ready);
    void startBattle();
    void playCard(std::uint32_t revision, std::uint32_t cardId, std::uint32_t targetId);
    void endTurn(std::uint32_t revision);
    void returnToLobby();

    [[nodiscard]] Connection connection() const;
    [[nodiscard]] Slot localSlot() const;
    [[nodiscard]] std::uint16_t listeningPort() const;
    [[nodiscard]] const Snapshot& snapshot() const;
    [[nodiscard]] const std::string& notice() const;
    [[nodiscard]] std::uint64_t changeCount() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace coop
