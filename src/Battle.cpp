#include "Battle.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>
#include <sstream>
#include <iomanip>

namespace adventure {
namespace {

const std::array<CardInfo, cardCount> cards{{
    {"攻击", 1, Target::Enemy, Effect::Damage, 6, "造成 6 点伤害"},
    {"防御", 1, Target::Self, Effect::Block, 6, "获得 6 点护盾"},
    {"壁垒冲撞", 1, Target::Enemy, Effect::ShieldBash, 4, "造成 4 点伤害，加上自身当前护盾值"},
    {"立垒", 2, Target::Self, Effect::Block, 13, "获得 13 点护盾"},
    {"反突", 0, Target::Enemy, Effect::Damage, 3, "造成 3 点伤害"},
    {"横扫", 2, Target::Enemy, Effect::Damage, 14, "造成 14 点伤害"},
    {"腐蚀雾", 1, Target::Enemy, Effect::Poison, 5, "附加 5 层中毒"},
    {"浓缩萃取", 1, Target::Enemy, Effect::Distill, 3, "消耗敌人至多 3 层中毒，每层额外造成 3 点伤害，基础伤害 2"},
    {"孢子雨", 2, Target::Enemy, Effect::Poison, 9, "附加 9 层中毒"},
    {"净露", 0, Target::Self, Effect::Cleanse, 4, "清除自身中毒，获得 4 点护盾"},
    {"坚守", 1, Target::Self, Effect::Block, 9, "获得 9 点护盾"},
    {"盾锋", 1, Target::Enemy, Effect::GuardedStrike, 5, "造成 5 点伤害，获得 4 点护盾", 4},
    {"休整", 1, Target::Self, Effect::Draw, 2, "抽 2 张牌；牌库空时洗回弃牌堆"},
    {"破甲重击", 2, Target::Enemy, Effect::Pierce, 12, "造成 12 点穿透伤害，绕过护盾"},
    {"毒幕", 1, Target::Enemy, Effect::PoisonWard, 3, "附加 3 层中毒，获得 4 点护盾", 4},
    {"催化", 2, Target::Enemy, Effect::Amplify, 2, "目标现有中毒层数翻倍；没有中毒时不增加"},
    {"蚀骨针", 2, Target::Enemy, Effect::PoisonStrike, 8, "造成 8 点伤害，附加 3 层中毒", 3},
    {"佯攻",1,Target::Enemy,Effect::Feint,4,"先移除目标最多 4 点护盾，再造成 4 点伤害"},
    {"留一手",0,Target::Self,Effect::Reserve,1,"选另一张手牌留到下回合，照常抽牌"},
    {"侦察",1,Target::Self,Effect::Scout,3,"看牌库顶最多 3 张牌，取 1 张，其余按原顺序放回"},
    {"回身斩",1,Target::Enemy,Effect::TurnSlash,5,"造成 5 点伤害。出牌前有护盾，再抽 1 张"},
    {"碎盾猛攻",1,Target::Enemy,Effect::Shatter,4,"消耗自身最多 6 点护盾。造成 4 加消耗量两倍的伤害"},
    {"不动如山",2,Target::Self,Effect::Steadfast,12,"获得 12 点护盾。下回合开始保留全部剩余护盾一次"},
    {"取样",1,Target::Enemy,Effect::Sample,4,"造成 4 点伤害。出牌前目标已中毒，再抽 1 张"},
    {"毒性引爆",1,Target::Enemy,Effect::Detonate,6,"消耗最多 6 层中毒，每层使目标直接失去 2 点生命"},
    {"双相药剂",2,Target::Enemy,Effect::DualTincture,1,"按当前中毒层数立即毒发一次，保留全部毒层"},
}};

// The original twenty save slots include alternate names for three shared cards.
constexpr std::array<Card,29> saveCards{{
    Card::Strike, Card::Brace, Card::ShieldBash, Card::Bastion, Card::Riposte, Card::Sweep,
    Card::Strike, Card::Brace, Card::Venom, Card::Distill, Card::SporeBurst, Card::Antidote,
    Card::Holdfast, Card::ShieldEdge, Card::TacticalPlan, Card::ArmorPiercer,
    Card::ToxicWard, Card::TacticalPlan, Card::Catalyst, Card::ToxicLance,
    Card::Feint, Card::Reserve, Card::Scout, Card::TurnSlash, Card::Shatter, Card::Steadfast,
    Card::Sample, Card::Detonate, Card::DualTincture
}};

struct EnemyStats {
    const char* name;
    int hp;
};

EnemyStats enemyStats(Enemy enemy) {
    switch (enemy) {
    case Enemy::RidgeHound: return {"裂岭兽", 36};
    case Enemy::MossWarden: return {"苔关卫", 43};
    case Enemy::FurnaceHeart: return {"熔炉心", 62};
    }
    throw std::invalid_argument("unknown enemy");
}

int heroHp(Hero hero) {
    switch (hero) {
    case Hero::Sentinel: return 54;
    case Hero::Alchemist: return 49;
    }
    throw std::invalid_argument("unknown hero");
}

bool validRelic(Relic relic) {
    return int(relic)>=0 && int(relic)<relicCount;
}

} // namespace

Card cardFromSaveId(int id, bool extended) {
    if (id < 0 || id >= (extended ? int(saveCards.size()) : 12))
        throw std::invalid_argument("invalid saved card");
    return saveCards[id];
}

int cardSaveId(Card card) {
    const auto first = std::find(saveCards.begin(), saveCards.end(), card);
    if (first == saveCards.end()) throw std::invalid_argument("unknown card");
    return int(first - saveCards.begin());
}

const CardInfo& cardInfo(Card card) {
    return cards.at(static_cast<std::size_t>(card));
}

std::vector<Card> starterDeck(Hero hero) {
    switch (hero) {
    case Hero::Sentinel:
        return {Card::Strike, Card::Strike, Card::Strike, Card::Brace, Card::Brace,
                Card::Brace, Card::ShieldBash, Card::Riposte};
    case Hero::Alchemist:
        return {Card::Strike, Card::Strike, Card::Brace, Card::Brace,
                Card::Venom, Card::Venom, Card::Distill, Card::Antidote};
    }
    throw std::invalid_argument("unknown hero");
}

std::vector<Card> rewardPool(Hero hero) {
    switch (hero) {
    case Hero::Sentinel:
        return {Card::Strike, Card::Brace, Card::ShieldBash, Card::Bastion, Card::Riposte,
                Card::Sweep, Card::Holdfast, Card::ShieldEdge, Card::TacticalPlan, Card::ArmorPiercer,
                Card::Feint, Card::Reserve, Card::Scout, Card::TurnSlash, Card::Shatter, Card::Steadfast};
    case Hero::Alchemist:
        return {Card::Strike, Card::Brace, Card::Venom, Card::Distill, Card::SporeBurst,
                Card::Antidote, Card::ToxicWard, Card::TacticalPlan, Card::Catalyst, Card::ToxicLance,
                Card::Feint, Card::Reserve, Card::Scout, Card::Sample, Card::Detonate, Card::DualTincture};
    }
    throw std::invalid_argument("unknown hero");
}

const char* heroTalent(Hero hero) {
    switch (hero) {
    case Hero::Sentinel: return "余盾守护：自己回合开始时，保留剩余护盾的一半（向下取整）。";
    case Hero::Alchemist: return "药性耐受：自身中毒伤害减半（向下取整），层数仍正常衰减。";
    }
    throw std::invalid_argument("unknown hero");
}

const char* relicName(Relic relic) {
    switch (relic) {
    case Relic::BronzeBell: return "青铜铃";
    case Relic::CopperCoil: return "铜线圈";
    case Relic::NightLantern: return "夜行灯";
    case Relic::Feather: return "风羽";
    case Relic::Purse: return "行商钱袋";
    case Relic::Dew: return "露水瓶";
    case Relic::Flint: return "火石";
    case Relic::Rivet: return "盾铆钉";
    case Relic::Anvil: return "锻炉锤";
    case Relic::Buckle: return "铁环扣";
    case Relic::Still: return "蒸馏器";
    case Relic::Vial: return "琥珀瓶";
    default: break;
    }
    throw std::invalid_argument("unknown relic");
}

const char* relicDescription(Relic relic) {
    switch (relic) {
    case Relic::BronzeBell: return "战斗开始：获得4护盾，每场仅一次。";
    case Relic::CopperCoil: return "施毒出牌结算后：活着的目标额外获得1层中毒。催化不触发。";
    case Relic::NightLantern: return "自己回合结束：本回合已出至少2张牌时，获得3护盾。";
    case Relic::Feather: return "每场战斗的首回合额外抽 1 张牌。";
    case Relic::Purse: return "每场战斗胜利后额外获得 10 金币。";
    case Relic::Dew: return "战斗胜利时若仍存活，恢复 3 点生命。";
    case Relic::Flint: return "每回合首张牌若能直接攻击，伤害 +2。";
    case Relic::Rivet: return "打出防御或立垒时额外获得 2 点护盾。";
    case Relic::Anvil: return "壁垒冲撞和碎盾猛攻的伤害 +3。";
    case Relic::Buckle: return "自己的每个回合开始时获得 2 点护盾。";
    case Relic::Still: return "浓缩萃取的基础伤害 +3。";
    case Relic::Vial: return "打出净露或毒幕时额外获得 3 点护盾。";
    default: break;
    }
    throw std::invalid_argument("unknown relic");
}

const char* heroName(Hero hero) {
    switch (hero) {
    case Hero::Sentinel: return "铸盾人";
    case Hero::Alchemist: return "雾药师";
    }
    throw std::invalid_argument("unknown hero");
}

const char* enemyName(Enemy enemy) {
    return enemyStats(enemy).name;
}

const char* errorText(Error error) {
    switch (error) {
    case Error::None: return "操作成功";
    case Error::StaleTurn: return "战斗已更新，请按最新手牌重试";
    case Error::Finished: return "战斗已结束";
    case Error::UnknownPlayer: return "找不到该玩家";
    case Error::NotYourTurn: return "当前不是你的回合";
    case Error::InvalidCard: return "手牌中没有这张牌";
    case Error::WrongTarget: return "目标不符合该牌的要求";
    case Error::InsufficientEnergy: return "能量不足";
    }
    return "未知错误";
}

Battle::Battle(const std::vector<PlayerConfig>& party, Enemy enemy, std::uint32_t seed, EnemyScaling scaling)
    : scaling_(scaling), enemy_(enemy), foe_{enemyStats(enemy).hp, enemyStats(enemy).hp}, rng_(seed) {
    if (party.empty() || party.size() > 2) {
        throw std::invalid_argument("battle requires one or two players");
    }
    if (scaling_ == EnemyScaling::ByPartySize && party.size() == 2) {
        foe_.maxHp += foe_.maxHp / 2;
        foe_.hp = foe_.maxHp;
    }

    cycle_=party.front().cycle;
    if(cycle_<0 || cycle_>100000)throw std::invalid_argument("invalid cycle");
    for (const auto& config : party) {
        const int maxHp = config.maxHp ? config.maxHp : heroHp(config.hero);
        const int hp = config.hp.value_or(maxHp);
        if (hp <= 0 || hp > maxHp || config.deck.size() > 8192 || maxHp<heroHp(config.hero) || maxHp>1000000) {
            throw std::invalid_argument("invalid player health or deck size");
        }
        Player player{config.hero, {hp, maxHp}, 0, {}, {}, {}, {}, 0, false, {}};
        player.power=config.power; player.guard=config.guard;
        player.drawPile = config.deck.empty() ? starterDeck(config.hero) : config.deck;
        for (const Card card : player.drawPile) {
            cardInfo(card); // Reject undefined card IDs before starting the battle.
        }
        for (const Relic relic : config.relics) {
            if (!validRelic(relic) ||
                std::find(player.relics.begin(), player.relics.end(), relic) != player.relics.end()) {
                throw std::invalid_argument("invalid or duplicate relic");
            }
            player.relics.push_back(relic);
        }
        std::shuffle(player.drawPile.begin(), player.drawPile.end(), rng_);
        players_.push_back(std::move(player));
    }

    note(std::string("遭遇 ") + enemyName(enemy_));
    for (auto& player : players_) {
        fireStartRelics(player);
    }
    startPlayerTurn();
}

Battle::Battle(const std::vector<PlayerConfig>& party,const std::vector<EnemyConfig>& enemies,std::uint32_t seed,EnemyScaling scaling)
    :Battle(party,enemies.empty()?Enemy::RidgeHound:enemies[0].kind,seed,scaling){
    if(enemies.empty()||enemies.size()>3)throw std::invalid_argument("requires 1-3 enemies");
    for(std::size_t i=0;i<enemies.size();++i){const auto& config=enemies[i];auto stats=enemyStats(config.kind);
        if(config.hp<0||config.hp>10000||config.attack<0||config.attack>100)throw std::invalid_argument("invalid encounter enemy");
        int hp=config.hp?config.hp:stats.hp;
        hp=int((int64_t(hp)*(100+30*cycle_)+50)/100);
        if(scaling_==EnemyScaling::ByPartySize && party.size()==2)hp+=hp/2;
        if(i==0){foe_={hp,hp};attack_=config.attack;}else extras_.push_back({config.kind,{hp,hp},config.attack});
    }
    if(enemies.size()>1)note("敌人编队："+std::to_string(enemies.size())+"只，各自独立行动");
}
void Battle::swapEnemy(std::size_t index){if(index){auto& other=extras_.at(index-1);std::swap(enemy_,other.kind);std::swap(foe_,other.unit);std::swap(attack_,other.attack);}}

Error Battle::validateTurn(std::size_t player, std::uint64_t expectedRevision) const {
    if (player >= players_.size()) return Error::UnknownPlayer;
    if (status_ != Status::Fighting) return Error::Finished;
    if (expectedRevision != revision_) return Error::StaleTurn;
    if (player != active_) return Error::NotYourTurn;
    return Error::None;
}

Error Battle::playCard(std::size_t player,std::size_t handIndex,Target target,std::uint64_t expectedRevision){return playCard(player,handIndex,target,expectedRevision,0);}
Error Battle::playCard(std::size_t player,std::size_t handIndex,Target target,std::uint64_t expectedRevision,std::size_t enemyIndex, int choice) {
    const Error error = validateTurn(player, expectedRevision);
    if (error != Error::None) return error;

    Player& current = players_[player];
    if (handIndex >= current.hand.size()) return Error::InvalidCard;
    const Card card = current.hand[handIndex];
    const CardInfo& info = cardInfo(card);
    if (info.target != target) return Error::WrongTarget;
    if(target==Target::Enemy&&(enemyIndex>extras_.size()||(enemyIndex?extras_[enemyIndex-1].unit.hp:foe_.hp)<=0))return Error::WrongTarget;
    if(target==Target::Self&&enemyIndex!=0)return Error::WrongTarget;
    if (current.energy < info.cost) return Error::InsufficientEnergy;
    // Validate the second selection before spending energy or touching either pile.
    if (card==Card::Reserve) {
        if (choice<0 || size_t(choice)>=current.hand.size() || size_t(choice)==handIndex)
            return Error::WrongTarget;
    } else if (card==Card::Scout) {
        if (choice<0 || choice>=3 || size_t(choice)>=current.drawPile.size()) return Error::WrongTarget;
    } else if (choice!=-1) return Error::WrongTarget;
    for(auto& p:players_)p.events.clear();
    swapEnemy(enemyIndex);

    current.energy -= info.cost;
    current.hand.erase(current.hand.begin() + static_cast<std::ptrdiff_t>(handIndex));
    current.discardPile.push_back(card);
    ++current.cardsPlayed;
    note("玩家 " + std::to_string(player + 1) + " 打出 " + info.name);
    if (card==Card::Reserve) {
        auto it=current.hand.begin() + choice - (size_t(choice)>handIndex ? 1 : 0);
        current.retained.push_back(*it);
        current.hand.erase(it);
    } else if (card==Card::Scout) {
        auto it=current.drawPile.end()-1-choice;
        current.hand.push_back(*it);
        current.drawPile.erase(it);
    } else resolveCard(current, info);
    firePlayRelics(current, info);
    swapEnemy(enemyIndex);
    updateStatus();
    ++revision_;
    return Error::None;
}

Error Battle::endTurn(std::size_t player, std::uint64_t expectedRevision) {
    const Error error = validateTurn(player, expectedRevision);
    if (error != Error::None) return error;

    Player& current = players_[player];
    for(auto& p:players_)p.events.clear();
    fireEndRelics(current);
    discardHand(current);
    current.energy = 0;
    note("玩家 " + std::to_string(player + 1) + " 结束回合");
    advanceTurn();
    ++revision_;
    return Error::None;
}

void Battle::advanceTurn() {
    ++active_;
    while (status_ == Status::Fighting) {
        if (active_ == players_.size()) {
            runEnemyTurn();
            if (status_ != Status::Fighting) return;
            ++round_;
            active_ = 0;
        }
        if (players_[active_].unit.hp > 0) {
            startPlayerTurn();
            if (status_ != Status::Fighting || players_[active_].unit.hp > 0) return;
        }
        ++active_;
    }
}

void Battle::startPlayerTurn() {
    Player& player = players_[active_];
    // A Sentinel carries half of any remaining shield into its own turn.
    if (round_ > 1) {
        if (player.keepBlock) {
            player.keepBlock=false;
            note("不动如山触发，保留全部剩余护盾");
        } else {
        player.unit.block = player.hero == Hero::Sentinel ? player.unit.block / 2 : 0;
        if (player.hero == Hero::Sentinel && player.unit.block > 0)
            note("余盾守护触发，保留 " + std::to_string(player.unit.block) + " 点护盾");
        }
    }
    note("第 " + std::to_string(round_) + " 轮，玩家 " +
         std::to_string(active_ + 1) + " 行动");
    if (player.hero == Hero::Alchemist && player.unit.poison > 0)
        note("药性耐受触发，中毒伤害由 " + std::to_string(player.unit.poison) +
             " 降为 " + std::to_string(player.unit.poison / 2));
    tickPoison(player.unit, "玩家 " + std::to_string(active_ + 1), player.hero == Hero::Alchemist ? 2 : 1);
    updateStatus();
    if (player.unit.hp == 0) { killer_="中毒";return; }

    player.energy = 3;
    player.cardsPlayed = 0;
    player.hand.insert(player.hand.end(),player.retained.begin(),player.retained.end());
    player.retained.clear();
    drawCards(player, 5);
    for(auto r:player.relics) {
        if(r==Relic::Feather && round_==1 && (!player.drawPile.empty() || !player.discardPile.empty())){
            drawCards(player,1);trigger(player,r,"抽牌 +1");
        }
        if(r==Relic::Buckle){player.unit.block+=2;trigger(player,r,"护盾 +2");}
    }
}

void Battle::drawCards(Player& player, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        if (player.drawPile.empty()) {
            if (player.discardPile.empty()) break;
            player.drawPile.swap(player.discardPile);
            std::shuffle(player.drawPile.begin(), player.drawPile.end(), rng_);
            note("玩家 " + std::to_string(active_ + 1) + " 洗牌");
        }
        player.hand.push_back(player.drawPile.back());
        player.drawPile.pop_back();
    }
}

