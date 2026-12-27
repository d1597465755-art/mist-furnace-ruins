#pragma once
#include "Battle.hpp"
#include "World.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <sstream>

namespace ember {
enum class Phase { Menu, Map, Battle, Reward, Camp, Shop, Event, Victory, Defeat };
enum class Command {
    Role,
    Start,
    Menu,
    Route,
    SelectCard,
    Target,
    EndTurn,
    Reward,
    CampHeal,
    CampUpgrade,
    Leave,
    Buy,
    EventChoice,
    Page, Choose, CancelChoice, Endless, Remove
};
enum class EffectType { Damage, Block, Poison, ShieldDamage, Distill, Cleanse, Draw };
struct Effect {
    EffectType type;
    int amount;
};
struct CardDef {
    std::string name, description;
    int cost;
    bool targeted, exhaust;
    std::vector<Effect> effects;
};
inline const std::vector<CardDef> &database() {
    static const auto defs = []() {
        std::vector<CardDef> out;
        for (int i = 0; i < int(adventure::cardCount); ++i) {
            const auto &c = adventure::cardInfo(static_cast<adventure::Card>(i));
            EffectType e = EffectType::Damage;
            switch (c.effect) {
            case adventure::Effect::Steadfast:
            case adventure::Effect::Block:
                e = EffectType::Block;
                break;
            case adventure::Effect::Poison:
                e = EffectType::Poison;
                break;
            case adventure::Effect::ShieldBash:
                e = EffectType::ShieldDamage;
                break;
            case adventure::Effect::Distill:
                e = EffectType::Distill;
                break;
            case adventure::Effect::Cleanse:
                e = EffectType::Cleanse;
                break;
            case adventure::Effect::Reserve:
            case adventure::Effect::Scout:
            case adventure::Effect::Draw:
                e = EffectType::Draw;
                break;
            case adventure::Effect::PoisonWard:
            case adventure::Effect::PoisonStrike:
            case adventure::Effect::DualTincture:
            case adventure::Effect::Detonate:
            case adventure::Effect::Amplify:
                e = EffectType::Poison;
                break;
            default:
                break;
            }
            out.push_back(
                {c.name, c.description, c.cost, c.target == adventure::Target::Enemy, false, {{e, c.value}}});
        }
        return out;
    }();
    return defs;
}
struct Card {
    int id = 0, level = 0;
    std::string name() const { return database().at(id).name; }
    bool operator==(const Card &b) const { return id == b.id && level == b.level; }
};
struct Enemy {
    int kind = 0, hp = 0, maxHp = 0, block = 0, poison = 0, weak = 0, vulnerable = 0;
    std::string name() const { return kind == 0 ? "裂岭兽" : kind == 1 ? "苔关卫" : "熔炉心"; }
};
struct Intent {
    int damage = 0, shield = 0, purge = 0, poison = 0;
    std::string name, hint;
    int target = -1;
};
struct State {
    Phase phase = Phase::Menu;
    int role = 0, hp = 54, maxHp = 54, block = 0, energy = 0, strength = 0, stage = 0, turn = 0,
        totalTurns = 0, wins = 0, gold = 60, selected = -1, handPage = 0, playerPoison = 0, drawCount = 0,
        discardCount = 0;
    uint32_t rng = 7651;
    uint64_t revision = 0;
    bool boss = false;
    std::array<bool, adventure::relicCount> relics{};
    std::vector<int> acquired;
    std::vector<adventure::RelicEvent> events;
    int cycle=0, power=0, guard=0, kills=0, drop=-1;
    uint64_t runId=0;
    std::string killer;
    int cleared() const {return 10*cycle+stage;}
    int owned() const {return int(std::count(relics.begin(),relics.end(),true));}
    std::vector<Card> deck, hand, rewards, stock, scoutTop;
    std::vector<Enemy> enemies;
    std::vector<Intent> intents;
    std::vector<std::string> logs;
    std::vector<int> path;
    std::string notice = "选择旅人，进入雾炉遗迹。";
};
inline bool choiceCard(int id){
    return id==int(adventure::Card::Reserve) || id==int(adventure::Card::Scout);
}
inline int selectedChoice(const State& s){
    if(s.phase!=Phase::Battle || s.selected<0 || s.selected>=int(s.hand.size()))return -1;
    int id=s.hand[s.selected].id;
    return choiceCard(id)?id:-1;
}
inline int currentNode(const State& s){
    return s.path.empty()?0:std::clamp(s.path.back(),0,22);
}
enum class Quality {Normal,Elite,Boss};
inline Quality quality(int id){
    using C=adventure::Card;
    switch(static_cast<C>(id)){
        case C::ArmorPiercer:case C::Catalyst:case C::Steadfast:case C::DualTincture:return Quality::Boss;
        case C::Reserve:case C::Shatter:case C::Detonate:case C::Sweep:case C::ToxicLance:return Quality::Elite;
        default:return Quality::Normal;
    }
}
inline std::vector<int> offersFor(int role,int floor,Quality tier){
    using C=adventure::Card;
    std::vector<int> result;
    for(auto c:adventure::rewardPool(role?adventure::Hero::Alchemist:adventure::Hero::Sentinel)){
        if(quality(int(c))!=tier || c==C::Strike || c==C::Brace)continue;
        if(tier==Quality::Boss && floor!=5)continue;
        if(tier==Quality::Elite && floor<3)continue;
        if(floor<6 && (c==C::Scout || c==C::TurnSlash || c==C::Sample || c==C::Shatter || c==C::Detonate))continue;
        result.push_back(int(c));
    }
    return result;
}
inline constexpr int removePrice=40;
inline int dropChance(const State& s){
    return s.boss?100:s.stage==5?80:World::nodes()[currentNode(s)].elite()?50:20;
}
inline std::string growthLabel(int id){
    static const char* names[]={"最大生命 +5","金币 +80","攻击伤害永久 +1","防御护盾永久 +1"};
    return names[std::clamp(id-adventure::relicCount,0,3)];
}
class Game {
    std::unique_ptr<adventure::Battle> core_;
    static adventure::Battle restoreCore(const std::string& payload){
        try{return adventure::Battle::restoreState(payload);}
        catch(const std::invalid_argument&){
#ifdef _MSC_VER
            // libstdc++ writes 624 MT words + an index; MSVC accepts 624 history words.
            // Import visible piles as-is. Subsequent shuffles use MSVC's algorithm.
            auto split=payload.rfind('"');
            if(split!=std::string::npos){std::istringstream numbers(payload.substr(split+1));std::vector<uint64_t> words;uint64_t value;
                while(numbers>>value)words.push_back(value);
                if(numbers.eof()&&words.size()==625&&words.back()<=624&&std::all_of(words.begin(),words.end()-1,[](uint64_t n){return n<=UINT32_MAX;})){
                    std::ostringstream converted;converted<<payload.substr(0,split+1)<<' ';for(size_t i=0;i<624;++i)converted<<words[i]<<' ';
                    return adventure::Battle::restoreState(converted.str());
                }
            }
#endif
            throw;
        }
    }

