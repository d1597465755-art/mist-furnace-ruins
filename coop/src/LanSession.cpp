#include "coop/LanSession.hpp"

#include "Tcp.hpp"
#include "Wire.hpp"

#include <chrono>
#include <exception>
#include <stdexcept>
#include <utility>

namespace coop {
namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kHandshakeTimeout = std::chrono::seconds(6);

std::size_t seatIndex(Slot slot) {
    return static_cast<std::size_t>(slot);
}

}  // namespace

class LanSession::Impl {
public:
    explicit Impl(BattleFactory factory) : factory_(std::move(factory)) {}

    bool createRoom(std::uint16_t port) {
        if (mode_ != Connection::Offline) {
            show("Leave the current room first");
            return false;
        }
        try {
            listener_.emplace(port);
        } catch (const std::exception& error) {
            show(error.what());
            return false;
        }
        mode_ = Connection::Hosting;
        state_ = {};
        state_.seats[0] = {true, false, Hero::Sentinel};
        state_.seats[1].hero = Hero::Alchemist;
        show({});
        publish();
        return true;
    }

    bool joinRoom(const std::string& ipv4, std::uint16_t port) {
        if (mode_ != Connection::Offline) {
            show("Leave the current room first");
            return false;
        }
        try {
            channel_ = tcp::Channel::connect(ipv4, port);
            queue(wire::Hello{});
        } catch (const std::exception& error) {
            channel_.reset();
            show(error.what());
            return false;
        }
        state_ = {};
        mode_ = Connection::Joining;
        handshakeDue_ = Clock::now() + kHandshakeTimeout;
        show("Connecting to " + ipv4 + ":" + std::to_string(port));
        return true;
    }

    void leave() {
        channel_.reset();
        listener_.reset();
        battle_.reset();
        state_ = {};
        mode_ = Connection::Offline;
        show({});
        ++changes_;
    }

    void poll() {
        if (listener_) {
            try {
                auto candidate = listener_->acceptOne();
                if (candidate && !channel_ && state_.phase == Phase::Lobby) {
                    channel_ = std::move(candidate);
                    handshakeDue_ = Clock::now() + kHandshakeTimeout;
                }
            } catch (const std::exception& error) {
                show(error.what());
            }
        }
        if (!channel_) {
            return;
        }
        try {
            for (const auto& payload : channel_->poll()) {
                receive(wire::decode(payload));
            }
            if (channel_->peerClosed()) {
                drop(mode_ == Connection::Joining
                    ? "Connection closed before joining. The room may be full"
                    : "Connection closed by the other computer");
            } else if (awaitingHandshake() && Clock::now() >= handshakeDue_) {
                drop("Room connection timed out. Check the address, port and network");
            }
        } catch (const std::exception& error) {
            drop(error.what());
        }
    }

    void localCommand(const wire::Message& message) {
        if (mode_ != Connection::Hosting && mode_ != Connection::Guest) {
            show("Join or create a room first");
            return;
        }
        show({});
        try {
            if (mode_ == Connection::Guest) {
                queue(message);
            } else {
                command(Slot::Host, message);
            }
        } catch (const std::exception& error) {
            drop(error.what());
        }
    }

    void chooseEnemy(EnemyKind enemy) {
        if (mode_ != Connection::Hosting || state_.phase != Phase::Lobby) {
            show("The host chooses the enemy in the lobby");
            return;
        }
        if (enemy > EnemyKind::FurnaceHeart) {
            show("Unknown enemy");
            return;
        }
        if (state_.enemy != enemy) {
            state_.enemy = enemy;
            clearReady();
            publishFromHost();
        }
    }

    void startBattle() {
        if (mode_ != Connection::Hosting || state_.phase != Phase::Lobby) {
            show("The host starts the battle from the lobby");
            return;
        }
        for (const auto& seat : state_.seats) {
            if (!seat.occupied || !seat.ready) {
                show("Both players must be present and ready");
                return;
            }
        }
        try {
            if (!factory_) {
                show("No battle factory was configured for the host");
                return;
            }
            battle_ = factory_({{state_.seats[0].hero, state_.seats[1].hero}, state_.enemy});
        } catch (const std::exception& error) {
            show(error.what());
            return;
        }
        if (!battle_) {
            show("The battle could not be created");
            return;
        }
        publishFromHost();
    }

    void returnToLobby() {
        if (mode_ != Connection::Hosting || state_.phase != Phase::Finished) {
            show("The host can reopen the lobby after the battle");
            return;
        }
        battle_.reset();
        clearReady();
        publishFromHost();
    }

    [[nodiscard]] Slot localSlot() const {
        if (mode_ == Connection::Hosting) {
            return Slot::Host;
        }
        return mode_ == Connection::Guest ? Slot::Guest : Slot::None;
    }

    [[nodiscard]] std::uint16_t listeningPort() const {
        return listener_ ? listener_->port() : 0;
    }

    Connection mode_ = Connection::Offline;
    Snapshot state_;
    std::string notice_;
    std::uint64_t changes_ = 0;

private:
    void show(std::string text) {
        if (notice_ != text) {
            notice_ = std::move(text);
            ++changes_;
        }
    }

    void queue(const wire::Message& message) {
        channel_->queue(wire::encode(message));
    }

    void clearReady() {
        for (auto& seat : state_.seats) {
            seat.ready = false;
        }
    }

    void publish() {
        if (battle_) {
            state_.battle = battle_->view(Slot::Host);
            state_.phase = state_.battle->outcome == Outcome::Ongoing
                ? Phase::Battle : Phase::Finished;
        } else {
            state_.battle.reset();
            state_.phase = Phase::Lobby;
        }
        ++state_.revision;
        ++changes_;
        if (channel_ && state_.seats[1].occupied) {
            Snapshot guest = state_;
            if (battle_) {
                guest.battle = battle_->view(Slot::Guest);
            }
            queue(guest);
        }
    }