void Battle::discardHand(Player& player) {
    player.discardPile.insert(player.discardPile.end(), player.hand.begin(), player.hand.end());
    player.hand.clear();
}

void Battle::resolveCard(Player& player, const CardInfo& base) {
    auto info=base;
    const auto e=info.effect;
    const bool hit=e==Effect::Damage || e==Effect::Feint || e==Effect::TurnSlash || e==Effect::Sample ||
        e==Effect::Shatter || e==Effect::ShieldBash || e==Effect::GuardedStrike || e==Effect::Pierce ||
        e==Effect::PoisonStrike || e==Effect::Distill;
    int bonus=hit?player.power:0;
    if(e==Effect::Block || e==Effect::Cleanse || e==Effect::Steadfast)info.value+=player.guard;
    if(e==Effect::PoisonWard || e==Effect::GuardedStrike)info.secondaryValue+=player.guard;
    for(auto r:player.relics){
        if(r==Relic::Flint && hit && player.cardsPlayed==1){bonus+=2;trigger(player,r,"伤害 +2");}
        if(r==Relic::Anvil && (e==Effect::ShieldBash || e==Effect::Shatter)){bonus+=3;trigger(player,r,"伤害 +3");}
        if(r==Relic::Still && e==Effect::Distill){bonus+=3;trigger(player,r,"伤害 +3");}
    }
    if(e!=Effect::Distill)info.value+=bonus;
    switch (info.effect) {
    case Effect::Reserve: case Effect::Scout: break; // resolved with the private selection
    case Effect::Feint:
        foe_.block=std::max(0,foe_.block-4);
        damage(foe_,info.value,enemyName(enemy_)); break;
    case Effect::TurnSlash: case Effect::Sample: {
        bool draw=info.effect==Effect::TurnSlash ? player.unit.block>0 : foe_.poison>0;
        damage(foe_,info.value,enemyName(enemy_));
        if(draw)drawCards(player,1);
        break;
    }
    case Effect::Shatter: {
        int used=std::min(6,player.unit.block);
        player.unit.block-=used;
        damage(foe_,info.value+used*2,enemyName(enemy_)); break;
    }
    case Effect::Steadfast:
        player.unit.block+=info.value; player.keepBlock=true; break;
    case Effect::Detonate: case Effect::DualTincture: {
        bool consume=info.effect==Effect::Detonate;
        int stacks=consume?std::min(info.value,foe_.poison):foe_.poison;
        if(consume)foe_.poison-=stacks;
        int lost=std::min(foe_.hp,stacks*(consume?2:1));
        foe_.hp-=lost;
        note(info.name+"使目标失去 "+std::to_string(lost)+" 点生命");break;
    }
    case Effect::Damage:
        damage(foe_, info.value, enemyName(enemy_));
        break;
    case Effect::Block:
        player.unit.block += info.value;
        note("获得 " + std::to_string(info.value) + " 点护盾");
        break;
    case Effect::Poison:
        foe_.poison += info.value;
        note("敌人中毒 +" + std::to_string(info.value));
        break;
    case Effect::ShieldBash:
        damage(foe_, info.value + player.unit.block, enemyName(enemy_));
        break;
    case Effect::Distill: {
        const int used = std::min(foe_.poison, info.value);
        foe_.poison -= used;
        note("浓缩萃取消耗 " + std::to_string(used) + " 层中毒");
        damage(foe_, 2 + bonus + used * 3, enemyName(enemy_));
        break;
    }
    case Effect::Cleanse:
        player.unit.poison = 0;
        player.unit.block += info.value;
        note("净露清除自身中毒，获得 " + std::to_string(info.value) + " 点护盾");
        break;
    case Effect::Draw:
        drawCards(player, static_cast<std::size_t>(info.value));
        note(info.name + "结算，当前手牌 " + std::to_string(player.hand.size()) + " 张");
        break;
    case Effect::GuardedStrike:
        damage(foe_, info.value, enemyName(enemy_));
        player.unit.block += info.secondaryValue;
        note("盾锋获得 " + std::to_string(info.secondaryValue) + " 点护盾");
        break;
    case Effect::Pierce: {
        int lost = std::min(foe_.hp, info.value);foe_.hp -= lost;
        note("破甲重击绕过护盾，生命减少 " + std::to_string(lost));
        break;
    }
    case Effect::PoisonWard:
        foe_.poison += info.value;player.unit.block += info.secondaryValue;
        note("毒幕附加 " + std::to_string(info.value) + " 层中毒，获得 " + std::to_string(info.secondaryValue) + " 点护盾");
        break;
    case Effect::Amplify:
        foe_.poison = std::min(1000000, foe_.poison * info.value);
        note("催化结算，目标中毒 " + std::to_string(foe_.poison) + " 层");
        break;
    case Effect::PoisonStrike:
        damage(foe_, info.value, enemyName(enemy_));
        if (foe_.hp > 0) {foe_.poison += info.secondaryValue;note("蚀骨针附加 " + std::to_string(info.secondaryValue) + " 层中毒");}
        break;
    }
}

