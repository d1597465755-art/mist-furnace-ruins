#include "../src/View.hpp"
#include "AdvancedPlay.hpp"
#include "FinalePlay.hpp"
#include <iostream>
#include <stdexcept>
using namespace ember;
int checks=0;
void need(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
bool contains(const View& v,const std::string& text){for(auto& m:v.marks)if(m.text.find(text)!=std::string::npos)return true;return false;}
int main(){try{
    for(int role:{0,1}){
        using C=adventure::Card;using M=CardMotion;
        for(C card:{C::Strike,C::Brace,C::TacticalPlan}){
            Session ui;ui.game.start(role);ui.game.s.deck.assign(8,{int(card),0});ui.game.battle(0);ui.refresh();
            auto old=ui.game.s.enemies[1];
            need(ui.action(int(Command::SelectCard),0),"basic selection");
            if(card==C::Strike){
                need(ui.takeImpacts().empty(),"premature swing");
                need(ui.action(int(Command::Target),1),"attack target");
                need(old.hp>ui.game.s.enemies[1].hp && old.poison==ui.game.s.enemies[1].poison,"attack mechanics");
            }
            auto hits=ui.takeImpacts();
            auto motion=card==C::Strike?(role?M::Flask:M::Greatsword):
                         card==C::Brace?(role?M::Bubble:M::Bulwark):(role?M::Brew:M::Forge);
            need(hits.size()==1 && hits[0].motion==motion && hits[0].caster==0 &&
                 hits[0].target==(card==C::Strike?1:-1),"wrong class animation");
        }
    }
    for(bool poison:{false,true})for(bool bossFirst:{false,true}){
        Session ending;
        finishcheck::victory(ending,poison,bossFirst);
        auto result=ending.game.encode();
        need(ending.takeFinale(),"final victory missing");
        ending.refresh();ending.tick(20000);
        need(!ending.takeFinale() && ending.game.encode()==result && ending.history.size()==1,"cinematic replay or duplicate history");
    }
    for(auto ex:fxcheck::examples){
        Session ui;int slot=fxcheck::prepare(ui,ex);
        auto plain=ui.game;
        need(plain.play(slot,1),"authoritative play");
        need(ui.action(int(Command::SelectCard),slot) && ui.takeImpacts().empty(),"premature effect");
        need(ui.action(int(Command::Target),1),"advanced target");
        auto hits=ui.takeImpacts();
        need(hits.size()==1 && hits[0].motion==ex.motion && hits[0].target==1,"advanced animation identity");
        need(plain.encode()==ui.game.encode(),"presentation changed battle outcome");
        if(ex.motion==CardMotion::Shatter)need(hits[0].strength==6,"shield charge");
        if(ex.motion==CardMotion::Detonate)need(hits[0].poisonSpent==5,"consume poison");
        if(ex.motion==CardMotion::Dual)need(hits[0].poisonSpent==0 && hits[0].damage==5,"retain poison");
    }
    for(auto id:{adventure::Card::Catalyst,adventure::Card::Detonate,adventure::Card::DualTincture}){
        Session ui;ui.game.start(1);ui.game.s.deck.assign(8,{int(id),0});ui.game.battle(0);ui.refresh();
        ui.action(int(Command::SelectCard),0);ui.action(int(Command::Target),1);
        need(ui.takeImpacts().empty(),"zero stacks must not show a false hit");
    }
    Session s;s.refresh();need(s.view.buttons.size()==5,"main menu complexity");need(contains(s.view,"冒险记录")&&contains(s.view,"设置")&&contains(s.view,"局域网合作"),"center menu entries");for(auto& m:s.view.marks)need(!(m.shape==Shape::Image&&m.text=="characters.png"),"menu has a character");
    auto menuState=s.game.encode();need(s.click(640,475)&&s.view.room.screen==lan::Screen::Setup&&s.click(541,635)&&s.takeLanRequest()&&s.action(lan::Back)&&s.game.encode()==menuState,"LAN menu dispatch or single-player state");
    need(s.pointerMove(640,400),"button hover did not refresh");need(!s.pointerMove(641,401),"button hover redraws on every mouse pixel");need(s.pointerMove(350,100),"button hover did not clear");
    need(s.action(120)&&contains(s.view,"还没有完成的对决"),"empty history");s.action(105);s.settingsPath="presentation-settings.dat";s.action(123);s.action(121);s.action(122);need(s.quickAnimations&&!s.enlargeCards,"settings toggles");Session restored;restored.settingsPath=s.settingsPath;restored.loadLocal();need(restored.quickAnimations&&!restored.enlargeCards,"settings persistence");s.action(121);s.action(122);s.action(105);
    need(s.action(110)&&s.choosingRole,"choose page");s.action(111);need(s.game.s.phase==Phase::Map,"start map");s.action(int(Command::Route),0);need(s.animating(),"deal not started");auto initial=s.game.encode();need(!s.action(int(Command::EndTurn))&&s.game.encode()==initial,"input during initial deal");s.tick(600);need(!s.animating()&&s.game.s.enemies.size()==2,"initial group");
    auto expected=s.game;expected.endTurn();s.action(int(Command::EndTurn));need(s.game.s.turn==1,"enemy committed early");initial=s.game.encode();need(!s.action(int(Command::EndTurn))&&!s.action(100)&&s.game.encode()==initial,"double input during enemy phase");s.tick(320);need(s.game.s.hp==46&&contains(s.view,"生命 −8"),"group damage feedback");s.tick(60000);need(!s.animating()&&s.game.encode()==expected.encode(),"large timer delta changes result");need(!s.tick(1000),"idle redraw");
    need(s.view.marks.front().shape==Shape::Image&&s.view.marks.front().box.w==1280&&s.view.marks.front().box.h==450,"battle background not fullscreen");need(!contains(s.view,"旅人天赋")&&!contains(s.view,s.game.passive()),"permanent passive text");
    auto b=View::heroBox();s.pointerMove(b.x+50,b.y+50);s.tick(300);need(!contains(s.view,"· 天赋"),"tooltip too early");s.tick(130);need(contains(s.view,"· 天赋")&&contains(s.view,s.game.passive()),"hero tooltip missing");s.pointerMove(830,475);s.tick(450);need(contains(s.view,"传闻：")&&contains(s.view,"特性："),"enemy lore missing");need(!contains(s.view,"先击败"),"lore contains strategy advice");s.pointerMove(500,100);need(!contains(s.view,"传闻："),"tooltip remains after leaving");
    s.game.start(0);s.game.route(0);s.refresh();int attack=-1;for(int i=0;i<int(s.game.s.hand.size());++i)if(database()[s.game.s.hand[i].id].targeted){attack=i;break;}need(attack>=0,"drag fixture");auto pose=View::basePose(attack,int(s.game.s.hand.size()));int hp0=s.game.s.enemies[0].hp,hp1=s.game.s.enemies[1].hp;s.pointerDown(int(pose.x),int(pose.y));s.pointerMove(1070,490);need(s.pointerUp(1070,490),"second enemy drag");need(s.game.s.enemies[0].hp==hp0&&s.game.s.enemies[1].hp<hp1,"drag damaged wrong enemy");
    auto impacts=s.takeImpacts(); // Includes a previous enemy phase in this session.
    need(!impacts.empty() && impacts.back().target==1 && impacts.back().damage==hp1-s.game.s.enemies[1].hp,"drag impact must use the actual target and damage");
    need(s.takeImpacts().empty(),"impact delivered twice");
    auto guarded=cardImpact(0,12,9,0,12,3,0);
    auto broken=cardImpact(0,12,3,0,9,0,0);
    auto pierce=cardImpact(0,12,9,0,0,9,0);
    need(guarded.kind==ImpactKind::Guard && guarded.damage==0 && guarded.shield==6,"blocked hit");
    need(broken.kind==ImpactKind::Break && broken.damage==3 && broken.shield==3,"shield break");
    need(pierce.kind==ImpactKind::Heavy && pierce.defeated && !pierce.shield,"piercing finisher");
    Session clicks;clicks.game.start(0);clicks.game.s.deck.assign(8,{5,0});clicks.game.battle(0,false);
    clicks.action(int(Command::SelectCard),0);need(clicks.takeImpacts().empty(),"selecting card triggered impact");
    need(!clicks.action(int(Command::Target),33) && clicks.takeImpacts().empty(),"invalid hit feedback");
    need(clicks.action(int(Command::Target),0),"click attack failed");
    auto clickHits=clicks.takeImpacts();
    need(clickHits.size()==1 && clickHits[0].kind==ImpactKind::Heavy && clickHits[0].target==0,"click heavy feedback");
    s.history.clear();s.historyPath="presentation-history.dat";s.game.start(0);s.game.s.deck.assign(8,{5,0});s.game.battle(0,false);s.refresh();int limit=0;while(s.game.s.phase==Phase::Battle&&limit++<30){int card=-1;for(int i=0;i<int(s.game.s.hand.size());++i)if(database()[s.game.s.hand[i].id].cost<=s.game.s.energy){card=i;break;}if(card>=0){s.action(int(Command::SelectCard),card);s.action(int(Command::Target),0);}else{s.action(int(Command::EndTurn));s.tick(2000);}}
    need(s.game.s.phase==Phase::Reward&&s.history.size()==1,"victory history not recorded");s.tick(10000);need(s.history.size()==1,"history duplicated");restored.historyPath=s.historyPath;restored.loadLocal();need(restored.history==s.history,"history persistence");
    for(auto &node:World::nodes()){s.game.start(0);s.game.s.stage=node.layer;s.game.s.path={node.id};s.game.s.phase=Phase::Event;s.refresh();need(contains(s.view,View::sceneName(node.id)),"floor caption");need(s.view.marks.front().text==(*node.background?node.background:"scenes.png"),"scene asset");}
    std::cout<<"{\"presentation_checks\":"<<checks<<",\"center_menu\":true,\"full_background\":true,\"delayed_actor_tooltips\":true,\"second_target_drag\":true,\"history_settings_persistence\":true,\"group_animation\":true}"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
