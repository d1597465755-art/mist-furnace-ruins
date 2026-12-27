#include "../src/Game.hpp"
#include <iostream>
#include <stdexcept>
using namespace adventure;
int checks=0;
void need(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
int main(){try{
    PlayerConfig p{Hero::Sentinel,std::vector<Card>(8,Card::Strike),{Relic::BronzeBell},{}};
    Battle b({p},std::vector<EnemyConfig>{{Enemy::RidgeHound,6,4},{Enemy::RidgeHound,6,4}},1);
    auto snapshot=b.saveState();auto v=b.view(0);need(v.enemies.size()==2,"two enemies missing");need(b.playCard(0,0,Target::Enemy,v.revision,2)==Error::WrongTarget&&b.saveState()==snapshot,"bad target spends state");
    need(b.playCard(0,0,Target::Enemy,v.revision,1)==Error::None,"second target rejected");v=b.view(0);need(v.enemies[1].unit.hp==0&&v.enemies[0].unit.hp==6&&v.status==Status::Fighting,"killing second ends whole fight");snapshot=b.saveState();need(b.playCard(0,0,Target::Enemy,v.revision,1)==Error::WrongTarget&&snapshot==b.saveState(),"dead target spends state");need(b.playCard(0,0,Target::Enemy,v.revision,0)==Error::None&&b.view(0).status==Status::Won,"all dead does not win");
    auto restored=Battle::restoreState(b.saveState());need(restored.saveState()==b.saveState(),"terminal restore");
    // Killing the legacy first foe must neither win nor attack with a corpse.
    Battle c({p},std::vector<EnemyConfig>{{Enemy::RidgeHound,6,7},{Enemy::RidgeHound,20,7}},2);
    c.playCard(0,0,Target::Enemy,0,0);need(c.view(0).status==Status::Fighting,"first foe death wins early");c.endTurn(0,c.view(0).revision);need(c.view(0).players[0].unit.hp==51,"dead first foe still attacked");
    PlayerConfig poison{Hero::Alchemist,std::vector<Card>(8,Card::Venom),{Relic::BronzeBell,Relic::CopperCoil},{}};
    Battle d({poison},std::vector<EnemyConfig>{{Enemy::MossWarden,20,5},{Enemy::MossWarden,20,5}},3);
    d.playCard(0,0,Target::Enemy,0,1);v=d.view(0);need(v.enemies[0].unit.poison==0&&v.enemies[1].unit.poison==6,"poison/relic applied to wrong foe");need(v.enemies[0].intent->kind==IntentKind::Attack&&v.enemies[1].intent->kind==IntentKind::Purge,"intents not independent");d.endTurn(0,v.revision);v=d.view(0);need(v.enemies[1].unit.hp==14&&v.enemies[1].unit.poison==2&&v.players[0].unit.hp==48,"independent poison/purge order");
    poison.relics={Relic::BronzeBell};Battle e({poison},std::vector<EnemyConfig>{{Enemy::RidgeHound,5,7},{Enemy::RidgeHound,20,7}},4);e.playCard(0,0,Target::Enemy,0,0);e.endTurn(0,e.view(0).revision);v=e.view(0);need(v.enemies[0].unit.hp==0&&v.players[0].unit.hp==46&&v.status==Status::Fighting,"poison death did not skip one attack");
    // In a two-player party, a later enemy retargets after the first enemy kills someone.
    PlayerConfig low{Hero::Sentinel,{}, {},5},healthy{Hero::Sentinel,{}, {},{}};
    Battle duo({low,healthy},std::vector<EnemyConfig>{{Enemy::RidgeHound,10,7},{Enemy::RidgeHound,10,7}},5);duo.endTurn(0,0);duo.endTurn(1,1);v=duo.view(1);need(v.players[0].unit.hp==0&&v.players[1].unit.hp==47&&v.activePlayer==1,"group did not retarget living player");
    // Deterministic full-state save/replay of mixed encounters, both heroes.
    int games=0,commands=0;
    for(int role=0;role<2;++role)for(unsigned seed=1;seed<=24;++seed){PlayerConfig own{static_cast<Hero>(role),{},{Relic::BronzeBell,Relic::CopperCoil,Relic::NightLantern},{}};Battle game({own},std::vector<EnemyConfig>{{Enemy::MossWarden,24,5},{Enemy::RidgeHound,12,3},{Enemy::RidgeHound,12,3}},seed);int limit=0;
        while(game.view(0).status==Status::Fighting&&limit++<300){auto copy=Battle::restoreState(game.saveState());need(copy.saveState()==game.saveState(),"mixed restore mismatch");auto ownView=game.view(0);bool played=false;
            for(std::size_t i=0;i<ownView.ownHand.size()&&!played;++i)for(std::size_t target=0;target<ownView.enemies.size()&&!played;++target){auto info=cardInfo(ownView.ownHand[i]);if(game.playCard(0,i,info.target,ownView.revision,info.target==Target::Self?0:target)==Error::None){need(copy.playCard(0,i,info.target,ownView.revision,info.target==Target::Self?0:target)==Error::None,"copy command rejected");played=true;}}
            if(!played){game.endTurn(0,ownView.revision);copy.endTurn(0,ownView.revision);}need(game.saveState()==copy.saveState(),"mixed replay RNG differs");++commands;
        }need(limit<300,"mixed battle loops");++games;}
    ember::Game legacy;need(legacy.load("../tests/fixtures/v3-save.dat")&&legacy.s.enemies.size()==1,"V3 save not compatible");need(legacy.valid(),"legacy save cannot resave");
    bool threw=false;try{Battle invalid({p},std::vector<EnemyConfig>(4,{Enemy::RidgeHound,10,3}),1);}catch(const std::invalid_argument&){threw=true;}need(threw,"accepted four enemies");
    std::cout<<"{\"multi_checks\":"<<checks<<",\"mixed_battles\":"<<games<<",\"commands\":"<<commands<<",\"targeted_effects\":true,\"dead_enemy_skip\":true,\"duo_retarget\":true,\"v3_save_compatible\":true}"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