void Battle::damage(Unit& unit, int amount, const std::string& name) {
    const bool breaksPressure = &unit == &foe_ && enemy_ == Enemy::FurnaceHeart &&
        round_ % 3 == 0 && unit.block > 0 && amount >= unit.block;
    const int absorbed = std::min(amount, unit.block);
    unit.block -= absorbed;
    const int lostHp = std::min(unit.hp, amount - absorbed);
    unit.hp -= lostHp;
    note(name + " 护盾吸收 " + std::to_string(absorbed) +
         "，生命减少 " + std::to_string(lostHp));
    if (breaksPressure && unit.hp > 0) {
        note("蓄压护盾被击破，下一击降至 " + std::to_string(makeIntent().value) + " 点伤害");
    }
}

void Battle::tickPoison(Unit& unit, const std::string& name, int divisor) {
    if (unit.poison == 0) return;
    const int lostHp = std::min(unit.hp, unit.poison / divisor);
    unit.hp -= lostHp;
    --unit.poison;
    note(name + " 因中毒失去 " + std::to_string(lostHp) +
         " 点生命，剩余 " + std::to_string(unit.poison) + " 层");
}

Intent Battle::makeIntent()const{return makeIntent(enemy_,foe_,attack_);}
Intent Battle::makeIntent(Enemy kind,const Unit& unit,int attack) const {
    if (kind == Enemy::MossWarden && unit.poison >= 5) {
        return {IntentKind::Purge, 3, std::nullopt};
    }
    if (kind != Enemy::RidgeHound && round_ % 3 == 2) {
        if (kind == Enemy::MossWarden) return {IntentKind::Guard, scaled(7), std::nullopt};
        const auto alive = std::count_if(players_.begin(), players_.end(),
            [](const Player& player) { return player.unit.hp > 0; });
        return {IntentKind::Guard, scaled(scaling_ == EnemyScaling::ByPartySize && alive == 2 ? 17 : 11), std::nullopt, 0,
                "蓄压。下一轮击破这层护盾可削弱重击"};
    }
    std::size_t target = 0;
    while (players_[target].unit.hp == 0) ++target;
    for (std::size_t i = target + 1; i < players_.size(); ++i) {
        const int hp = players_[i].unit.hp;
        if (hp > 0 && hp < players_[target].unit.hp) target = i;
    }
    int amount = 7;
    if (kind == Enemy::MossWarden) amount = 8;
    if (kind == Enemy::FurnaceHeart) {
        if (round_ % 3 != 0) return {IntentKind::Attack, scaled(attack > 0 ? attack : 10), target};
        const int full = scaled(attack > 0 ? attack : 17);
        const int weak = scaled(std::max(1, (attack > 0 ? attack : 17) - 9));
        if (unit.block > 0) {
            return {IntentKind::Attack, full, target, 0,
                "蓄压重击，打破剩余护盾可降至 " + std::to_string(weak) + " 点"};
        }
        return {IntentKind::Attack, weak, target, 0, "护盾已击破，重击削弱"};
    }
    if(attack>0)amount=attack;
    const int poisonOnHit = kind == Enemy::MossWarden && round_ % 3 == 0 ? 3 : 0;
    return {IntentKind::Attack, scaled(amount), target, poisonOnHit};
}