    void publishFromHost() {
        show({});
        try {
            publish();
        } catch (const std::exception& error) {
            drop(error.what());
        }
    }

    [[nodiscard]] bool awaitingHandshake() const {
        return mode_ == Connection::Joining ||
            (mode_ == Connection::Hosting && !state_.seats[1].occupied);
    }

    void receive(wire::Message message) {
        if (mode_ == Connection::Hosting) {
            if (!state_.seats[1].occupied) {
                if (!std::holds_alternative<wire::Hello>(message)) {
                    throw std::runtime_error("Expected a room join request");
                }
                state_.seats[1] = {true, false, Hero::Alchemist};
                show({});
                publish();
            } else {
                command(Slot::Guest, message);
            }
            return;
        }
        if (auto* snapshot = std::get_if<Snapshot>(&message)) {
            if (snapshot->revision <= state_.revision || !snapshot->seats[0].occupied ||
                !snapshot->seats[1].occupied ||
                (mode_ == Connection::Joining && snapshot->phase != Phase::Lobby)) {
                throw std::runtime_error("Unexpected room state from host");
            }
            state_ = std::move(*snapshot);
            mode_ = Connection::Guest;
            show({});
            ++changes_;
        } else if (const auto* error = std::get_if<wire::Notice>(&message)) {
            show(error->text);
        } else {
            throw std::runtime_error("Unexpected room message from host");
        }
    }

    void reject(Slot actor, std::string text) {
        if (actor == Slot::Host) {
            show(std::move(text));
        } else {
            queue(wire::Notice{std::move(text)});
        }
    }

    void command(Slot actor, const wire::Message& message) {
        if (const auto* move = std::get_if<wire::Move>(&message)) {
            if (state_.phase != Phase::Battle) {
                reject(actor, "The battle is not in progress");
                return;
            }
            if (move->revision != state_.revision) {
                reject(actor, "The battle has changed. Use the latest view");
                return;
            }
            auto error = battle_->apply(actor, move->action);
            if (!error.empty()) {
                reject(actor, std::move(error));
                return;
            }
            publish();
            return;
        }
        if (!std::holds_alternative<wire::ChooseHero>(message) &&
            !std::holds_alternative<wire::Ready>(message)) {
            throw std::runtime_error("Unexpected command from player");
        }
        if (state_.phase != Phase::Lobby) {
            reject(actor, "This action is available in the lobby");
            return;
        }
        auto& seat = state_.seats[seatIndex(actor)];
        if (const auto* selection = std::get_if<wire::ChooseHero>(&message)) {
            if (selection->hero > Hero::Alchemist) {
                reject(actor, "Unknown hero");
                return;
            }
            if (seat.hero == selection->hero) {
                return;
            }
            seat.hero = selection->hero;
            seat.ready = false;
        } else {
            const auto ready = std::get<wire::Ready>(message).ready;
            if (seat.ready == ready) {
                return;
            }
            seat.ready = ready;
        }
        publish();
    }

    void drop(std::string reason) {
        channel_.reset();
        if (mode_ == Connection::Hosting) {
            const bool occupied = state_.seats[1].occupied;
            state_.seats[1] = {false, false, Hero::Alchemist};
            if (occupied || state_.phase == Phase::Battle) {
                clearReady();
                if (state_.phase == Phase::Finished) {
                    ++state_.revision;
                    ++changes_;
                } else {
                    battle_.reset();
                    publish();
                }
            }
            show(std::move(reason));
            return;
        }
        mode_ = Connection::Offline;
        if (state_.phase != Phase::Finished) {
            state_ = {};
        }
        show(std::move(reason));
        ++changes_;
    }

    BattleFactory factory_;
    std::unique_ptr<Battle> battle_;
    std::optional<tcp::Listener> listener_;
    std::optional<tcp::Channel> channel_;
    Clock::time_point handshakeDue_{};
};

LanSession::LanSession(BattleFactory factory)
    : impl_(std::make_unique<Impl>(std::move(factory))) {}

LanSession::~LanSession() = default;

bool LanSession::createRoom(std::uint16_t port) { return impl_->createRoom(port); }
bool LanSession::joinRoom(const std::string& ipv4, std::uint16_t port) {
    return impl_->joinRoom(ipv4, port);
}
void LanSession::leave() { impl_->leave(); }
void LanSession::poll() { impl_->poll(); }
void LanSession::chooseHero(Hero hero) { impl_->localCommand(wire::ChooseHero{hero}); }
void LanSession::chooseEnemy(EnemyKind enemy) { impl_->chooseEnemy(enemy); }
void LanSession::setReady(bool ready) { impl_->localCommand(wire::Ready{ready}); }
void LanSession::startBattle() { impl_->startBattle(); }
void LanSession::playCard(std::uint32_t revision, std::uint32_t cardId, std::uint32_t targetId) {
    impl_->localCommand(wire::Move{revision, PlayCard{cardId, targetId}});
}
void LanSession::endTurn(std::uint32_t revision) {
    impl_->localCommand(wire::Move{revision, EndTurn{}});
}
void LanSession::returnToLobby() { impl_->returnToLobby(); }

Connection LanSession::connection() const { return impl_->mode_; }
Slot LanSession::localSlot() const { return impl_->localSlot(); }
std::uint16_t LanSession::listeningPort() const { return impl_->listeningPort(); }
const Snapshot& LanSession::snapshot() const { return impl_->state_; }
const std::string& LanSession::notice() const { return impl_->notice_; }
std::uint64_t LanSession::changeCount() const { return impl_->changes_; }

}  // namespace coop
