#pragma once

#include "../Game.hpp"

namespace ember::lan {
constexpr uint16_t port = 42760;

enum class Op { Role, Ready, Route, Play, End, Reward, Heal, Buy, Leave, Event, Again, Endless, Remove };
struct Request {
    uint64_t ticket;
    Op op;
    int value = 0;
    int target = -1;
};

// Deliberately has no card fields. Only this subset of a teammate is public.
struct Partner {
    int role = 0, hp = 54, maxHp = 54, block = 0, poison = 0, energy = 0;
};
struct Snapshot {
    State self;
    Partner mate;
    uint64_t ticket = 0;
    int seat = 0, active = -1;
    bool connected = false, ready = false, mateReady = false, waiting = false;
    bool enemyPhase = false;
    int played = -1; // An already resolved, public action, never a pending selection.
    std::string error;
};

// Only the host owns a Party. The two campaign inventories share a single Battle.
class Party {
    std::array<Game, 2> runs_;
    std::unique_ptr<adventure::Battle> battle_;
    std::array<bool, 2> ready_{}, endless_{};
    std::array<uint64_t, 2> tickets_{{1, 1}};
    uint32_t seed_;
    bool connected_ = false;
    int active_ = -1, played_ = -1;
    bool enemyPhase_ = false;
    void syncBattle();
    void enter(int node);

  public:
    explicit Party(uint32_t seed);
    void connect(bool present);
    Snapshot view(int seat) const;
    std::string apply(int seat, const Request &action);
};
} // namespace ember::lan