void Battle::runEnemyTurn(){for(std::size_t i=0;i<=extras_.size();++i){swapEnemy(i);if(foe_.hp>0)runOneEnemyTurn();swapEnemy(i);if(status_!=Status::Fighting)return;}}
void Battle::runOneEnemyTurn() {
    // Freeze the displayed action before poison. Poison can prevent it by killing the enemy.
    const Intent intent = makeIntent();
    foe_.block = 0;
    tickPoison(foe_, enemyName(enemy_));
    updateStatus();
    if (status_ != Status::Fighting||foe_.hp<=0) return;

    switch (intent.kind) {
    case IntentKind::Attack: {
        const std::size_t target = *intent.targetPlayer;
        note(std::string(enemyName(enemy_)) + " 发动攻击");
        damage(players_[target].unit, intent.value, "玩家 " + std::to_string(target + 1));
        if (!players_[target].unit.hp) killer_=enemyName(enemy_);
        if (players_[target].unit.hp > 0 && intent.poisonOnHit > 0) {
            players_[target].unit.poison += intent.poisonOnHit;
            note("玩家 " + std::to_string(target + 1) + " 中毒 +" +
                 std::to_string(intent.poisonOnHit));
        }
        break;
    }
    case IntentKind::Guard:
        foe_.block += intent.value;
        note("敌人获得 " + std::to_string(intent.value) + " 点护盾");
        if (enemy_ == Enemy::FurnaceHeart) note("熔炉心开始蓄压");
        break;
    case IntentKind::Purge: {
        const int cleared = std::min(foe_.poison, intent.value);
        foe_.poison -= cleared;
        note("敌人驱散了 " + std::to_string(cleared) + " 层中毒");
        break;
    }
    }
    updateStatus();
}

