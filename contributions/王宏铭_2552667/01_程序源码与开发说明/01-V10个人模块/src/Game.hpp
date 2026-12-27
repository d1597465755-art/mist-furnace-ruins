#pragma once
#include "Battle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <sstream>

namespace ember {
enum class Phase {Menu,Map,Battle,Reward,Camp,Shop,Event,Victory,Defeat};
enum class Command {Role,Start,Menu,Route,SelectCard,Target,EndTurn,Reward,CampHeal,CampUpgrade,Leave,Buy,EventChoice,Page};
enum class EffectType{Damage,Block,Poison,ShieldDamage,Distill,Cleanse,Draw};
struct Effect{EffectType type;int amount;};
struct CardDef{std::string name,description;int cost;bool targeted,exhaust;std::vector<Effect> effects;};
inline const std::vector<CardDef>& database(){
    static const auto defs=[](){std::vector<CardDef> out;for(int i=0;i<int(adventure::cardCount);++i){const auto& c=adventure::cardInfo(static_cast<adventure::Card>(i));EffectType e=EffectType::Damage;switch(c.effect){case adventure::Effect::Block:e=EffectType::Block;break;case adventure::Effect::Poison:e=EffectType::Poison;break;case adventure::Effect::ShieldBash:e=EffectType::ShieldDamage;break;case adventure::Effect::Distill:e=EffectType::Distill;break;case adventure::Effect::Cleanse:e=EffectType::Cleanse;break;case adventure::Effect::Draw:e=EffectType::Draw;break;case adventure::Effect::PoisonWard:case adventure::Effect::PoisonStrike:case adventure::Effect::Amplify:e=EffectType::Poison;break;default:break;}out.push_back({c.name,c.description,c.cost,c.target==adventure::Target::Enemy,false,{{e,c.value}}});}return out;}();return defs;
}
struct Card{int id=0,level=0;std::string name()const{return database().at(id).name;}bool operator==(const Card& b)const{return id==b.id&&level==b.level;}};
struct Enemy{int kind=0,hp=0,maxHp=0,block=0,poison=0,weak=0,vulnerable=0;std::string name()const{return kind==0?"裂岭兽":kind==1?"苔关卫":"熔炉心";}};
struct Intent{int damage=0,shield=0,purge=0,poison=0;std::string name;};
struct State{
    Phase phase=Phase::Menu;int role=0,hp=54,maxHp=54,block=0,energy=0,strength=0,stage=0,turn=0,totalTurns=0,wins=0,gold=60,selected=-1,handPage=0,playerPoison=0,drawCount=0,discardCount=0;
    uint32_t rng=7651;uint64_t revision=0;bool boss=false;
    std::array<bool,3> relics{{true,false,false}};
    std::vector<Card> deck,hand,rewards,stock;std::vector<Enemy> enemies;
    std::vector<std::string> logs;std::vector<int> path;
    std::string notice="选择旅人，进入雾炉遗迹。";
};
class Game{
    std::unique_ptr<adventure::Battle> core_;
    std::vector<Intent> intents_;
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

