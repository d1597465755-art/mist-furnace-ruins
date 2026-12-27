#include "Battle.hpp"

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

void interruptFurnacePressure() {
    const PlayerConfig sentinel{Hero::Sentinel, {Card::Strike, Card::Strike}, {}, {}};
    for (bool breakShield : {false, true}) {
        Battle battle({sentinel}, Enemy::FurnaceHeart, 22);
        expect(battle.endTurn(0, 0) == Error::None, "boss attacks in round one");
        expect(battle.view(0).enemyIntent->kind == IntentKind::Guard &&
               battle.view(0).enemyIntent->value == 11, "boss announces charging");
        expect(battle.endTurn(0, 1) == Error::None, "boss raises shield");
        expect(battle.view(0).round == 3 && battle.view(0).enemyUnit.block == 11 &&
               battle.view(0).enemyIntent->value == 17, "full pressure preview");
        expect(play(battle, 0, Card::Strike) == Error::None, "first hit on shield");
        expect(battle.view(0).enemyUnit.block == 5 && battle.view(0).enemyIntent->value == 17,
               "partial shield damage does not interrupt");
        if (breakShield) {
            expect(play(battle, 0, Card::Strike) == Error::None, "break boss shield");
            expect(battle.view(0).enemyUnit.block == 0 && battle.view(0).enemyIntent->value == 8 &&
                   logged(battle.view(0), "蓄压护盾被击破"), "preview and log show interruption");
        }
        expect(battle.endTurn(0, battle.view(0).revision) == Error::None, "resolve pressure");
        const auto after = battle.view(0);
        expect(after.players[0].unit.hp == 44 - (breakShield ? 8 : 17) &&
               after.enemyUnit.block == 0 && after.enemyIntent->value == 10,
               "the executed strike matches the final preview");
    }

    const PlayerConfig alchemist{Hero::Alchemist, {Card::Strike}, {}, {}};
    Battle duo({sentinel, alchemist}, Enemy::FurnaceHeart, 22);
    for (int i = 0; i < 4; ++i) {
        const auto state = duo.view(0);
        expect(duo.endTurn(*state.activePlayer, state.revision) == Error::None, "two-player advance");
    }
    expect(duo.view(0).enemyUnit.block == 17, "two-player pressure shield");
    expect(play(duo, 0, Card::Strike) == Error::None, "first player contributes");
    expect(play(duo, 0, Card::Strike) == Error::None, "first player contributes again");
    expect(duo.endTurn(0, duo.view(0).revision) == Error::None, "second player's turn");
    expect(duo.view(1).enemyIntent->value == 17, "pressure persists between allies");
    expect(play(duo, 1, Card::Strike) == Error::None, "second player finishes shield");
    expect(duo.view(0).enemyIntent->value == 8 && duo.view(1).enemyIntent->value == 8,
           "both players preview weak strike");
    expect(duo.endTurn(1, duo.view(1).revision) == Error::None &&
           duo.view(1).players[1].unit.hp == 31, "co-op pressure resolves at announced value");
}

void v9FurnaceBehindAnotherEnemy() {
    const PlayerConfig player{Hero::Sentinel, {Card::ArmorPiercer, Card::Strike, Card::Strike}, {}, {}};
    Battle battle({player}, std::vector<EnemyConfig>{
        {Enemy::RidgeHound, 40, 1}, {Enemy::FurnaceHeart, 50, 13}}, 3);
    expect(battle.endTurn(0, 0) == Error::None && battle.endTurn(0, 1) == Error::None,
           "advance the multi-enemy fight to pressure");
    const auto incoming = battle.view(0);
    expect(incoming.enemies[0].intent->value == 1 && incoming.enemies[1].unit.block == 11 &&
           incoming.enemies[1].intent->value == 13, "the second enemy previews its own attack");

    auto restored = Battle::restoreState(battle.saveState());
    expect(restored.saveState() == battle.saveState(), "V9 multi-enemy save restored the same state");
    const auto playAtSecond = [](Battle& fight, Card card) {
        const auto view = fight.view(0);
        const auto pos = std::find(view.ownHand.begin(), view.ownHand.end(), card);
        return pos != view.ownHand.end() && fight.playCard(0,
            static_cast<std::size_t>(pos - view.ownHand.begin()), Target::Enemy, view.revision, 1) == Error::None;
    };
    expect(playAtSecond(battle, Card::ArmorPiercer) && battle.view(0).enemies[1].unit.hp == 38 &&
           battle.view(0).enemies[1].unit.block == 11 && battle.view(0).enemies[1].intent->value == 13,
           "V9 piercing does not drain the pressure shield");
    expect(playAtSecond(restored, Card::Strike) && playAtSecond(restored, Card::Strike),
           "normal damage can break the restored pressure shield");
    const auto after = restored.view(0);
    expect(after.enemies[0].unit.hp == 40 && after.enemies[1].unit.block == 0 &&
           after.enemies[1].intent->value == 4 && logged(after, "下一击降至 4 点"),
           "the correct second enemy's custom attack is weakened after restore");
    expect(restored.endTurn(0, after.revision) == Error::None &&
           restored.view(0).players[0].unit.hp == after.players[0].unit.hp - 5,
           "both enemies resolve in order; second enemy deals the weakened amount");
}

int main() {
    try {
        validateTurnAndReshuffle();
        resolveEffectsAndRelics();
        sentinelAbility();
        playerPoisonAndCleanse();
        twoPlayerVictoryAndLoss();
        interruptFurnacePressure();
        v9FurnaceBehindAnotherEnemy();
        std::cout << "Battle core tests passed\n";
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
