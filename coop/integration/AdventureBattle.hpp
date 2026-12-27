#pragma once

#include "coop/Battle.hpp"
#include "Battle.hpp"

namespace coop {

// Starts a two-player encounter using the group's Mist Furnace battle core.
std::unique_ptr<Battle> createAdventureBattle(const BattleSetup& setup);

// Host-side entry point for a map encounter, with optional reward/upgraded decks.
// Empty decks select the respective starting decks. Enemies are in display order.
std::unique_ptr<Battle> createAdventureEncounterBattle(
    const BattleSetup& setup, const std::vector<adventure::EnemyConfig>& enemies,
    const std::array<std::vector<adventure::Card>, kPlayerCount>& decks = {},
    std::uint32_t seed = 2026);

}  // namespace coop
