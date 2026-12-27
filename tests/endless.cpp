#include "FinalePlay.hpp"
#include "Bot.hpp"
#include "../src/lan/Wire.hpp"
#include <iostream>
using namespace ember;
using namespace ember::lan;
static int checks=0;
void need(bool c,const char* why){++checks;if(!c)throw std::runtime_error(why);}
void solo(){
    Session ui;ui.recordPath="endless-test.dat";
    auto& g=ui.game;
    finishcheck::victory(ui,false,false);
    need(ui.takeFinale() && ui.view.discovery && g.s.drop>=0 && g.s.owned()==1,"final drop");
    need(g.s.kills==2 && g.valid(),"victory persistence");
    auto saved=g.encode();Game loaded;need(loaded.decode(saved)&&loaded.encode()==saved,"victory reload");
    auto old=g.s;
    need(ui.action(140)&&ui.action(int(Command::Endless)),"continue");
    need(g.s.phase==Phase::Map && g.s.cleared()==10 && g.s.path.empty() && g.routes()==std::vector<int>{0},"map reset");
    need(g.s.hp==g.s.maxHp && g.s.deck==old.deck && g.s.gold==old.gold && g.s.relics==old.relics && !g.s.block && !g.s.playerPoison && g.s.hand.empty(),"carry");
    need(!g.dispatch(Command::Endless),"duplicate continue");
    g.s.maxHp+=10;g.s.hp=g.s.maxHp;g.s.power=2;g.s.guard=3;
    g.s.deck.assign(110,{0,0});
    need(g.route(0) && g.s.enemies[0].maxHp==23 && g.intent(0).damage==5,"scaled entrance");
    need(g.valid() && loaded.decode(g.encode()) && loaded.encode()==g.encode(),"endless in-battle reload");
    need(loaded.play(0,1) && g.play(0,1) && loaded.encode()==g.encode(),"post-reload play");
    need(g.s.enemies[1].hp<=15,"power");
    auto boss=Game::expeditionBattle(22,{g.playerConfig()},15);
    need(boss->view(0).enemies[0].unit.hp==81 && boss->view(0).enemyIntent->value==12,"boss hp attack");
    boss->endTurn(0,0);
    need(boss->view(0).enemyIntent->value==13,"boss guard");
    boss->endTurn(0,1);need(boss->view(0).enemyIntent->value==20,"boss slam");
    g.start(0);g.s.deck.assign(8,{1,0});g.s.guard=4;g.route(0);
    need(g.s.block==0 && g.s.owned()==0 && g.play(0) && g.s.block==10,"no initial relic and guard bonus");
    Session rec;rec.recordPath=ui.recordPath;rec.loadLocal();
    need(rec.view.records.best(0)==10 && rec.view.records.rows[0].size()==1,"score reload and dedup");
    for(int i=1;i<=15;++i){State a;a.cycle=i;a.runId=i;rec.view.records.update(a,1,rec.recordPath);}
    rec.loadLocal();need(!rec.view.records.failed && rec.view.records.rows[1].size()==10 && rec.view.records.best(1)==150 && rec.view.records.best(0)==10,"separate top ten");
    g.start(0);g.s.path={0,2};g.s.stage=2;need(g.route(6),"shop");ui.refresh();
    need(ui.action(142)&&ui.action(143,1)&&ui.action(144,1)&&g.s.gold==20&&g.s.deck.size()==7,"remove + payment");
    need(!g.dispatch(Command::Remove,0),"insufficient gold");
    g.s.gold=40;g.s.deck.resize(1);need(!g.dispatch(Command::Remove,0),"no empty deck");
}
void drops(){
    for(int role=0;role<2;++role){
        Game g;g.start(role,21);g.s.boss=true;
        for(int i=1;i<=9;++i){
            g.rollDrop();need(g.s.owned()==i && adventure::availableRelic(g.s.drop,role),"unique role drop");
        }
        int hp=g.s.maxHp,gold=g.s.gold;
        for(int j=0;j<100;++j)g.rollDrop();
        need(g.s.maxHp>hp && g.s.gold>gold && g.s.power>0 && g.s.guard>0 && g.s.owned()==9,"growth conversion");
        g.s.boss=false;g.s.drop=-1;g.s.deck.assign(8,{role?6:1,0});g.route(0);
        need(g.s.hand.size()==6 && g.s.events.size()>=2,"start relics");
        need(g.play(0,0) && !g.s.events.empty(),"class effects");
        if(role)need(g.s.enemies[0].poison==6,"coil");
        else need(g.s.block==6+6+g.s.guard+2,"guard relics");
        need(g.valid(),"relic save");
    }
    for(int node:{0,3,10,22}){
        Game g;g.start(1,32);g.s.path={node};g.s.stage=World::nodes()[node].layer+1;g.s.boss=node==22;
        int drops=0;
        for(int i=0;i<10000;++i){g.rollDrop();drops+=g.s.drop>=0;}
        int expected=node==0?2000:node==3?5000:node==10?8000:10000;
        need(std::abs(drops-expected)<200,"probabilities");
    }
}
void bonuses(){
    using R=adventure::Relic;using C=adventure::Card;
    auto check=[](int role,C card,std::vector<R> relics,int damage,int block){
        Game g;g.start(role);g.s.deck.assign(8,{int(card),0});
        for(auto r:relics){g.s.relics[int(r)]=true;g.s.acquired.push_back(int(r));}
        g.route(0);need(g.play(0,0),"bonus card");
        need(g.s.block==block && g.s.enemies[0].hp==18-damage && g.s.events.size()==relics.size(),"card relic amount or feedback");
    };
    check(0,C::ShieldBash,{R::Flint,R::Anvil},9,0);
    check(1,C::Distill,{R::Still},5,0);
    check(1,C::ToxicWard,{R::Vial,R::CopperCoil},0,7);
    Game g;g.start(0);g.s.hp=18;g.s.deck.assign(8,{int(C::Strike),0});
    for(auto r:{R::Dew,R::Purse}){g.s.relics[int(r)]=true;g.s.acquired.push_back(int(r));}
    g.route(0);
    for(int i=0;i<3;++i)need(g.play(0,0),"first hound");
    g.endTurn();
    for(int i=0;i<3;++i)need(g.play(0,1),"second hound");
    need(g.s.phase==Phase::Reward && g.s.hp==17 && g.s.gold==95 && g.s.events.size()==2 && g.valid(),"victory bonuses");
    Game old;need(old.decode("CAMPAIGN_A_4 1 0 54 0 0 0 60 123 0 -1 1 0 1 2 0 1 0 0 0 \"\" \"\"") && old.s.acquired==std::vector<int>({0,2}),"legacy campaign");
    Session ui;ui.game.start(0);ui.game.s.path={0};ui.game.s.stage=1;ui.refresh();
    ui.game.start(1);ui.game.s.path={0,2};ui.game.s.stage=2;ui.refresh();
    need(ui.view.recordMs>0,"record feedback");ui.tick(2100);need(ui.view.recordMs==0,"record dismissal");
    ui.game.s.hp=1;ui.game.battle(0);ui.game.endTurn();ui.refresh();
    need(ui.game.s.phase==Phase::Defeat && ui.view.records.rows[0].front().result=="裂岭兽","defeat source");
}
void pair(){
    Party p(43);p.connect(true);
    auto act=[&](int seat,Op op,int value=0){need(p.apply(seat,{p.view(seat).ticket,op,value}).empty(),"party action");};
    act(0,Op::Ready,1);act(1,Op::Ready,1);
    const int path[]={0,2,5,9,10,13,15,17,20,22};
    for(int n=0;n<400;++n){
        auto v=p.view(0);
        if(v.self.phase==Phase::Victory){
            auto b=p.view(1);need(v.self.drop>=0&&b.self.drop>=0,"both drops");
            act(1,Op::Endless);need(p.view(0).self.phase==Phase::Victory,"wait for host");
            act(0,Op::Endless);
            for(int i=0;i<2;++i){
                auto a=wire::snapshot(wire::encode(p.view(i))).self;
                need(a.cycle==1 && a.hp==a.maxHp && a.stage==0 && a.acquired==(i?b:v).self.acquired,"duo carry");
            }
            act(0,Op::Route,0);
            need(p.view(0).self.enemies[0].maxHp==23 && p.view(1).self.intents[0].damage==5,"duo scaling");
            return;
        }
        if(v.self.phase==Phase::Map && !v.waiting){act(0,Op::Route,path[v.self.stage]);continue;}
        int seat=v.active>=0?v.active:v.waiting?1:0;
        auto own=p.view(seat);
        if(own.self.phase==Phase::Shop){
            if(own.self.deck.size()>=8 && own.self.gold>=40)act(seat,Op::Remove,0);
            act(seat,Op::Leave);
        }else need(p.apply(seat,bot::choose(own)).empty(),"pair route");
    }
    need(false,"duo failed to finish");
}
int main(){try{solo();drops();bonuses();pair();std::cout<<checks<<" endless checks passed\n";}
catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