    void sync() {
        if (core_)
            applyView(core_->view(0), 0);
    }

  public:
    void applyView(const adventure::BattleView &v, size_t viewer) {
        const auto &p = v.players.at(viewer);
        s.hp = p.unit.hp;
        s.maxHp = p.unit.maxHp;
        s.block = p.unit.block;
        s.playerPoison = p.unit.poison;
        s.energy = p.energy;
        s.drawCount = int(p.drawCount);
        s.discardCount = int(p.discardCount);
        s.scoutTop.clear();
        for(auto c:v.scoutTop)s.scoutTop.push_back({int(c),0});
        s.hand.clear();
        for (auto c : v.ownHand)
            s.hand.push_back({int(c), 0});
        s.events=v.events;
        for(size_t i=0;i<v.enemies.size() && i<s.enemies.size();++i)
            if(s.enemies[i].hp>0 && v.enemies[i].unit.hp==0)++s.kills;
        s.enemies.clear();
        s.intents.clear();
        for (const auto &foe : v.enemies) {
            auto u = foe.unit;
            s.enemies.push_back({foe.kind == adventure::Enemy::RidgeHound   ? 0
                                 : foe.kind == adventure::Enemy::MossWarden ? 1
                                                                            : 3,
                                 u.hp, u.maxHp, u.block, u.poison});
            Intent action{};
            if (foe.intent) {
                const auto &a = *foe.intent;
                action.name = a.kind == adventure::IntentKind::Attack  ? "攻击"
                              : a.kind == adventure::IntentKind::Guard ? "架盾"
                                                                       : "驱散中毒";
                action.hint = a.hint;
                if (!a.hint.empty())
                    action.name = a.kind == adventure::IntentKind::Guard
                                      ? "蓄压"
                                      : (u.block > 0 ? "蓄压重击" : "削弱重击");
                if (a.kind == adventure::IntentKind::Attack) {
                    action.damage = a.value;
                    action.poison = a.poisonOnHit;
                    action.target = int(*a.targetPlayer);
                }
                if (a.kind == adventure::IntentKind::Guard)
                    action.shield = a.value;
                if (a.kind == adventure::IntentKind::Purge)
                    action.purge = a.value;
            }
            s.intents.push_back(action);
        }
        s.totalTurns += std::max(0, v.round - s.turn);
        s.turn = v.round;
        s.revision = v.revision;
        s.logs = v.log;
        if (s.phase == Phase::Battle && v.status == adventure::Status::Won) {
            ++s.wins;
            ++s.stage;
            s.gold += 25;
            for(int id:s.acquired){
                std::string detail;
                if(id==int(adventure::Relic::Purse)){s.gold+=10;detail="金币 +10";}
                if(id==int(adventure::Relic::Dew) && s.hp>0 && s.hp<s.maxHp){
                    int heal=std::min(3,s.maxHp-s.hp);s.hp+=heal;detail="生命 +"+std::to_string(heal);
                }
                if(!detail.empty()){
                    s.events.push_back({id,detail});
                    s.logs.push_back(std::string(adventure::relicName(adventure::Relic(id)))+"触发，"+detail);
                    if(s.logs.size()>48)s.logs.erase(s.logs.begin());
                }
            }
            rollDrop();
            s.selected = -1;
            if (s.boss) {
                s.phase = Phase::Victory;
                s.notice = "熔炉心熄灭，雾林重见天光。";
            } else {
                s.phase = Phase::Reward;
                auto tier=s.stage==5?Quality::Boss:World::nodes()[currentNode(s)].elite()?Quality::Elite:Quality::Normal;
                auto pool=offersFor(s.role,s.stage,tier);
                if(tier!=Quality::Boss)shuffle(pool);
                s.rewards.clear();
                for(int i=0;i<std::min<int>(3,int(pool.size()));++i)s.rewards.push_back({pool[i],0});
                s.notice=tier==Quality::Boss?"苔关统领已败，选择一张首领牌。":"战斗胜利，获得25金币。选择一张牌或跳过。";
            }
        }
        if (s.phase == Phase::Battle && v.status == adventure::Status::Lost) {
            s.phase = Phase::Defeat;
            s.killer=v.killer.empty()?"中毒":v.killer;
            s.selected = -1;
            s.notice = "旅途结束。利用护盾、施毒与驱散意图，再试一次。";
        }
    }