void Battle::trigger(Player& p, Relic r, std::string detail){
    p.events.push_back({int(r),detail});
    note(std::string(relicName(r))+"触发，"+detail);
}

void Battle::fireStartRelics(Player& player) {
    for (const Relic relic : player.relics) {
        if (relic == Relic::BronzeBell) {
            player.unit.block += 4;
            trigger(player,relic,"护盾 +4");
        }
    }
}

void Battle::firePlayRelics(Player& player, const CardInfo& info) {
    for (const Relic relic : player.relics) {
        if (relic == Relic::CopperCoil && (info.effect == Effect::Poison ||
            info.effect == Effect::PoisonWard || info.effect == Effect::PoisonStrike) && foe_.hp > 0) {
            ++foe_.poison;
            trigger(player,relic,"中毒 +1");
        }
        if(relic==Relic::Rivet && info.effect==Effect::Block && (info.value==6 || info.value==13)){
            player.unit.block+=2;trigger(player,relic,"护盾 +2");
        }
        if(relic==Relic::Vial && (info.effect==Effect::Cleanse || info.effect==Effect::PoisonWard)){
            player.unit.block+=3;trigger(player,relic,"护盾 +3");
        }
    }
}

void Battle::fireEndRelics(Player& player) {
    for (const Relic relic : player.relics) {
        if (relic == Relic::NightLantern && player.cardsPlayed >= 2) {
            player.unit.block += 3;
            trigger(player,relic,"护盾 +3");
        }
    }
}

