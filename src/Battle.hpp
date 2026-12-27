#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace adventure {

enum class Hero { Sentinel, Alchemist };
enum class Enemy { RidgeHound, MossWarden, FurnaceHeart };
enum class Card {
    Strike, Brace, ShieldBash, Bastion, Riposte, Sweep,
    Venom, Distill, SporeBurst, Antidote,
    Holdfast, ShieldEdge, TacticalPlan, ArmorPiercer,
    ToxicWard, Catalyst, ToxicLance,
    Feint, Reserve, Scout, TurnSlash, Shatter, Steadfast, Sample, Detonate, DualTincture, Count
};
inline constexpr std::size_t cardCount = static_cast<std::size_t>(Card::Count);
enum class Relic { BronzeBell, CopperCoil, NightLantern, Feather, Purse, Dew, Flint,
                   Rivet, Anvil, Buckle, Still, Vial, Count };
inline constexpr int relicCount = int(Relic::Count);
struct RelicEvent { int id; std::string detail; };
inline bool availableRelic(int id, int role) {
    if(id==int(Relic::CopperCoil) || id>=int(Relic::Still)) return role==1;
    return id<int(Relic::Rivet) || role==0;
}
enum class Effect { Damage, Block, Poison, ShieldBash, Distill, Cleanse,
                    Draw, GuardedStrike, Pierce, PoisonWard, Amplify, PoisonStrike,
                    Feint, Reserve, Scout, TurnSlash, Shatter, Steadfast, Sample, Detonate, DualTincture };
enum class Target { Self, Enemy };
enum class Status { Fighting, Won, Lost };
enum class IntentKind { Attack, Guard, Purge };
enum class Error { None, StaleTurn, Finished, UnknownPlayer, NotYourTurn,
                   InvalidCard, WrongTarget, InsufficientEnergy };

struct CardInfo {
    std::string name;
    int cost;
    Target target;
    Effect effect;
    int value;
    std::string description;
    int secondaryValue = 0;
};

// On disk IDs remain stable across editions, including retired card names.
Card cardFromSaveId(int id, bool extended);
int cardSaveId(Card card);
const CardInfo& cardInfo(Card card);
std::vector<Card> starterDeck(Hero hero);
std::vector<Card> rewardPool(Hero hero);
const char* heroTalent(Hero hero);
const char* relicName(Relic relic);
const char* relicDescription(Relic relic);
const char* heroName(Hero hero);
const char* enemyName(Enemy enemy);
const char* errorText(Error error);

struct PlayerConfig {
    Hero hero;
    std::vector<Card> deck; // Empty uses the hero's starter deck.
    std::vector<Relic> relics;
    std::optional<int> hp; // Use current campaign HP when supplied.
    int maxHp=0, power=0, guard=0, cycle=0;
};

struct UnitView {
    int hp;
    int maxHp;
    int block;
    int poison;
};

struct PlayerView {
    Hero hero;
    UnitView unit;
    int energy;
    std::size_t drawCount;
    std::size_t handCount;
    std::size_t discardCount;
    std::vector<Relic> relics;
};

struct Intent {
    IntentKind kind;
    int value;
    std::optional<std::size_t> targetPlayer;
    int poisonOnHit = 0;
    std::string hint{};
};

struct EnemyConfig { Enemy kind; int hp=0; int attack=0; };
struct EnemyView { Enemy kind; UnitView unit; std::optional<Intent> intent; };
struct BattleView {
    Status status;
    int round;
    std::uint64_t revision;
    std::optional<std::size_t> activePlayer;
    Enemy enemy;
    UnitView enemyUnit;
    std::optional<Intent> enemyIntent;
    std::vector<PlayerView> players;
    std::vector<Card> ownHand, scoutTop;
    std::vector<std::string> log;
    std::vector<EnemyView> enemies;
    std::vector<RelicEvent> events;
    std::string killer;
};

// Map encounters use the same enemy stats regardless of the number of travellers.
enum class EnemyScaling { ByPartySize, Fixed };

class Battle {
public:
    Battle(const std::vector<PlayerConfig>& party, Enemy enemy, std::uint32_t seed,
           EnemyScaling scaling = EnemyScaling::ByPartySize);
    Battle(const std::vector<PlayerConfig>& party, const std::vector<EnemyConfig>& enemies, std::uint32_t seed,
           EnemyScaling scaling = EnemyScaling::ByPartySize);
    Error playCard(std::size_t player, std::size_t handIndex, Target target,
                   std::uint64_t expectedRevision, std::size_t enemyIndex, int choice = -1);

    // The caller supplies the player identity. For LAN, resolve it from the
    // assigned connection slot. The revision rejects stale hand indices.
    Error playCard(std::size_t player, std::size_t handIndex, Target target,
                   std::uint64_t expectedRevision);
    Error endTurn(std::size_t player, std::uint64_t expectedRevision);
    BattleView view(std::size_t viewer) const;

    // Full host-side persistence, never send this private payload to clients.
    std::string saveState() const;
    static Battle restoreState(const std::string& payload);

private:
    struct RestoreTag {};
    explicit Battle(RestoreTag);
    struct Unit {
        int hp;
        int maxHp;
        int block = 0;
        int poison = 0;
        UnitView view() const { return {hp, maxHp, block, poison}; }
    };

    struct Player {
        Hero hero;
        Unit unit;
        int energy = 0;
        std::vector<Card> drawPile, hand, discardPile;
        std::vector<Relic> relics;
        int cardsPlayed = 0;
        bool keepBlock = false;
        std::vector<Card> retained;
        int power=0, guard=0;
        std::vector<RelicEvent> events;
    };

    Error validateTurn(std::size_t player, std::uint64_t expectedRevision) const;
    void startPlayerTurn();
    void drawCards(Player& player, std::size_t count);
    void resolveCard(Player& player, const CardInfo& info);
    void damage(Unit& unit, int amount, const std::string& name);
    void tickPoison(Unit& unit, const std::string& name, int divisor = 1);
    void discardHand(Player& player);
    void runEnemyTurn();
    void runOneEnemyTurn();
    void swapEnemy(std::size_t index);
    void advanceTurn();
    void updateStatus();
    Intent makeIntent() const;
    Intent makeIntent(Enemy kind,const Unit& unit,int attack) const;
    void fireStartRelics(Player& player);
    void firePlayRelics(Player& player, const CardInfo& info);
    void fireEndRelics(Player& player);
    void note(std::string entry);
    void trigger(Player&, Relic, std::string);
    int cycle_=0;
    std::string killer_;
    int scaled(int base) const { return int((int64_t(base)*(100+15*cycle_)+50)/100); }

    std::vector<Player> players_;
    EnemyScaling scaling_ = EnemyScaling::ByPartySize;
    Enemy enemy_;
    Unit foe_;
    int attack_=0;
    struct Foe { Enemy kind; Unit unit; int attack; };
    std::vector<Foe> extras_;
    std::mt19937 rng_;
    Status status_ = Status::Fighting;
    std::size_t active_ = 0;
    int round_ = 1;
    std::uint64_t revision_ = 0;
    std::vector<std::string> log_;
};

} // namespace adventure
