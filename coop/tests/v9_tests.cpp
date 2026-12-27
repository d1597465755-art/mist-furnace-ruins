#include "Battle.hpp"
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>
using namespace adventure;
int checks=0;
void need(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
bool logged(const Battle& b,const std::string& message){for(auto& s:b.view(0).log)if(s.find(message)!=std::string::npos)return true;return false;}
Error play(Battle& b,Card card,size_t target=0){auto v=b.view(0);auto found=std::find(v.ownHand.begin(),v.ownHand.end(),card);need(found!=v.ownHand.end(),"fixture card not drawn");return b.playCard(0,size_t(found-v.ownHand.begin()),cardInfo(card).target,v.revision,target);}
void round(Battle& b){need(b.endTurn(0,b.view(0).revision)==Error::None,"end turn failed");}
int main(){try{
    need(cardCount==26,"card database incomplete");std::set<Card> all,shared;
    for(auto hero:{Hero::Sentinel,Hero::Alchemist}){auto pool=rewardPool(hero);need(pool.size()==16&&std::set<Card>(pool.begin(),pool.end()).size()==16,"role pool duplicates");for(auto card:pool){if(!all.insert(card).second)shared.insert(card);auto info=cardInfo(card);need(!info.name.empty()&&!info.description.empty()&&info.cost>=0&&info.cost<=3,"invalid card definition");}need(starterDeck(hero).size()==8,"starter deck changed");}
    need(all.size()==cardCount && shared==std::set<Card>{Card::Strike,Card::Brace,Card::TacticalPlan,Card::Feint,Card::Reserve,Card::Scout},"wrong shared card identities");
    Battle defense({{Hero::Sentinel,{Card::ShieldEdge},{},{}}},Enemy::MossWarden,1);need(play(defense,Card::ShieldEdge)==Error::None,"shield edge");need(defense.view(0).enemyUnit.hp==38&&defense.view(0).players[0].unit.block==4,"attack/block combination");
    Battle pierce({{Hero::Sentinel,{Card::ArmorPiercer},{},{}}},Enemy::MossWarden,1);round(pierce);round(pierce);need(pierce.view(0).enemyUnit.block==7,"guard fixture");need(play(pierce,Card::ArmorPiercer)==Error::None,"pierce");need(pierce.view(0).enemyUnit.hp==31&&pierce.view(0).enemyUnit.block==7,"piercing consumes shield or wrong hp");
    Battle ward({{Hero::Alchemist,{Card::ToxicWard,Card::ToxicWard},{Relic::CopperCoil},{}}},Enemy::MossWarden,1);need(play(ward,Card::ToxicWard)==Error::None,"toxic ward");need(ward.view(0).enemyUnit.poison==4&&ward.view(0).players[0].unit.block==4&&ward.view(0).enemyIntent->kind==IntentKind::Attack,"ward or relic interaction");need(play(ward,Card::ToxicWard)==Error::None&&ward.view(0).enemyUnit.poison==8&&ward.view(0).enemyIntent->kind==IntentKind::Purge,"poison does not update intent");
    Battle catalyst({{Hero::Alchemist,{Card::Venom,Card::Catalyst},{Relic::CopperCoil},{}}},Enemy::MossWarden,1);play(catalyst,Card::Venom);need(play(catalyst,Card::Catalyst)==Error::None&&catalyst.view(0).enemyUnit.poison==12,"catalyst doubles or coil triggered twice");round(catalyst);need(catalyst.view(0).enemyUnit.hp==31&&catalyst.view(0).enemyUnit.poison==8,"poison/purge sequence after catalyst");
    Battle empty({{Hero::Alchemist,{Card::Catalyst},{Relic::CopperCoil},{}}},Enemy::RidgeHound,1);need(play(empty,Card::Catalyst)==Error::None&&empty.view(0).enemyUnit.poison==0&&empty.view(0).players[0].energy==1,"empty catalyst differs from description");
    Battle lance({{Hero::Alchemist,{Card::ToxicLance},{Relic::CopperCoil},{}}},Enemy::MossWarden,1);need(play(lance,Card::ToxicLance)==Error::None&&lance.view(0).enemyUnit.hp==35&&lance.view(0).enemyUnit.poison==4,"toxic lance effects");
    Battle lethal({{Hero::Alchemist,{Card::ToxicLance},{Relic::CopperCoil},{}}},std::vector<EnemyConfig>{{Enemy::RidgeHound,5,3},{Enemy::RidgeHound,20,3}},1);play(lethal,Card::ToxicLance);need(lethal.view(0).enemies[0].unit.hp==0&&lethal.view(0).enemies[0].unit.poison==0&&lethal.view(0).enemies[1].unit.hp==20&&lethal.view(0).status==Status::Fighting,"poison corpse or wrong target");
    for(auto hero:{Hero::Sentinel,Hero::Alchemist}){
        const Card draw=Card::TacticalPlan;
        Battle drawing({{hero,std::vector<Card>(8,draw),{},{}}},Enemy::RidgeHound,1);need(drawing.view(0).ownHand.size()==5,"draw fixture");
        for(int i=0;i<3;++i){need(play(drawing,draw)==Error::None,"draw play");auto v=drawing.view(0);need(v.ownHand.size()==size_t(6+i)&&v.players[0].energy==2-i,"draw card quantity or energy");need(v.ownHand.size()+v.players[0].drawCount+v.players[0].discardCount==8,"draw duplicates or loses cards");need(Battle::restoreState(drawing.saveState()).saveState()==drawing.saveState(),"draw RNG restore");}
        auto before=drawing.saveState();need(play(drawing,draw)==Error::InsufficientEnergy&&drawing.saveState()==before,"failed draw consumes state");
        Battle shortDeck({{hero,{draw},{},{}}},Enemy::RidgeHound,1);play(shortDeck,draw);need(shortDeck.view(0).ownHand.size()==1&&shortDeck.view(0).players[0].drawCount==0&&logged(shortDeck,"洗牌"),"draw empty piles handling");
    }
    for(auto hero:{Hero::Sentinel,Hero::Alchemist}){
        Battle poison({{hero,{Card::Bastion},{},{}}},Enemy::MossWarden,1);
        for(int i=0;i<3;++i){play(poison,Card::Bastion);round(poison);}
        auto v=poison.view(0);need(v.players[0].unit.hp==(hero==Hero::Sentinel?51:48)&&v.players[0].unit.poison==2,"poison resistance amount or decay");
        if(hero==Hero::Alchemist){need(logged(poison,"药性耐受触发"),"talent not logged");for(int i=0;i<2;++i){play(poison,Card::Bastion);round(poison);}need(poison.view(0).players[0].unit.hp==47&&poison.view(0).players[0].unit.poison==0,"odd poison damage or final stack decay");}
    }
    std::cout<<"{\"combat_extension_checks\":"<<checks<<",\"card_types\":26,\"poison_talent\":true,\"draw_shuffle\":true}"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
