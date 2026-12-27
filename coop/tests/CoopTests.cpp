#include "AdventureBattle.hpp"
#include "Wire.hpp"
#include "coop/LanSession.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {

using namespace coop;
using namespace std::chrono_literals;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Predicate>
void until(LanSession& host, LanSession& guest, Predicate done) {
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    do {
        host.poll();
        guest.poll();
        if (done()) {
            return;
        }
        std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    throw std::runtime_error("Timed out waiting for room update. Host: " + host.notice() +
                             ". Guest: " + guest.notice());
}

void sync(LanSession& host, LanSession& guest) {
    until(host, guest, [&] { return guest.snapshot().revision == host.snapshot().revision; });
    auto fromHost = host.snapshot();
    auto fromGuest = guest.snapshot();
    if (fromHost.battle && fromGuest.battle) {
        const auto& hostHand = fromHost.battle->hand;
        const auto& guestHand = fromGuest.battle->hand;
        check(std::none_of(hostHand.begin(), hostHand.end(), [&](const CardView& card) {
            return std::any_of(guestHand.begin(), guestHand.end(),
                [&](const CardView& other) { return card.id == other.id; });
        }), "Both views contain the same private card ID");
        fromHost.battle->hand.clear();
        fromGuest.battle->hand.clear();
    }
    check(wire::encode(fromHost) == wire::encode(fromGuest), "Public state differs");
}

void checkWire() {
    const auto encoded = wire::encode(wire::Move{724, PlayCard{12, 1}});
    const auto move = std::get<wire::Move>(wire::decode(encoded));
    check(move.revision == 724 && std::get<PlayCard>(move.action).cardId == 12,
          "Round-trip changed a command");
    auto incompatible = encoded;
    incompatible[0] = 1;  // The original C package cannot read v2 snapshots.
    for (const auto& invalid : {incompatible, encoded.substr(0, encoded.size() - 1),
                                encoded + "x"}) {
        bool rejected = false;
        try {
            static_cast<void>(wire::decode(invalid));
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        check(rejected, "Invalid room message was accepted");
    }
}

void checkIntent() {
    const std::array heroes{Hero::Sentinel, Hero::Alchemist};
    auto hound = createAdventureBattle({heroes, EnemyKind::RidgeHound});
    const auto opening = hound->view(Slot::Host).enemies.front().intent;
    check(opening.kind == IntentKind::Attack && opening.amount == 7 && opening.targets[1],
          "Ridge Hound's opening attack was mapped incorrectly");

    auto boss = createAdventureBattle({heroes, EnemyKind::FurnaceHeart});
    auto warden = createAdventureBattle({heroes, EnemyKind::MossWarden});
    for (auto* battle : {boss.get(), warden.get()}) {
        check(battle->apply(Slot::Host, EndTurn{}).empty(), "Host could not end its turn");
        check(battle->apply(Slot::Guest, EndTurn{}).empty(), "Guest could not end its turn");
        check(battle->view(Slot::Host).enemies.front().intent.kind == IntentKind::Guard,
              "The second-round guard was not mapped");
        check(battle->apply(Slot::Host, EndTurn{}).empty(), "Host could not end turn two");
        check(battle->apply(Slot::Guest, EndTurn{}).empty(), "Guest could not end turn two");
    }
    const auto heavy = boss->view(Slot::Host).enemies.front().intent;
    const auto toxic = warden->view(Slot::Host).enemies.front().intent;
    check(heavy.kind == IntentKind::Attack && heavy.amount == 17 && !heavy.hint.empty(),
          "Furnace Heart's heavy strike was not mapped");
    check(toxic.kind == IntentKind::Attack && toxic.amount == 8 && toxic.poisonOnHit == 3,
          "Moss Warden's attack lost its poison preview");
}

void checkRoom(const std::string& address) {
    LanSession host(createAdventureBattle);
    LanSession guest;
    check(host.createRoom(0), "Could not listen on an automatically assigned port");
    const auto port = host.listeningPort();
    check(port != 0, "No port assigned");
    check(!guest.joinRoom("invalid-ip", port), "Accepted invalid address");
    host.startBattle();
    check(host.snapshot().phase == Phase::Lobby && !host.notice().empty(),
          "Host started without a guest");
    check(guest.joinRoom(address, port), "Could not initiate connection");
    until(host, guest, [&] { return guest.connection() == Connection::Guest; });
    sync(host, guest);

    LanSession extra;
    check(extra.joinRoom(address, port), "Could not try to enter a full room");
    until(host, extra, [&] { return extra.connection() == Connection::Offline; });
    check(host.snapshot().seats[1].occupied, "An extra client replaced the existing guest");

    guest.setReady(true);
    until(host, guest, [&] { return host.snapshot().seats[1].ready; });
    guest.chooseHero(Hero::Sentinel);
    until(host, guest, [&] { return host.snapshot().seats[1].hero == Hero::Sentinel; });
    check(!host.snapshot().seats[1].ready, "Changing hero did not clear ready");
    guest.chooseHero(Hero::Alchemist);
    guest.setReady(true);
    until(host, guest, [&] { return host.snapshot().seats[1].ready; });
    host.setReady(true);
    host.chooseEnemy(EnemyKind::MossWarden);
    sync(host, guest);
    check(!guest.snapshot().seats[0].ready && !guest.snapshot().seats[1].ready,
          "Changing enemy did not clear both ready flags");
    host.setReady(true);
    guest.setReady(true);
    until(host, guest, [&] { return host.snapshot().seats[1].ready; });
    host.startBattle();
    sync(host, guest);

    auto revision = host.snapshot().revision;
    check(host.snapshot().phase == Phase::Battle && guest.snapshot().phase == Phase::Battle,
          "Both players did not enter the battle");
    const auto& opening = host.snapshot().battle->hand;
    check(opening.size() == 5 && guest.snapshot().battle->hand.empty(),
          "Guest received the active host's opening hand");
    const auto hostCard = *std::find_if(opening.begin(), opening.end(),
                                       [](const CardView& card) { return card.cost > 0; });
    guest.endTurn(revision);
    until(host, guest, [&] { return guest.notice() == "当前不是你的回合"; });
    host.playCard(revision, 129, 1);
    check(host.notice() == "手牌中没有这张牌", "Host could play a guest card");
    host.playCard(revision, hostCard.id, 99);
    check(host.notice() == "目标不符合该牌的要求", "Accepted an invalid target");
    check(host.snapshot().revision == revision && host.snapshot().battle->players[0].energy == 3,
          "Rejected commands changed battle state");

    host.playCard(revision, hostCard.id, hostCard.targetsEnemy ? 1 : 0);
    sync(host, guest);
    check(guest.snapshot().battle->players[0].energy == 3 - hostCard.cost,
          "Guest did not receive the new energy value");
    host.endTurn(revision);
    check(host.notice() == "The battle has changed. Use the latest view",
          "Accepted a stale command");
    host.endTurn(host.snapshot().revision);
    sync(host, guest);
    check(guest.snapshot().battle->hand.size() == 5 && host.snapshot().battle->hand.empty(),
          "Host received the active guest's hand");
    const auto guestCard = guest.snapshot().battle->hand.front();
    revision = guest.snapshot().revision;
    guest.playCard(revision, guestCard.id, guestCard.targetsEnemy ? 1 : 0);
    guest.endTurn(revision);
    until(host, guest, [&] {
        return guest.notice() == "The battle has changed. Use the latest view";
    });
    sync(host, guest);
    check(guest.snapshot().battle->active == Slot::Guest, "Duplicate revision ended guest turn");

    bool sawPurge = false;
    for (int step = 0; step < 100 && host.snapshot().phase == Phase::Battle; ++step) {
        const bool hostTurn = host.snapshot().battle->active == Slot::Host;
        auto& actor = hostTurn ? host : guest;
        const auto& view = *actor.snapshot().battle;
        const auto& enemy = view.enemies.front();
        sawPurge |= enemy.intent.kind == IntentKind::Purge && enemy.intent.amount == 3;
        const int energy = view.players[hostTurn ? 0 : 1].energy;
        const auto playable = [energy](const CardView& item) {
            return item.cost <= energy && item.targetsEnemy;
        };
        auto card = std::find_if(view.hand.begin(), view.hand.end(), [&](const CardView& item) {
            return playable(item) && item.name == "腐蚀雾";
        });
        if (card == view.hand.end()) {
            card = std::find_if(view.hand.begin(), view.hand.end(), playable);
        }
        const auto before = actor.snapshot().revision;
        if (card != view.hand.end()) {
            actor.playCard(before, card->id, enemy.id);
        } else {
            actor.endTurn(before);
        }
        until(host, guest, [&] { return host.snapshot().revision > before; });
        sync(host, guest);
    }
    check(sawPurge, "Did not synchronize the Moss Warden's updated purge intent");
    check(host.snapshot().phase == Phase::Finished && guest.snapshot().phase == Phase::Finished &&
          guest.snapshot().battle->outcome == Outcome::Victory,
          "Both computers did not receive the same victory");

    host.returnToLobby();
    sync(host, guest);
    check(!host.snapshot().seats[1].ready && !guest.snapshot().seats[0].ready,
          "Rematch readiness was not reset");
    host.setReady(true);
    guest.setReady(true);
    until(host, guest, [&] { return host.snapshot().seats[1].ready; });
    host.startBattle();
    sync(host, guest);
    guest.leave();
    until(host, guest, [&] { return !host.snapshot().seats[1].occupied; });
    check(host.snapshot().phase == Phase::Lobby && !host.snapshot().battle &&
          !host.snapshot().seats[0].ready, "Guest disconnection left an active battle");
    check(guest.joinRoom(address, port), "Could not reconnect to the open lobby");
    until(host, guest, [&] { return guest.connection() == Connection::Guest; });
    sync(host, guest);
}

void checkFurnaceRoom(const std::string& address) {
    LanSession host(createAdventureBattle);
    LanSession guest;
    check(host.createRoom(0), "Could not start the Furnace room");
    check(guest.joinRoom(address, host.listeningPort()), "Could not join the Furnace room");
    until(host, guest, [&] { return guest.connection() == Connection::Guest; });
    host.chooseEnemy(EnemyKind::FurnaceHeart);
    guest.chooseHero(Hero::Sentinel);
    host.setReady(true);
    guest.setReady(true);
    until(host, guest, [&] { return host.snapshot().seats[1].ready; });
    host.startBattle();
    sync(host, guest);

    const auto advance = [&](const auto& send) {
        const auto before = host.snapshot().revision;
        send(before);
        until(host, guest, [&] { return host.snapshot().revision > before; });
        sync(host, guest);
    };
    const auto end = [&](LanSession& actor) {
        advance([&](auto revision) { actor.endTurn(revision); });
    };
    const auto enemy = [&] { return guest.snapshot().battle->enemies.front(); };

    end(host);
    end(guest);
    check(enemy().intent.kind == IntentKind::Guard && enemy().intent.amount == 17 &&
              enemy().intent.hint.find("蓄压") != std::string::npos,
          "Guest did not see the Furnace shield warning");
    end(host);
    end(guest);
    check(enemy().stats.block == 17 && enemy().intent.amount == 17 &&
              enemy().intent.hint.find("打破剩余护盾") != std::string::npos,
          "The full-pressure strike did not reach the guest");

    const auto play = [&](LanSession& actor, const char* name) {
        const auto& hand = actor.snapshot().battle->hand;
        const auto it = std::find_if(hand.begin(), hand.end(), [&](const CardView& card) {
            return card.name == name;
        });
        if (it == hand.end()) return false;
        const auto card = *it;
        advance([&](auto revision) {
            actor.playCard(revision, card.id, card.targetsEnemy ? enemy().id : 0);
        });
        return true;
    };
    const auto helpBreak = [&](LanSession& actor) {
        // Two Sentinels each draw at least two attacks: their decks have only
        // three non-attacks. If there is no Strike, Brace buffs Shield Bash.
        const auto& hand = actor.snapshot().battle->hand;
        if (std::none_of(hand.begin(), hand.end(), [](const CardView& card) {
                return card.name == "攻击";
            })) {
            check(play(actor, "防御"), "Could not buff Shield Bash");
        }
        for (int i = 0; i < 2 && enemy().stats.block > 0; ++i) {
            check(play(actor, "攻击") || play(actor, "壁垒冲撞") || play(actor, "反突"),
                  "Could not attack the pressure shield");
        }
    };

    helpBreak(host);
    check(enemy().stats.block > 0 && enemy().stats.block < 17 && enemy().intent.amount == 17,
          "Partial shield damage did not preserve the heavy strike");
    end(host);
    helpBreak(guest);
    const auto weakened = enemy();
    check(weakened.stats.block == 0 && weakened.intent.amount == 8 &&
              weakened.intent.hint.find("护盾已击破") != std::string::npos,
          "The remote shield break did not weaken the strike on both seats");
    const auto before = guest.snapshot().battle.value();
    check(weakened.intent.targets[0] != weakened.intent.targets[1], "Expected one strike target");
    const auto target = weakened.intent.targets[0] ? 0 : 1;
    const auto& stats = before.players[target].stats;
    const int lanternBlock = target == 1 && before.hand.size() <= 3 ? 3 : 0;
    end(guest);
    const auto& after = guest.snapshot().battle.value();
    check(after.round == 4 && after.players[target].stats.hp ==
              stats.hp - std::max(0, 8 - stats.block - lanternBlock),
          "The damage did not match the last synchronized intent");
}

void checkV9Room(const std::string& address) {
    using ACard = adventure::Card;
    using AEnemy = adventure::Enemy;
    LanSession host([](const BattleSetup& setup) {
        return createAdventureEncounterBattle(setup,
            {{AEnemy::RidgeHound, 24, 3}, {AEnemy::MossWarden, 3, 3}, {AEnemy::FurnaceHeart, 20, 3}},
            {std::vector{ACard::ShieldEdge, ACard::ShieldEdge}, std::vector{ACard::ToxicLance}});
    });
    LanSession guest;
    check(host.createRoom(0) && guest.joinRoom(address, host.listeningPort()),
          "Could not connect the three-enemy room");
    until(host, guest, [&] { return guest.connection() == Connection::Guest; });
    host.setReady(true);
    guest.setReady(true);
    until(host, guest, [&] { return host.snapshot().seats[1].ready; });
    host.startBattle();
    sync(host, guest);
    const auto& opening = *guest.snapshot().battle;
    check(opening.enemies.size() == 3 && opening.enemies[1].id == 2 &&
          opening.enemies[2].id == 3 && opening.hand.empty(), "Incorrect opening enemy IDs or private hand");

    auto before = host.snapshot().revision;
    const auto hostCard = host.snapshot().battle->hand.front();
    check(hostCard.name == "盾锋", "Host did not receive a V9 card");
    host.playCard(before, hostCard.id, 2);
    sync(host, guest);
    const auto& result = *guest.snapshot().battle;
    check(result.enemies[0].stats.hp == 36 && result.enemies[1].stats.hp == 0 &&
          result.enemies[2].stats.hp == 30 && result.players[0].stats.block == 8 &&
          result.outcome == Outcome::Ongoing, "V9 Shield Edge hit the wrong target or lost its block");

    before = host.snapshot().revision;
    host.playCard(before, host.snapshot().battle->hand.front().id, 2);
    check(host.snapshot().revision == before && host.notice() == "目标不符合该牌的要求",
          "The host accepted a dead target");
    host.endTurn(before);
    sync(host, guest);
    const auto guestCard = guest.snapshot().battle->hand.front();
    check(guestCard.name == "蚀骨针" && host.snapshot().battle->hand.empty(),
          "Guest did not privately receive its V9 card");
    before = guest.snapshot().revision;
    guest.playCard(before, guestCard.id, 3);
    until(host, guest, [&] { return host.snapshot().revision > before; });
    sync(host, guest);
    const auto& after = *guest.snapshot().battle;
    check(after.enemies[0].stats.hp == 36 && after.enemies[1].id == 2 &&
          after.enemies[1].stats.hp == 0 && after.enemies[2].id == 3 &&
          after.enemies[2].stats.hp == 22 && after.enemies[2].stats.poison == 4,
          "Guest's V9 damage or relic poison targeted the wrong enemy");
}

void checkDefeat() {
    auto battle = createAdventureBattle({{Hero::Alchemist, Hero::Sentinel}, EnemyKind::RidgeHound});
    for (int turn = 0; turn < 30; ++turn) {
        const auto view = battle->view(Slot::Host);
        if (view.outcome != Outcome::Ongoing) {
            check(view.outcome == Outcome::Defeat &&
                  view.players[0].stats.hp == 0 && view.players[1].stats.hp == 0,
                  "Defeat ended with a living player");
            return;
        }
        check(battle->apply(view.active, EndTurn{}).empty(), "Could not end the active turn");
    }
    throw std::runtime_error("Battle did not end in defeat when both players passed");
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        const std::string address = argc > 1 ? argv[1] : "127.0.0.1";
        checkWire();
        checkIntent();
        checkRoom(address);
        checkFurnaceRoom(address);
        checkV9Room(address);
        checkDefeat();
        std::cout << "Passed TCP room, battle synchronization, enemy intent and defeat checks via "
                  << address << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
