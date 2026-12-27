#include "../src/View.hpp"
#include <iostream>
#include <stdexcept>
#include <random>
using namespace ember;
int checks=0,roundtrips=0;
void expect(bool c,const char* label){++checks;if(!c)throw std::runtime_error(label);}
double score(const adventure::BattleView& a,const adventure::BattleView& b,int who){double n=(a.enemyUnit.hp-b.enemyUnit.hp)*2.0+(b.enemyUnit.poison-a.enemyUnit.poison)*2.8;
    int damage=a.enemyIntent&&a.enemyIntent->kind==adventure::IntentKind::Attack?a.enemyIntent->value:0;
    if(a.enemyIntent&&a.enemyIntent->kind==adventure::IntentKind::Attack&&a.enemyIntent->targetPlayer&&int(*a.enemyIntent->targetPlayer)!=who)damage=0;
    n+=1.5*(std::min(damage,b.players[who].unit.block)-std::min(damage,a.players[who].unit.block));
    n+=2*(a.players[who].unit.poison-b.players[who].unit.poison);
    if(b.status==adventure::Status::Won)n+=1000;
    return n;
}
int main(){try{
    using namespace adventure;
    // New persistence APIs preserve original single- and two-player rules, RNG and revision.
    int battles=0,actions=0;
    for(int partySize: {1,2})for(int foe=0;foe<3;++foe)for(unsigned seed=1;seed<=20;++seed){
        std::vector<PlayerConfig> party;for(int i=0;i<partySize;++i)party.push_back({i%2?Hero::Alchemist:Hero::Sentinel,{}, {Relic::BronzeBell,Relic::CopperCoil,Relic::NightLantern},{}});
        Battle battle(party,static_cast<adventure::Enemy>(foe),seed);
        int limit=0;
        while(battle.view(0).status==Status::Fighting&&limit++<250){auto before=battle.saveState();auto restored=Battle::restoreState(before);expect(restored.saveState()==before,"exact core restore");++roundtrips;
            auto v=battle.view(0);int player=int(*v.activePlayer);auto own=battle.view(player);auto rev=own.revision;
            expect(battle.playCard(999,0,Target::Self,rev)==Error::UnknownPlayer,"invalid player");expect(battle.saveState()==before,"rejected identity changes state");
            expect(battle.endTurn(player,rev+1)==Error::StaleTurn,"stale revision");expect(battle.saveState()==before,"stale command changes state");
            int best=-1;double bestScore=-1e20;
            for(int i=0;i<int(own.ownHand.size());++i){Battle next=battle;auto info=cardInfo(own.ownHand[i]);if(next.playCard(player,i,info.target,rev)!=Error::None)continue;double rank=score(own,next.view(player),player);if(rank>bestScore){best=i;bestScore=rank;}}
            if(best>=0){auto target=cardInfo(own.ownHand[best]).target;expect(battle.playCard(player,best,target,rev)==Error::None,"valid play");expect(restored.playCard(player,best,target,rev)==Error::None,"restored play");}
            else {expect(battle.endTurn(player,rev)==Error::None,"valid end");expect(restored.endTurn(player,rev)==Error::None,"restored end");}
            expect(battle.saveState()==restored.saveState(),"replay after save differs");++actions;
        }
        expect(limit<250,"core did not terminate");++battles;
    }
    bool threw=false;try{auto invalid=Battle::restoreState("BATTLE_A_1 bad");(void)invalid;}catch(const std::invalid_argument&){threw=true;}expect(threw,"corrupt core accepted");
    // These use the same Session controller as the native and Cocos renderers.
    Session ui;ui.game.start(0);ui.game.route(0);ui.refresh();int attack=-1,defense=-1;
    for(int i=0;i<int(ui.game.s.hand.size());++i){if(database()[ui.game.s.hand[i].id].targeted)attack=i;else defense=i;}
    expect(attack>=0,"attack fixture");auto p=View::basePose(attack,int(ui.game.s.hand.size()));
    ui.pointerMove(int(p.x),int(p.y));expect(ui.hovered==attack,"hover hit");expect(ui.view.poses.back().index==attack&&ui.view.poses.back().scale>1,"hover not on top");
    auto before=ui.game.encode();auto noticeBefore=ui.game.s.notice;int energy=ui.game.s.energy;auto revision=ui.game.s.revision;int handSize=int(ui.game.s.hand.size());
    ui.pointerDown(int(p.x),int(p.y));ui.pointerMove(100,200);expect(ui.dragged==attack,"drag threshold");expect(!ui.pointerUp(100,200),"invalid drop accepted");
    expect(ui.game.s.energy==energy&&ui.game.s.revision==revision&&int(ui.game.s.hand.size())==handSize,"invalid drop consumes card");
    ui.game.s.notice=noticeBefore;expect(ui.game.encode()==before,"invalid drop changes hidden state");
    ui.pointerDown(int(p.x),int(p.y));ui.pointerMove(830,470);expect(ui.pointerUp(830,470),"target drag failed");expect(ui.game.s.revision==revision+1,"drag revision missing");
    ui.game.start(0);ui.game.route(0);ui.refresh();defense=-1;for(int i=0;i<int(ui.game.s.hand.size());++i)if(!database()[ui.game.s.hand[i].id].targeted)defense=i;expect(defense>=0,"defense fixture");p=View::basePose(defense,int(ui.game.s.hand.size()));ui.pointerDown(int(p.x),int(p.y));ui.pointerMove(650,330);expect(ui.pointerUp(650,330),"self drag failed");expect(ui.game.s.block>4,"self drag no shield");
    ui.game.start(0);ui.game.route(0);ui.refresh();p=View::basePose(0,int(ui.game.s.hand.size()));ui.pointerDown(int(p.x),int(p.y));ui.pointerMove(830,470);expect(ui.game.endTurn(),"turn fixture");revision=ui.game.s.revision;expect(!ui.pointerUp(830,470)&&ui.game.s.revision==revision,"stale drag executed");
    ui.game.start(0);ui.game.route(0);ui.refresh();ui.pointerDown(int(p.x),int(p.y));ui.pointerMove(830,470);energy=ui.game.s.energy;revision=ui.game.s.revision;ui.cancel();expect(ui.dragged==-1&&ui.game.s.energy==energy&&ui.game.s.revision==revision,"cancel spends state");
    ui.overlay=3;ui.refresh();before=ui.game.encode();expect(!ui.action(int(Command::EndTurn))&&ui.game.encode()==before,"modal leaked command");
    // Whole campaign, both characters and both forks, with round-trip on every step.
    int wins=0,losses=0,steps=0;
    for(int role=0;role<2;++role)for(unsigned seed=1;seed<=30;++seed){Game game;game.start(role,seed);int limit=0;
        while(game.s.phase!=Phase::Victory&&game.s.phase!=Phase::Defeat&&limit++<500){Game copy;expect(copy.decode(game.encode()),"campaign save rejected");expect(copy.encode()==game.encode(),"campaign restore not exact");++roundtrips;
            if(game.s.phase==Phase::Map){auto routes=game.routes();expect(game.route(routes[seed%routes.size()]),"route rejected");}
            else if(game.s.phase==Phase::Camp)expect(game.dispatch(Command::CampHeal),"camp rejected");
            else if(game.s.phase==Phase::Shop){if(game.s.gold>=40)expect(game.dispatch(Command::Buy,0),"purchase rejected");expect(game.dispatch(Command::Leave),"leave rejected");}
            else if(game.s.phase==Phase::Event)expect(game.dispatch(Command::EventChoice,int(seed%2)),"event rejected");
            else if(game.s.phase==Phase::Reward){int choice=0;for(int i=0;i<int(game.s.rewards.size());++i)if(game.s.rewards[i].id==int(role?adventure::Card::Venom:adventure::Card::ShieldBash))choice=i;expect(game.dispatch(Command::Reward,choice),"reward rejected");}
            else {int best=-1,target=0;double rank=-1e20;
                for(int i=0;i<int(game.s.hand.size());++i)for(int foe=0;foe<int(game.s.enemies.size());++foe){Game next=game;if(!next.play(i,foe))continue;double n=0;for(int j=0;j<int(game.s.enemies.size());++j){n+=(game.s.enemies[j].hp-next.s.enemies[j].hp)*2+(next.s.enemies[j].poison-game.s.enemies[j].poison)*2.8;if(game.s.enemies[j].hp>0&&next.s.enemies[j].hp==0)n+=8;}int hit=0;for(int j=0;j<int(game.s.enemies.size());++j)hit+=game.intent(j).damage;n+=1.5*(std::min(hit,next.s.block)-std::min(hit,game.s.block))+2*(game.s.playerPoison-next.s.playerPoison);if(next.s.phase!=Phase::Battle)n+=1000;if(n>rank){rank=n;best=i;target=foe;}}
                if(best<0)expect(game.endTurn(),"campaign end");else expect(game.play(best,target),"campaign play");}
            ++steps;
        }expect(limit<500,"campaign did not terminate");if(game.s.phase==Phase::Victory)++wins;else ++losses;
    }
    Game saving;saving.start(1);saving.route(0);expect(saving.save("campaign-test.dat"),"file save");Game loaded;expect(loaded.load("campaign-test.dat"),"file load");expect(saving.encode()==loaded.encode(),"file state differs");before=loaded.encode();expect(!loaded.decode("bad")&&loaded.encode()==before,"corrupt save mutates game");
    std::cout<<"{\"checks\":"<<checks<<",\"core_battles\":"<<battles<<",\"core_commands\":"<<actions<<",\"roundtrips\":"<<roundtrips<<",\"campaigns\":60,\"campaign_wins\":"<<wins<<",\"campaign_losses\":"<<losses<<",\"campaign_steps\":"<<steps<<",\"drag_checks\":true}"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