void Battle::updateStatus() {
    if (status_ != Status::Fighting) return;
    if (foe_.hp == 0&&std::all_of(extras_.begin(),extras_.end(),[](const Foe& e){return e.unit.hp==0;})) {
        status_ = Status::Won;
        note("战斗胜利");
    } else if (std::none_of(players_.begin(), players_.end(),
                            [](const Player& player) { return player.unit.hp > 0; })) {
        status_ = Status::Lost;
        note("队伍战败");
    }
}

void Battle::note(std::string entry) {
    constexpr std::size_t maxLogEntries = 48;
    if (log_.size() == maxLogEntries) log_.erase(log_.begin());
    log_.push_back(std::move(entry));
}

Battle::Battle(RestoreTag) : enemy_(Enemy::RidgeHound), foe_{0,0} {}

std::string Battle::saveState() const {
    std::ostringstream out;
    // Keep the existing solo save format. Only a fixed two-seat battle needs a mode marker.
    const bool fixedPair = scaling_ == EnemyScaling::Fixed && players_.size() == 2;
    out << "BATTLE_A_5 " << fixedPair << ' ' << cycle_ << ' '  << int(enemy_) << ' ' << int(status_) << ' ' << active_ << ' ' << round_ << ' ' << revision_ << ' ';
    auto unit=[&](const Unit& u){out<<u.hp<<' '<<u.maxHp<<' '<<u.block<<' '<<u.poison<<' ';};
    unit(foe_);out<<attack_<<' '<<extras_.size()<<' ';for(const auto& e:extras_){out<<int(e.kind)<<' '<<e.attack<<' ';unit(e.unit);}out<<players_.size()<<' ';
    for(const auto& p:players_){out<<int(p.hero)<<' ';unit(p.unit);out<<p.power<<' '<<p.guard<<' '<<p.energy<<' '<<p.cardsPlayed<<' ';
        for(const auto* pile:{&p.drawPile,&p.hand,&p.discardPile}){out<<pile->size()<<' ';for(Card c:*pile)out<<cardSaveId(c)<<' ';}
        out<<p.keepBlock<<' '<<p.retained.size()<<' ';
        for(Card c:p.retained)out<<cardSaveId(c)<<' ';
        out<<p.relics.size()<<' ';for(Relic r:p.relics)out<<int(r)<<' ';
    }
    out<<log_.size()<<' ';for(const auto& line:log_)out<<std::quoted(line)<<' ';
    out<<rng_;return out.str();
}