    void sync(){if(!core_)return;auto v=core_->view(0);const auto& p=v.players.at(0);s.hp=p.unit.hp;s.maxHp=p.unit.maxHp;s.block=p.unit.block;s.playerPoison=p.unit.poison;s.energy=p.energy;s.drawCount=int(p.drawCount);s.discardCount=int(p.discardCount);s.hand.clear();for(auto c:v.ownHand)s.hand.push_back({int(c),0});s.enemies.clear();intents_.clear();
        for(const auto& foe:v.enemies){auto u=foe.unit;s.enemies.push_back({foe.kind==adventure::Enemy::RidgeHound?0:foe.kind==adventure::Enemy::MossWarden?1:3,u.hp,u.maxHp,u.block,u.poison});Intent action{};
            if(foe.intent){const auto& a=*foe.intent;action.name=a.kind==adventure::IntentKind::Attack?"攻击":a.kind==adventure::IntentKind::Guard?"架盾":"驱散中毒";if(a.kind==adventure::IntentKind::Attack){action.damage=a.value;action.poison=a.poisonOnHit;}if(a.kind==adventure::IntentKind::Guard)action.shield=a.value;if(a.kind==adventure::IntentKind::Purge)action.purge=a.value;}intents_.push_back(action);}
        s.totalTurns+=std::max(0,v.round-s.turn);s.turn=v.round;s.revision=v.revision;s.logs=v.log;
        if(s.phase==Phase::Battle&&v.status==adventure::Status::Won){++s.wins;++s.stage;s.gold+=25;s.selected=-1;if(s.boss){s.phase=Phase::Victory;s.notice="熔炉心熄灭，雾林重见天光。";}else{s.phase=Phase::Reward;std::vector<int> pool;for(auto c:adventure::rewardPool(s.role?adventure::Hero::Alchemist:adventure::Hero::Sentinel))pool.push_back(int(c));shuffle(pool);s.rewards.clear();for(int i=0;i<3;++i)s.rewards.push_back({pool[i],0});s.notice="战斗胜利，获得25金币。选择一张牌或跳过。";}}
        if(s.phase==Phase::Battle&&v.status==adventure::Status::Lost){s.phase=Phase::Defeat;s.selected=-1;s.notice="旅途结束。利用护盾、施毒与驱散意图，再试一次。";}
    }
public:
    State s;
    Game()=default;
    Game(const Game& b):core_(b.core_?std::make_unique<adventure::Battle>(*b.core_):nullptr),intents_(b.intents_),s(b.s){}
    Game& operator=(const Game& b){if(this!=&b){core_=b.core_?std::make_unique<adventure::Battle>(*b.core_):nullptr;intents_=b.intents_;s=b.s;}return *this;}
    Game(Game&&)=default;Game& operator=(Game&&)=default;
    std::string roleName()const{return s.role?"雾药师":"铸盾人";}
    std::string passive()const{return adventure::heroTalent(s.role?adventure::Hero::Alchemist:adventure::Hero::Sentinel);}
    uint32_t random(){s.rng=1664525u*s.rng+1013904223u;return s.rng;}
    template<class T>void shuffle(std::vector<T>& a){for(int i=int(a.size())-1;i>0;--i)std::swap(a[i],a[random()%uint32_t(i+1)]);}
    void start(int role,uint32_t seed=7651){core_.reset();s={};s.role=role==1;s.hp=s.maxHp=s.role?49:54;s.rng=seed;s.phase=Phase::Map;for(auto c:adventure::starterDeck(s.role?adventure::Hero::Alchemist:adventure::Hero::Sentinel))s.deck.push_back({int(c),0});s.notice="选择当前层亮起的节点。";}
    std::vector<int> routes()const{switch(s.stage){case 0:return {0};case 1:return {4,1};case 2:return {5,6};case 3:return {2};case 4:return {4};case 5:return {3};default:return {};}}
    static std::string routeName(int node){static const char* names[]={"裂岭兽","苔关卫","苔关卫","熔炉心","营火","商店","事件"};return node>=0&&node<7?names[node]:"未知";}
    bool route(int node){auto a=routes();if(s.phase!=Phase::Map||std::find(a.begin(),a.end(),node)==a.end())return false;s.path.push_back(node);s.selected=-1;core_.reset();
        if(node==4){s.phase=Phase::Camp;s.notice="恢复22点生命。为下一场战斗做好准备。";return true;}
        if(node==5){s.phase=Phase::Shop;s.stock={{s.role?10:3,0}};std::vector<int> offers=s.role?std::vector<int>{16,17,18,19}:std::vector<int>{12,13,14,15};shuffle(offers);for(int i=0;i<2;++i)s.stock.push_back({offers[i],0});s.notice="卡牌40金币；点击购买。";return true;}
        if(node==6){s.phase=Phase::Event;s.notice="摊位上留着一只药匣与一袋金币。";return true;}
        battle(node);return true;}
    void battle(int node,bool group=true){adventure::PlayerConfig p{};p.hero=s.role?adventure::Hero::Alchemist:adventure::Hero::Sentinel;p.hp=s.hp;for(auto c:s.deck)p.deck.push_back(static_cast<adventure::Card>(c.id));for(int i=0;i<3;++i)if(s.relics[i])p.relics.push_back(static_cast<adventure::Relic>(i));s.boss=node==3;s.phase=Phase::Battle;s.turn=0;s.selected=-1;s.handPage=0;auto enemy=node==0?adventure::Enemy::RidgeHound:node==3?adventure::Enemy::FurnaceHeart:adventure::Enemy::MossWarden;if(group){using E=adventure::Enemy;std::vector<adventure::EnemyConfig> foes=node==0?std::vector<adventure::EnemyConfig>{{E::RidgeHound,18,4},{E::RidgeHound,18,4}}:node==3?std::vector<adventure::EnemyConfig>{{E::FurnaceHeart,62,0},{E::RidgeHound,12,3}}:node==1?std::vector<adventure::EnemyConfig>{{E::MossWarden,28,6},{E::RidgeHound,15,3}}:std::vector<adventure::EnemyConfig>{{E::MossWarden,28,6},{E::RidgeHound,12,3},{E::RidgeHound,12,3}};core_=std::make_unique<adventure::Battle>(std::vector<adventure::PlayerConfig>{p},foes,random());}
        else {core_=std::make_unique<adventure::Battle>(std::vector<adventure::PlayerConfig>{p},enemy,random());}sync();s.notice="拖动攻击牌到指定敌人；防御牌拖入战场，或单击使用。";}
    Intent intent(int index)const{return index>=0&&index<int(intents_.size())?intents_[index]:Intent{};}
    adventure::Error playChecked(int index,int target,uint64_t revision){if(s.phase!=Phase::Battle||!core_)return adventure::Error::Finished;if(revision!=s.revision){s.notice=adventure::errorText(adventure::Error::StaleTurn);return adventure::Error::StaleTurn;}if(index<0||index>=int(s.hand.size()))return adventure::Error::InvalidCard;const auto& d=database()[s.hand[index].id];if(d.targeted&&(target<0||target>=int(s.enemies.size())||s.enemies[target].hp<=0))return adventure::Error::WrongTarget;auto error=core_->playCard(0,std::size_t(index),d.targeted?adventure::Target::Enemy:adventure::Target::Self,revision,d.targeted?std::size_t(target):0);if(error==adventure::Error::None){s.selected=-1;s.notice="";sync();}else s.notice=adventure::errorText(error);return error;}
    bool play(int index,int target=-1){return playChecked(index,target,s.revision)==adventure::Error::None;}
    bool endTurn(){if(s.phase!=Phase::Battle||!core_)return false;auto error=core_->endTurn(0,s.revision);if(error!=adventure::Error::None){s.notice=adventure::errorText(error);return false;}s.selected=-1;s.handPage=0;sync();return true;}
    bool dispatch(Command c,int value=0){switch(c){
        case Command::Role:if(s.phase!=Phase::Menu||value<0||value>1)return false;s.role=value;s.hp=s.maxHp=value?49:54;return true;
        case Command::Start:{if(s.phase!=Phase::Menu&&s.phase!=Phase::Victory&&s.phase!=Phase::Defeat)return false;int role=s.role;start(role);return true;}
        case Command::Menu:{int role=s.role;core_.reset();s={};s.role=role;s.hp=s.maxHp=role?49:54;return true;}
        case Command::Route:return route(value);
        case Command::SelectCard:if(s.phase!=Phase::Battle||value<0||value>=int(s.hand.size()))return false;if(database()[s.hand[value].id].cost>s.energy){s.notice="能量不足，卡牌未消耗。";return false;}if(!database()[s.hand[value].id].targeted)return play(value);s.selected=s.selected==value?-1:value;s.notice=s.selected<0?"已取消选牌。":"点击敌人确认，或按Esc取消。";return true;
        case Command::Target:return play(s.selected,value);
        case Command::EndTurn:return endTurn();
        case Command::Reward:if(s.phase!=Phase::Reward||value< -1||value>=int(s.rewards.size()))return false;if(value>=0)s.deck.push_back(s.rewards[value]);{int first=s.role?1:2,second=s.role?2:1;if(!s.relics[first])s.relics[first]=true;else s.relics[second]=true;}s.phase=Phase::Map;s.notice="卡牌与遗物已带入冒险；下一场生效。";core_.reset();return true;
        case Command::CampHeal:if(s.phase!=Phase::Camp)return false;s.hp=std::min(s.maxHp,s.hp+22);++s.stage;s.phase=Phase::Map;s.notice="营火恢复22生命。";return true;
        case Command::CampUpgrade:return false;
        case Command::Leave:if(s.phase!=Phase::Shop)return false;++s.stage;s.phase=Phase::Map;return true;
        case Command::Buy:if(s.phase!=Phase::Shop||value<0||value>=int(s.stock.size())||s.gold<40)return false;s.gold-=40;s.deck.push_back(s.stock[value]);s.stock.erase(s.stock.begin()+value);s.notice="购买成功。";return true;
        case Command::EventChoice:if(s.phase!=Phase::Event||value<0||value>1)return false;if(!value){s.hp=std::min(s.maxHp,s.hp+12);s.notice="药匣恢复12生命。";}else{s.gold+=35;s.notice="获得35金币。";}++s.stage;s.phase=Phase::Map;return true;
        case Command::Page:if(s.phase!=Phase::Battle||s.hand.size()<=5)return false;s.handPage=1-s.handPage;return true;
        }return false;}
    std::string encode()const{std::ostringstream out;out<<"CAMPAIGN_A_3 "<<int(s.phase)<<' '<<s.role<<' '<<s.hp<<' '<<s.stage<<' '<<s.totalTurns<<' '<<s.wins<<' '<<s.gold<<' '<<s.rng<<' '<<s.boss<<' '<<s.selected<<' ';for(bool r:s.relics)out<<r<<' ';for(const auto* pile:{&s.deck,&s.rewards,&s.stock}){out<<pile->size()<<' ';for(auto c:*pile)out<<c.id<<' ';}out<<s.path.size()<<' ';for(int p:s.path)out<<p<<' ';out<<std::quoted(s.notice)<<' '<<std::quoted(core_?core_->saveState():"");return out.str();}
    bool decode(const std::string& text){try{if(text.size()>131072)return false;Game tmp;auto& t=tmp.s;std::istringstream in(text);std::string magic,core;int phase,n;if(!(in>>magic>>phase>>t.role>>t.hp>>t.stage>>t.totalTurns>>t.wins>>t.gold>>t.rng>>t.boss>>t.selected)||(magic!="CAMPAIGN_A_2"&&magic!="CAMPAIGN_A_3")||phase<0||phase>8||t.role<0||t.role>1||t.stage<0||t.stage>6||t.totalTurns<0||t.totalTurns>100000||t.wins<0||t.wins>10||t.gold<0||t.gold>1000000)return false;t.phase=static_cast<Phase>(phase);t.maxHp=t.role?49:54;if(t.hp<0||t.hp>t.maxHp)return false;for(auto& r:t.relics)if(!(in>>r))return false;for(auto* pile:{&t.deck,&t.rewards,&t.stock}){if(!(in>>n)||n<0||n>100)return false;for(int i=0;i<n;++i){int id;if(!(in>>id)||id<0||id>=(magic=="CAMPAIGN_A_3"?int(adventure::cardCount):12))return false;pile->push_back({id,0});}}if(!(in>>n)||n<0||n>6)return false;for(int i=0;i<n;++i){int node;if(!(in>>node)||node<0||node>6)return false;t.path.push_back(node);}if(!(in>>std::quoted(t.notice)>>std::quoted(core)))return false;in>>std::ws;if(!in.eof())return false;if(!core.empty()){tmp.core_=std::make_unique<adventure::Battle>(restoreCore(core));auto v=tmp.core_->view(0);if(v.players.size()!=1||int(v.players[0].hero)!=t.role||v.players[0].unit.hp!=t.hp)return false;if(t.phase==Phase::Battle&&v.status!=adventure::Status::Fighting)return false;t.turn=v.round;tmp.sync();}else if(t.phase==Phase::Battle)return false;if(t.selected< -1||t.selected>=int(t.hand.size()))return false;*this=std::move(tmp);return true;}catch(const std::exception&){return false;}}
    static uint32_t checksum(const std::string& text){uint32_t h=2166136261u;for(unsigned char c:text)h=(h^c)*16777619u;return h;}
    bool save(const std::string& path)const{std::string data=encode();std::ofstream out(std::filesystem::u8path(path),std::ios::binary);out<<"EMBER_CAMPAIGN_3\n"<<checksum(data)<<'\n'<<data;return bool(out);}
    bool load(const std::string& path){std::ifstream in(std::filesystem::u8path(path),std::ios::binary);std::string magic;uint32_t hash;if(!std::getline(in,magic)||(magic!="EMBER_CAMPAIGN_2"&&magic!="EMBER_CAMPAIGN_3")||!(in>>hash))return false;in.get();std::string data((std::istreambuf_iterator<char>(in)),{});return data.size()<=131072&&checksum(data)==hash&&decode(data);}
    bool valid()const{Game tmp;return tmp.decode(encode());}
};
}
