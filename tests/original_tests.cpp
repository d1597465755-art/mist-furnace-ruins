#include "../src/Battle.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace adventure;

void expect(bool condition, const char* description) {
    if (!condition) throw std::runtime_error(description);
}

Error play(Battle& battle, std::size_t player, Card card) {
    const auto view = battle.view(player);
    const auto match = std::find(view.ownHand.begin(), view.ownHand.end(), card);
    expect(match != view.ownHand.end(), "card in hand");
    return battle.playCard(player, static_cast<std::size_t>(match - view.ownHand.begin()),
                           cardInfo(card).target, view.revision);
}

bool logged(const BattleView& view, const std::string& substring) {
    return std::any_of(view.log.begin(), view.log.end(), [&](const std::string& line) {
        return line.find(substring) != std::string::npos;
    });
}

void validateTurnAndReshuffle() {
    Battle battle({{Hero::Sentinel, {Card::Strike, Card::Brace, Card::Sweep}, {}, {}}},
                  Enemy::RidgeHound, 100);
    auto initial = battle.view(0);
    expect(initial.ownHand.size() == 3, "drawing stops when both piles are empty");
    expect(battle.playCard(0, 8, Target::Enemy, initial.revision) == Error::InvalidCard, "bad card");
    expect(battle.playCard(0, 0,
                          cardInfo(initial.ownHand[0]).target == Target::Self ? Target::Enemy : Target::Self,
                          initial.revision) == Error::WrongTarget, "bad target");
    expect(battle.endTurn(1, initial.revision) == Error::UnknownPlayer, "bad player");
    auto after = battle.view(0);
    expect(after.revision == initial.revision && after.ownHand == initial.ownHand &&
           after.players[0].energy == 3 && after.log == initial.log, "invalid actions change nothing");
    expect(play(battle, 0, Card::Sweep) == Error::None, "play two-cost card");
    expect(play(battle, 0, Card::Strike) == Error::None, "play one-cost card");
    expect(play(battle, 0, Card::Brace) == Error::InsufficientEnergy, "no energy");
    expect(battle.endTurn(0, initial.revision) == Error::StaleTurn, "stale revision");
    expect(battle.endTurn(0, battle.view(0).revision) == Error::None, "end turn");
    after = battle.view(0);
    expect(after.round == 2 && after.ownHand.size() == 3 && after.players[0].energy == 3 &&
           after.players[0].discardCount == 0 && logged(after, "洗牌"), "reshuffle and redraw");
}

void resolveEffectsAndRelics() {
    Battle battle({{Hero::Alchemist, {Card::Venom, Card::Distill},
                    {Relic::BronzeBell, Relic::CopperCoil, Relic::NightLantern}, {}}},
                  Enemy::MossWarden, 100);
    auto view = battle.view(0);
    expect(view.players[0].unit.block == 4, "start relic");
    expect(view.enemyIntent->kind == IntentKind::Attack, "starting intent");
    expect(play(battle, 0, Card::Venom) == Error::None, "apply poison");
    view = battle.view(0);
    expect(view.enemyUnit.poison == 6 && view.enemyIntent->kind == IntentKind::Purge,
           "poison relic and dynamic enemy intent");
    expect(play(battle, 0, Card::Distill) == Error::None, "distill");
    view = battle.view(0);
    expect(view.enemyUnit.hp == 32 && view.enemyUnit.poison == 3 &&
           view.enemyIntent->kind == IntentKind::Attack, "catalyst updates intent");
    expect(battle.endTurn(0, view.revision) == Error::None, "end two-card turn");
    view = battle.view(0);
    expect(view.enemyUnit.hp == 29 && view.enemyUnit.poison == 2, "poison and decay");
    expect(view.players[0].unit.hp == 48 && view.players[0].unit.block == 0 &&
           logged(view, "夜行灯触发"), "turn-end relic precedes attack");
}

void sentinelAbility() {
    Battle battle({{Hero::Sentinel, {Card::Brace, Card::Bastion, Card::ShieldBash}, {}, {}}},
                  Enemy::RidgeHound, 1);
    expect(play(battle, 0, Card::Bastion) == Error::None, "gain 13 block");
    expect(play(battle, 0, Card::ShieldBash) == Error::None, "shield bash");
    expect(battle.view(0).enemyUnit.hp == 19, "shield added to damage");
    expect(battle.endTurn(0, battle.view(0).revision) == Error::None, "enemy responds");
    expect(battle.view(0).players[0].unit.block == 3, "half of 13 minus 7 retained");
}

void playerPoisonAndCleanse() {
    Battle battle({{Hero::Sentinel, {Card::Bastion, Card::Antidote}, {}, {}}},
                  Enemy::MossWarden, 1);
    for (int i = 0; i < 3; ++i) {
        expect(play(battle, 0, Card::Bastion) == Error::None, "prepare shield");
        expect(battle.endTurn(0, battle.view(0).revision) == Error::None, "proceed through round");
    }
    auto view = battle.view(0);
    expect(view.players[0].unit.hp == 51 && view.players[0].unit.poison == 2 &&
           view.players[0].unit.block > 0, "poison bypasses shield");
    expect(play(battle, 0, Card::Antidote) == Error::None, "play antidote");
    expect(battle.view(0).players[0].unit.poison == 0, "antidote cleanses");
}

void twoPlayerVictoryAndLoss() {
    const std::vector<Card> strong{Card::Sweep, Card::Sweep, Card::Sweep};
    Battle duo({{Hero::Sentinel, strong, {}, {}}, {Hero::Alchemist, strong, {}, {}}},
               Enemy::RidgeHound, 1);
    expect(duo.view(1).ownHand.empty(), "other player hand not visible");
    expect(duo.endTurn(1, 0) == Error::NotYourTurn, "second player waits");
    int successfulPlays = 0;
    while (duo.view(0).status == Status::Fighting && successfulPlays < 8) {
        const std::size_t player = *duo.view(0).activePlayer;
        expect(play(duo, player, Card::Sweep) == Error::None, "active player attacks");
        ++successfulPlays;
        if (duo.view(0).status == Status::Fighting) {
            expect(duo.endTurn(player, duo.view(0).revision) == Error::None, "co-op advances");
        }
    }
    expect(duo.view(0).status == Status::Won && successfulPlays == 4, "two-player win");
    expect(duo.endTurn(0, duo.view(0).revision) == Error::Finished, "reject command after win");

    Battle single({{Hero::Alchemist, {}, {}, 1}}, Enemy::RidgeHound, 100);
    expect(single.endTurn(0, 0) == Error::None && single.view(0).status == Status::Lost,
           "loss when last player dies");

    Battle survivor({{Hero::Alchemist, {}, {}, 1}, {Hero::Sentinel, {}, {}, {}}},
                    Enemy::RidgeHound, 100);
    expect(survivor.endTurn(0, 0) == Error::None, "first player ends");
    expect(survivor.endTurn(1, survivor.view(1).revision) == Error::None, "enemy turn");
    const auto view = survivor.view(1);
    expect(view.players[0].unit.hp == 0 && view.activePlayer == 1 && view.round == 2,
           "dead player skipped in co-op");
}

int main() {
    try {
        validateTurnAndReshuffle();
        resolveEffectsAndRelics();
        sentinelAbility();
        playerPoisonAndCleanse();
        twoPlayerVictoryAndLoss();
        std::cout << "Battle core tests passed\n";
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