Battle Battle::restoreState(const std::string& payload){
    if(payload.size()>65536)throw std::invalid_argument("battle save too large");
    Battle b(RestoreTag{});std::istringstream in(payload);std::string magic;int enemy,status,count;
    if(!(in>>magic))throw std::invalid_argument("missing battle header");
    bool extended=magic=="BATTLE_A_5";
    if(extended){
        bool fixed;
        if(!(in>>fixed>>b.cycle_)||b.cycle_<0||b.cycle_>100000)throw std::invalid_argument("invalid cycle");
        magic=fixed?"BATTLE_A_4_FIXED":"BATTLE_A_4";
    }
    if(magic=="BATTLE_A_4_FIXED"){
        b.scaling_=EnemyScaling::Fixed;
        magic="BATTLE_A_4";
    }
    if(!(in>>enemy>>status>>b.active_>>b.round_>>b.revision_)||(magic!="BATTLE_A_1"&&magic!="BATTLE_A_2"&&magic!="BATTLE_A_3"&&magic!="BATTLE_A_4")||enemy<0||enemy>2||status<0||status>2||b.round_<1||b.round_>100000)throw std::invalid_argument("invalid battle header");
    b.enemy_=static_cast<Enemy>(enemy);b.status_=static_cast<Status>(status);
    auto unit=[&](Unit& u){if(!(in>>u.hp>>u.maxHp>>u.block>>u.poison)||u.maxHp<1||u.maxHp>10000000||u.hp<0||u.hp>u.maxHp||u.block<0||u.block>1000000||u.poison<0||u.poison>1000000)throw std::invalid_argument("invalid saved unit");};
    unit(b.foe_);
    if(magic!="BATTLE_A_1"){int n;if(!(in>>b.attack_>>n)||b.attack_<0||b.attack_>100||n<0||n>2)throw std::invalid_argument("invalid encounter save");
        for(int i=0;i<n;++i){int kind,attack;if(!(in>>kind>>attack)||kind<0||kind>2||attack<0||attack>100)throw std::invalid_argument("invalid saved enemy");Foe e{static_cast<Enemy>(kind),{1,1},attack};unit(e.unit);b.extras_.push_back(e);}}
    if(!(in>>count)||count<1||count>2)throw std::invalid_argument("invalid saved party");
    for(int i=0;i<count;++i){Player p{};int hero,n;if(!(in>>hero)||hero<0||hero>1)throw std::invalid_argument("invalid saved hero");p.hero=static_cast<Hero>(hero);unit(p.unit);
        if(extended && (!(in>>p.power>>p.guard)||p.power<0||p.guard<0||p.power>1000000||p.guard>1000000))throw std::invalid_argument("invalid bonuses");
        if(p.unit.maxHp<heroHp(p.hero)||!(in>>p.energy>>p.cardsPlayed)||p.energy<0||p.energy>3||p.cardsPlayed<0||p.cardsPlayed>100)throw std::invalid_argument("invalid saved player");
        std::size_t total=0;
        for(auto* pile:{&p.drawPile,&p.hand,&p.discardPile}){if(!(in>>n)||n<0||n>8192)throw std::invalid_argument("invalid saved pile");for(int j=0;j<n;++j){int id;if(!(in>>id))throw std::invalid_argument("missing saved card");pile->push_back(cardFromSaveId(id,magic=="BATTLE_A_3"||magic=="BATTLE_A_4"));}total+=pile->size();}
        if(magic=="BATTLE_A_4"){
            if(!(in>>p.keepBlock>>n)||n<0||n>100)throw std::invalid_argument("invalid retained count");
            total+=n;
            for(int j=0;j<n;++j){
                int id;
                if(!(in>>id))throw std::invalid_argument("invalid retained card");
                p.retained.push_back(cardFromSaveId(id,true));
            }
        }
        if(total<1||total>8192||!(in>>n)||n<0||n>relicCount)throw std::invalid_argument("invalid saved deck or relics");
        for(int j=0;j<n;++j){int id;if(!(in>>id)||id<0||id>=relicCount||std::find(p.relics.begin(),p.relics.end(),static_cast<Relic>(id))!=p.relics.end())throw std::invalid_argument("invalid saved relic");p.relics.push_back(static_cast<Relic>(id));}
        b.players_.push_back(std::move(p));
    }
    if(!(in>>count)||count<0||count>48)throw std::invalid_argument("invalid saved log");
    for(int i=0;i<count;++i){std::string line;if(!(in>>std::quoted(line))||line.size()>4096)throw std::invalid_argument("invalid saved log entry");b.log_.push_back(std::move(line));}
    if(!(in>>b.rng_))throw std::invalid_argument("invalid saved random state");
    in>>std::ws;
    if(!in.eof()||b.active_>b.players_.size())throw std::invalid_argument("invalid trailing state");
    const bool living=std::any_of(b.players_.begin(),b.players_.end(),[](const Player& p){return p.unit.hp>0;});
    const bool foeAlive=b.foe_.hp>0||std::any_of(b.extras_.begin(),b.extras_.end(),[](const Foe& e){return e.unit.hp>0;});
    if((b.status_==Status::Fighting&&(!foeAlive||!living||b.active_>=b.players_.size()||b.players_[b.active_].unit.hp<=0))||(b.status_==Status::Won&&foeAlive)||(b.status_==Status::Lost&&(living||!foeAlive)))throw std::invalid_argument("inconsistent saved result");
    return b;
}

