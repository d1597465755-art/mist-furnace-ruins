#include "AdventureBattle.hpp"

#include "Battle.hpp"

#include <stdexcept>

namespace coop {
namespace {

constexpr std::uint32_t kCardSeatStride = 128;
constexpr std::uint32_t kDemoSeed = 2026;

adventure::Enemy toCore(EnemyKind kind) {
    switch (kind) {
        case EnemyKind::RidgeHound: return adventure::Enemy::RidgeHound;
        case EnemyKind::MossWarden: return adventure::Enemy::MossWarden;
        case EnemyKind::FurnaceHeart: return adventure::Enemy::FurnaceHeart;
    }
    throw std::invalid_argument("Unknown encounter");
}

adventure::Hero toCore(Hero hero) {
    switch (hero) {
        case Hero::Sentinel: return adventure::Hero::Sentinel;
        case Hero::Alchemist: return adventure::Hero::Alchemist;
    }
    throw std::invalid_argument("Unknown hero");
}

std::vector<adventure::PlayerConfig> makeParty(const BattleSetup& setup,
        const std::array<std::vector<adventure::Card>, kPlayerCount>& decks) {
    using adventure::Relic;
    const std::vector relics{Relic::BronzeBell, Relic::CopperCoil, Relic::NightLantern};
    return {{toCore(setup.heroes[0]), decks[0], relics, std::nullopt},
            {toCore(setup.heroes[1]), decks[1], relics, std::nullopt}};
}

Vitals convert(const adventure::UnitView& view) {
    return {view.hp, view.maxHp, view.block, view.poison};
}

EnemyIntent convert(const std::optional<adventure::Intent>& coreIntent) {
    EnemyIntent result;
    if (coreIntent) {
        switch (coreIntent->kind) {
            case adventure::IntentKind::Attack: result.kind = IntentKind::Attack; break;
            case adventure::IntentKind::Guard: result.kind = IntentKind::Guard; break;
            case adventure::IntentKind::Purge: result.kind = IntentKind::Purge; break;
        }
        result.amount = coreIntent->value;
        result.poisonOnHit = coreIntent->poisonOnHit;
        result.hint = coreIntent->hint;
        if (coreIntent->targetPlayer) {
            result.targets.at(*coreIntent->targetPlayer) = true;
        }
    }
    return result;
}

std::uint32_t firstCardId(std::size_t seat) {
    return static_cast<std::uint32_t>(seat) * kCardSeatStride + 1;
}

class AdventureBattle final : public Battle {
public:
    AdventureBattle(const BattleSetup& setup, const std::vector<adventure::EnemyConfig>& enemies,
            const std::array<std::vector<adventure::Card>, kPlayerCount>& decks, std::uint32_t seed)
        : core_(makeParty(setup, decks), enemies, seed) {}

    BattleView view(Slot viewer) const override {
        const auto seat = static_cast<std::size_t>(viewer);
        const auto coreView = core_.view(seat);
        BattleView result;
        result.round = coreView.round;
        result.active = coreView.activePlayer ? static_cast<Slot>(*coreView.activePlayer) : Slot::None;
        switch (coreView.status) {
            case adventure::Status::Fighting: result.outcome = Outcome::Ongoing; break;
            case adventure::Status::Won: result.outcome = Outcome::Victory; break;
            case adventure::Status::Lost: result.outcome = Outcome::Defeat; break;
        }
        for (std::size_t i = 0; i < result.players.size(); ++i) {
            const auto& source = coreView.players.at(i);
            result.players[i] = {convert(source.unit), source.energy, static_cast<int>(source.handCount),
                static_cast<int>(source.drawCount), static_cast<int>(source.discardCount)};
        }
        for (std::size_t i = 0; i < coreView.enemies.size(); ++i) {
            const auto& enemy = coreView.enemies[i];
            result.enemies.push_back({static_cast<std::uint32_t>(i + 1),
                adventure::enemyName(enemy.kind), convert(enemy.unit), convert(enemy.intent)});
        }
        for (std::size_t i = 0; i < coreView.ownHand.size(); ++i) {
            const auto& card = adventure::cardInfo(coreView.ownHand[i]);
            result.hand.push_back({firstCardId(seat) + static_cast<std::uint32_t>(i),
                card.name, card.description, card.cost, card.target == adventure::Target::Enemy});
        }
        result.log = coreView.log;
        return result;
    }

    std::string apply(Slot actor, const BattleAction& action) override {
        using adventure::Error;
        const auto seat = static_cast<std::size_t>(actor);
        if (seat >= kPlayerCount) {
            return adventure::errorText(Error::UnknownPlayer);
        }
        // LanSession has already checked the room revision on this thread.
        const auto view = core_.view(seat);
        Error error;
        if (const auto* play = std::get_if<PlayCard>(&action)) {
            const auto first = firstCardId(seat);
            if (play->cardId < first || play->cardId - first >= kCardSeatStride) {
                return adventure::errorText(Error::InvalidCard);
            }
            if (play->targetId > view.enemies.size()) {
                return adventure::errorText(Error::WrongTarget);
            }
            const auto target = play->targetId != 0
                ? adventure::Target::Enemy : adventure::Target::Self;
            const auto enemyIndex = play->targetId == 0 ? 0 : play->targetId - 1;
            error = core_.playCard(seat, play->cardId - first, target, view.revision, enemyIndex);
        } else {
            error = core_.endTurn(seat, view.revision);
        }
        return error == Error::None ? std::string{} : adventure::errorText(error);
    }

private:
    adventure::Battle core_;
};

}  // namespace

std::unique_ptr<Battle> createAdventureBattle(const BattleSetup& setup) {
    return createAdventureEncounterBattle(setup, {{toCore(setup.enemy)}}, {}, kDemoSeed);
}

std::unique_ptr<Battle> createAdventureEncounterBattle(
        const BattleSetup& setup, const std::vector<adventure::EnemyConfig>& enemies,
        const std::array<std::vector<adventure::Card>, kPlayerCount>& decks, std::uint32_t seed) {
    return std::make_unique<AdventureBattle>(setup, enemies, decks, seed);
}

}  // namespace coop