  public:
    State s;
    Game() = default;
    Game(const Game &b) : core_(b.core_ ? std::make_unique<adventure::Battle>(*b.core_) : nullptr), s(b.s) {}
    Game &operator=(const Game &b) {
        if (this != &b) {
            core_ = b.core_ ? std::make_unique<adventure::Battle>(*b.core_) : nullptr;
            s = b.s;
        }
        return *this;
    }
    Game(Game &&) = default;
    Game &operator=(Game &&) = default;
    std::string roleName() const { return s.role ? "雾药师" : "铸盾人"; }
    std::string passive() const {
        return adventure::heroTalent(s.role ? adventure::Hero::Alchemist : adventure::Hero::Sentinel);
    }
    uint32_t random() {
        s.rng = 1664525u * s.rng + 1013904223u;
        return s.rng;
    }
    template <class T> void shuffle(std::vector<T> &a) {
        for (int i = int(a.size()) - 1; i > 0; --i)
            std::swap(a[i], a[random() % uint32_t(i + 1)]);
    }
    void rollDrop(){
        s.drop=-1;
        if(int((random()>>8)%100)>=dropChance(s))return;
        std::vector<int> pool;
        for(int i=0;i<adventure::relicCount;++i)
            if(!s.relics[i] && adventure::availableRelic(i,s.role))pool.push_back(i);
        unsigned pick=random()>>8;
        if(!pool.empty()){
            s.drop=pool[pick%pool.size()];
            s.relics[s.drop]=true;s.acquired.push_back(s.drop);
        } else {
            s.drop=adventure::relicCount+int(pick%4);
            switch(pick%4){
            case 0:s.maxHp+=5;if(s.hp>0)s.hp+=5;break;
            case 1:s.gold+=80;break;
            case 2:++s.power;break;
            case 3:++s.guard;break;
            }
        }
    }
    void start(int role, uint32_t seed = 7651) {
        core_.reset();
        s = {};
        s.role = role == 1;
        s.hp = s.maxHp = s.role ? 49 : 54;
        s.rng = seed;
        s.runId=uint64_t(std::chrono::system_clock::now().time_since_epoch().count());
        s.phase = Phase::Map;
        for (auto c : adventure::starterDeck(s.role ? adventure::Hero::Alchemist : adventure::Hero::Sentinel))
            s.deck.push_back({int(c), 0});
        s.notice = "选择当前层亮起的节点。";
    }
    std::vector<int> routes() const {return World::next(s.path,s.stage);}
    static std::string routeName(int node) {
        return node>=0 && node<23 ? World::nodes()[node].name : "未知";
    }
    bool route(int node) {
        if (!enterNode(node)) return false;
        if (s.phase == Phase::Battle) {
            core_ = expeditionBattle(node, {playerConfig()}, random());
            sync();
        }
        return true;
    }
    // Solo and both expedition seats enter the same room before combat is created.
    bool enterNode(int node) {
        auto a = routes();
        if (s.phase != Phase::Map || std::find(a.begin(), a.end(), node) == a.end())
            return false;
        s.path.push_back(node);
        s.selected = -1;
        core_.reset();
        if (node == 8 || node == 16 || node == 20) {
            s.phase = Phase::Camp;
            s.notice = "恢复22点生命。为下一场战斗做好准备。";
            return true;
        }
        if (node == 6 || node == 7 || node == 17) {
            s.phase = Phase::Shop;
            auto pool=offersFor(s.role,s.stage+1,Quality::Normal);
            shuffle(pool);s.stock.clear();
            for(int i=0;i<3;++i)s.stock.push_back({pool[i],0});
            s.notice = "卡牌40金币；点击购买。";
            return true;
        }
        if (node == 2 || node == 5 || node == 13 || node == 21) {
            s.phase = Phase::Event;
            s.notice = node==21?"最后整备。补充生命或强化牌组。":"补给中有一只药匣与一袋金币。";
            return true;
        }
        prepareBattle(node);
        return true;
    }
    adventure::PlayerConfig playerConfig() const {
        adventure::PlayerConfig p{};
        p.hero = s.role ? adventure::Hero::Alchemist : adventure::Hero::Sentinel;
        p.hp = s.hp;
        p.maxHp=s.maxHp;p.power=s.power;p.guard=s.guard;p.cycle=s.cycle;
        for (auto c : s.deck)
            p.deck.push_back(static_cast<adventure::Card>(c.id));
        for (int i:s.acquired)
            if (s.relics[i])
                p.relics.push_back(static_cast<adventure::Relic>(i));
        return p;
    }
    static std::vector<adventure::EnemyConfig> formation(int node) {
        using E = adventure::Enemy;
        switch(node){
        case 0:return {{E::RidgeHound,18,4},{E::RidgeHound,18,4}};
        case 1:return {{E::MossWarden,28,6},{E::RidgeHound,15,3}};
        case 3:return {{E::RidgeHound,46,8},{E::RidgeHound,14,3}};
        case 4:return {{E::RidgeHound,23,5},{E::RidgeHound,19,4}};
        case 9:return {{E::MossWarden,36,6},{E::RidgeHound,16,3}};
        case 10:return {{E::MossWarden,54,8},{E::RidgeHound,16,4}};
        case 11:return {{E::MossWarden,28,6},{E::RidgeHound,12,3},{E::RidgeHound,12,3}};
        case 12:return {{E::MossWarden,49,8},{E::MossWarden,22,4}};
        case 14:return {{E::MossWarden,39,7},{E::RidgeHound,15,4}};
        case 15:return {{E::RidgeHound,30,6},{E::RidgeHound,26,5}};
        case 18:return {{E::MossWarden,58,9},{E::RidgeHound,18,4}};
        case 19:return {{E::MossWarden,40,7},{E::RidgeHound,19,4}};
        case 22:return {{E::FurnaceHeart,62,0},{E::RidgeHound,12,3}};
        default:return {{E::MossWarden,28,6},{E::RidgeHound,12,3},{E::RidgeHound,12,3}};
        }
    }
    static std::unique_ptr<adventure::Battle> expeditionBattle(
        int node, const std::vector<adventure::PlayerConfig>& players, uint32_t seed) {
        return std::make_unique<adventure::Battle>(players, formation(node), seed,
                                                   adventure::EnemyScaling::Fixed);
    }
    void prepareBattle(int node) {
        s.enemies.clear();s.events.clear();s.drop=-1;
        s.boss = node == 22;
        s.phase = Phase::Battle;
        s.turn = 0;
        s.selected = -1;
        s.handPage = 0;
        s.notice = "拖动攻击牌到指定敌人，防御牌拖入战场或单击使用。";
    }
    void battle(int node, bool group = true) {
        prepareBattle(node);
        const std::vector<adventure::PlayerConfig> party{playerConfig()};
        if (group)
            core_ = expeditionBattle(node, party, random());
        else
            core_ = std::make_unique<adventure::Battle>(party, formation(node)[0].kind, random());
        sync();
    }
    Intent intent(int index) const {
        return index >= 0 && index < int(s.intents.size()) ? s.intents[index] : Intent{};
    }
    adventure::Error playChecked(int index, int target, uint64_t revision) {
        if (s.phase != Phase::Battle || !core_)
            return adventure::Error::Finished;
        if (revision != s.revision) {
            s.notice = adventure::errorText(adventure::Error::StaleTurn);
            return adventure::Error::StaleTurn;
        }
        if (index < 0 || index >= int(s.hand.size()))
            return adventure::Error::InvalidCard;
        const auto &d = database()[s.hand[index].id];
        if (d.targeted && (target < 0 || target >= int(s.enemies.size()) || s.enemies[target].hp <= 0))
            return adventure::Error::WrongTarget;
        auto error = core_->playCard(0, std::size_t(index),
                                     d.targeted ? adventure::Target::Enemy : adventure::Target::Self,
                                     revision, d.targeted ? std::size_t(target) : 0,
                                     choiceCard(s.hand[index].id) ? target : -1);
        if (error == adventure::Error::None) {
            s.selected = -1;
            s.notice = "";
            sync();
        } else
            s.notice = adventure::errorText(error);
        return error;
    }
    bool play(int index, int target = -1) {
        return playChecked(index, target, s.revision) == adventure::Error::None;
    }
    bool endTurn() {
        if (s.phase != Phase::Battle || !core_)
            return false;
        auto error = core_->endTurn(0, s.revision);
        if (error != adventure::Error::None) {
            s.notice = adventure::errorText(error);
            return false;
        }
        s.selected = -1;
        s.handPage = 0;
        sync();
        return true;
    }
    bool selectChoice(int index){
        const bool reserve=s.hand[index].id==int(adventure::Card::Reserve);
        if((reserve && s.hand.size()<2)||(!reserve && s.scoutTop.empty())){
            s.notice=reserve?"没有其他手牌可以保留。":"牌库为空，无法侦察。";
            return false;
        }
        s.selected=index;
        s.notice=reserve?"点击另一张手牌，将它保留到下回合。":"选择一张加入手牌，左侧为牌库顶。";
        return true;
    }
    bool dispatch(Command c, int value = 0) {
        switch (c) {
        case Command::Role:
            if (s.phase != Phase::Menu || value < 0 || value > 1)
                return false;
            s.role = value;
            s.hp = s.maxHp = value ? 49 : 54;
            return true;
        case Command::Start: {
            if (s.phase != Phase::Menu && s.phase != Phase::Victory && s.phase != Phase::Defeat)
                return false;
            int role = s.role;
            start(role,uint32_t(std::chrono::high_resolution_clock::now().time_since_epoch().count()));
            return true;
        }
        case Command::Menu: {
            int role = s.role;
            core_.reset();
            s = {};
            s.role = role;
            s.hp = s.maxHp = role ? 49 : 54;
            return true;
        }
        case Command::Route:
            return route(value);
        case Command::SelectCard:
            if (s.phase != Phase::Battle || value < 0 || value >= int(s.hand.size()))
                return false;
            if (database()[s.hand[value].id].cost > s.energy) {
                s.notice = "能量不足，卡牌未消耗。";
                return false;
            }
            if(choiceCard(s.hand[value].id))return selectChoice(value);
            if (!database()[s.hand[value].id].targeted)
                return play(value);
            s.selected = s.selected == value ? -1 : value;
            s.notice = s.selected < 0 ? "已取消选牌。" : "点击敌人确认，或按Esc取消。";
            return true;
        case Command::Choose:
            return selectedChoice(s)>=0 && play(s.selected,value);
        case Command::CancelChoice:
            s.selected=-1;s.notice.clear();return true;
        case Command::Target:
            return play(s.selected, value);
        case Command::EndTurn:
            return endTurn();
        case Command::Reward:
            if (s.phase != Phase::Reward || value < -1 || value >= int(s.rewards.size()))
                return false;
            if(s.stage==5 && value<0)return false;
            if (value >= 0)
                s.deck.push_back(s.rewards[value]);
            s.drop=-1;s.events.clear();
            s.phase = Phase::Map;
            s.notice = value<0?"已跳过选牌，选择下一站。":"新牌已加入牌组，下一场生效。";
            core_.reset();
            return true;
        case Command::Endless:
            if(s.phase!=Phase::Victory || s.stage!=10 || !s.boss)return false;
            ++s.cycle;s.stage=0;s.hp=s.maxHp;s.path.clear();s.phase=Phase::Map;
            s.boss=false;s.selected=s.drop=-1;s.turn=s.block=s.energy=s.playerPoison=0;
            s.drawCount=s.discardCount=s.handPage=0;s.revision=0;
            s.hand.clear();s.stock.clear();s.scoutTop.clear();s.enemies.clear();s.intents.clear();
            s.rewards.clear();s.logs.clear();s.events.clear();s.killer.clear();
            core_.reset();s.notice="无尽余烬 · 生命已回满，选择下一条路线。";
            return true;
        case Command::Remove:
            if(s.phase!=Phase::Shop || value<0 || value>=int(s.deck.size()) || s.gold<removePrice || s.deck.size()<=1)return false;
            s.notice="已移除「"+s.deck[value].name()+"」，花费 "+std::to_string(removePrice)+" 金币。";
            s.gold-=removePrice;s.deck.erase(s.deck.begin()+value);return true;
        case Command::CampHeal:
            if (s.phase != Phase::Camp)
                return false;
            s.hp = std::min(s.maxHp, s.hp + 22);
            ++s.stage;
            s.phase = Phase::Map;
            s.notice = "营火恢复22生命。";
            return true;
        case Command::CampUpgrade:
            return false;
        case Command::Leave:
            if (s.phase != Phase::Shop)
                return false;
            ++s.stage;
            s.phase = Phase::Map;
            return true;
        case Command::Buy:
            if (s.phase != Phase::Shop || value < 0 || value >= int(s.stock.size()) || s.gold < 40)
                return false;
            s.gold -= 40;
            s.deck.push_back(s.stock[value]);
            s.stock.erase(s.stock.begin() + value);
            s.notice = "购买成功。";
            return true;
        case Command::EventChoice:
            if (s.phase != Phase::Event || value < 0 || value > 1)
                return false;
            if(currentNode(s)==21){
                if(value==0){s.hp=std::min(s.maxHp,s.hp+12);s.notice="整备完成，恢复12点生命。";}
                else{
                    int id=int(s.role?adventure::Card::Sample:adventure::Card::TurnSlash);
                    s.deck.push_back({id,0});s.notice="获得"+database()[id].name+"。";
                }
            } else if (!value) {
                s.hp = std::min(s.maxHp, s.hp + 12);
                s.notice = "药匣恢复12生命。";
            } else {
                s.gold += 35;
                s.notice = "获得35金币。";
            }
            ++s.stage;
            s.phase = Phase::Map;
            return true;
        case Command::Page:
            if (s.phase != Phase::Battle || s.hand.size() <= 5)
                return false;
            s.handPage = 1 - s.handPage;
            return true;
        }
        return false;
    }
    std::string encode() const {
        std::ostringstream out;
        out << "CAMPAIGN_A_5 " << int(s.phase) << ' ' << s.role << ' ' << s.hp << ' ' << s.stage << ' '
            << s.totalTurns << ' ' << s.wins << ' ' << s.gold << ' ' << s.rng << ' ' << s.boss << ' '
            << s.selected << ' ';
        out<<s.cycle<<' '<<s.maxHp<<' '<<s.power<<' '<<s.guard<<' '<<s.kills<<' '<<s.runId<<' '
           <<s.drop<<' '<<std::quoted(s.killer)<<' '<<s.acquired.size()<<' ';
        for(int id:s.acquired)out<<id<<' ';
        for (const auto *pile : {&s.deck, &s.rewards, &s.stock}) {
            out << pile->size() << ' ';
            for (auto c : *pile)
                out << adventure::cardSaveId(static_cast<adventure::Card>(c.id)) << ' ';
        }
        out << s.path.size() << ' ';
        for (int p : s.path)
            out << p << ' ';
        out << std::quoted(s.notice) << ' ' << std::quoted(core_ && s.phase==Phase::Battle ? core_->saveState() : "");
        return out.str();
    }
    bool decode(const std::string &text) {
        try {
            if (text.size() > 131072)
                return false;
            Game tmp;
            auto &t = tmp.s;
            std::istringstream in(text);
            std::string magic, core;
            int phase, n;
            if (!(in >> magic >> phase >> t.role >> t.hp >> t.stage >> t.totalTurns >> t.wins >> t.gold >>
                  t.rng >> t.boss >> t.selected) ||
                (magic != "CAMPAIGN_A_2" && magic != "CAMPAIGN_A_3" && magic != "CAMPAIGN_A_4" && magic != "CAMPAIGN_A_5") || phase < 0 || phase > 8 ||
                t.role < 0 || t.role > 1 || t.stage < 0 || t.stage > (magic>="CAMPAIGN_A_4"?10:6) || t.totalTurns < 0 ||
                t.totalTurns > 100000000 || t.wins < 0 || t.wins > 1000010 || t.gold < 0 || t.gold > 100000000)
                return false;
            t.phase = static_cast<Phase>(phase);
            t.maxHp = t.role ? 49 : 54;
            if(magic=="CAMPAIGN_A_5"){
                if(!(in>>t.cycle>>t.maxHp>>t.power>>t.guard>>t.kills>>t.runId>>t.drop>>std::quoted(t.killer)>>n)
                    ||n<0||n>adventure::relicCount||t.cycle<0||t.cycle>100000||t.maxHp<(t.role?49:54)||t.maxHp>1000000
                    ||t.power<0||t.power>1000000||t.guard<0||t.guard>1000000||t.kills<0||t.killer.size()>64
                    ||t.drop< -1||t.drop>=adventure::relicCount+4)return false;
                for(int j=0;j<n;++j){
                    int id;if(!(in>>id)||id<0||id>=adventure::relicCount||t.relics[id])return false;
                    t.relics[id]=true;t.acquired.push_back(id);
                }
            }else{
                t.runId=checksum(text);
                for(int i=0;i<3;++i){if(!(in>>t.relics[i]))return false;if(t.relics[i])t.acquired.push_back(i);}
            }
            if(t.hp<0 || t.hp>t.maxHp)return false;
            for (auto *pile : {&t.deck, &t.rewards, &t.stock}) {
                if (!(in >> n) || n < 0 || n > 8192)
                    return false;
                for (int i = 0; i < n; ++i) {
                    int id;
                    if (!(in >> id))
                        return false;
                    pile->push_back({int(adventure::cardFromSaveId(id, magic != "CAMPAIGN_A_2")), 0});
                }
            }
            if (!(in >> n) || n < 0 || n > (magic>="CAMPAIGN_A_4"?10:6))
                return false;
            for (int i = 0; i < n; ++i) {
                int node;
                if (!(in >> node) || node < 0 || node > (magic>="CAMPAIGN_A_4"?22:6))
                    return false;
                t.path.push_back(node);
            }
            if(magic<"CAMPAIGN_A_4"){
                // Preserve a six-floor save's active room and all cards. Map earlier
                // choices to an equivalent continuous route when rooms moved.
                const int old=t.stage;
                bool inside=t.phase==Phase::Battle||t.phase==Phase::Defeat||t.phase==Phase::Shop||
                            t.phase==Phase::Camp||t.phase==Phase::Event;
                int rooms=std::min(6,old+int(inside));
                bool camp=t.path.size()>1 && t.path[1]==4;
                bool shop=t.path.size()>2 && t.path[2]==5;
                std::vector<int> route{0,2,shop?6:5,9,10,13,15,18,20,22};
                if(rooms==2 && !camp)route[1]=1;
                if(rooms==2 && camp && inside)route={0,1,3,8};
                int count=rooms<=4?rooms:rooms==5?9:10;
                if(rooms==2 && camp && inside)count=4;
                route.resize(count);t.path=route;t.stage=count-int(inside);
            } else {
                for(size_t i=0;i<t.path.size();++i){
                    auto available=World::next(t.path,int(i));
                    if(std::find(available.begin(),available.end(),t.path[i])==available.end())return false;
                }
                if(t.phase==Phase::Map && (t.stage>=10 || int(t.path.size())!=t.stage))return false;
            }
            if (!(in >> std::quoted(t.notice) >> std::quoted(core)))
                return false;
            in >> std::ws;
            if (!in.eof())
                return false;
            if (!core.empty()) {
                tmp.core_ = std::make_unique<adventure::Battle>(restoreCore(core));
                auto v = tmp.core_->view(0);
                if (v.players.size() != 1 || int(v.players[0].hero) != t.role || v.players[0].unit.hp != t.hp)
                    return false;
                if (t.phase == Phase::Battle && v.status != adventure::Status::Fighting)
                    return false;
                t.turn = v.round;
                tmp.sync();
                t.events.clear();
            } else if (t.phase == Phase::Battle)
                return false;
            if (t.selected < -1 || t.selected >= int(t.hand.size()))
                return false;
            *this = std::move(tmp);
            return true;
        } catch (const std::exception &) {
            return false;
        }
    }
    static uint32_t checksum(const std::string &text) {
        uint32_t h = 2166136261u;
        for (unsigned char c : text)
            h = (h ^ c) * 16777619u;
        return h;
    }
    bool save(const std::string &path) const {
        std::string data = encode();
        std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
        out << "EMBER_CAMPAIGN_3\n" << checksum(data) << '\n' << data;
        return bool(out);
    }
    bool load(const std::string &path) {
        std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
        std::string magic;
        uint32_t hash;
        if (!std::getline(in, magic) || (magic != "EMBER_CAMPAIGN_2" && magic != "EMBER_CAMPAIGN_3") ||
            !(in >> hash))
            return false;
        in.get();
        std::string data((std::istreambuf_iterator<char>(in)), {});
        return data.size() <= 131072 && checksum(data) == hash && decode(data);
    }
    bool valid() const {
        Game tmp;
        return tmp.decode(encode());
    }
};
} // namespace ember