BattleView Battle::view(std::size_t viewer) const {
    BattleView result{};
    if(viewer<players_.size())result.events=players_[viewer].events;
    result.killer=killer_;
    result.status = status_;
    result.round = round_;
    result.revision = revision_;
    result.enemy = enemy_;
    result.enemyUnit = foe_.view();
    if (status_ == Status::Fighting) {
        result.activePlayer = active_;
        if(foe_.hp>0)result.enemyIntent = makeIntent();
    }
    for (const auto& player : players_) {
        result.players.push_back({player.hero, player.unit.view(), player.energy,
                                  player.drawPile.size(), player.hand.size(),
                                  player.discardPile.size(), player.relics});
    }
    if (viewer < players_.size()) result.ownHand = players_[viewer].hand;
    if(status_==Status::Fighting && viewer==active_ && viewer<players_.size() &&
       std::find(result.ownHand.begin(),result.ownHand.end(),Card::Scout)!=result.ownHand.end()){
        const auto& pile=players_[viewer].drawPile;
        for(size_t i=0;i<std::min<size_t>(3,pile.size());++i) result.scoutTop.push_back(pile[pile.size()-1-i]);
    }
    result.log = log_;
    result.enemies.push_back({enemy_,foe_.view(),status_==Status::Fighting&&foe_.hp>0?std::optional<Intent>(makeIntent()):std::nullopt});
    for(const auto& e:extras_)result.enemies.push_back({e.kind,e.unit.view(),status_==Status::Fighting&&e.unit.hp>0?std::optional<Intent>(makeIntent(e.kind,e.unit,e.attack)):std::nullopt});
    return result;
}

} // namespace adventure
