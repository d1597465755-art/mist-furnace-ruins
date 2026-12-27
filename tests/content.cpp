#include "../src/View.hpp"
#include <iostream>
#include <set>
#include <stdexcept>
using namespace adventure;
int checks=0;
void need(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
bool logged(const Battle& b,const std::string& message){for(auto& s:b.view(0).log)if(s.find(message)!=std::string::npos)return true;return false;}
Error play(Battle& b,Card card,size_t target=0){auto v=b.view(0);auto found=std::find(v.ownHand.begin(),v.ownHand.end(),card);need(found!=v.ownHand.end(),"fixture card not drawn");return b.playCard(0,size_t(found-v.ownHand.begin()),cardInfo(card).target,v.revision,target);}
void round(Battle& b){need(b.endTurn(0,b.view(0).revision)==Error::None,"end turn failed");}
void newCards(){
    using C=Card;
    auto battle=[](std::vector<C> deck){
        return Battle({{Hero::Sentinel,deck,{},{}}},std::vector<EnemyConfig>{{Enemy::RidgeHound,60,1}},3);
    };
    Battle feint({{Hero::Sentinel,{C::Feint},{},{}}},Enemy::MossWarden,1);
    round(feint);round(feint);play(feint,C::Feint);
    need(feint.view(0).enemyUnit.hp==42 && feint.view(0).enemyUnit.block==0,"feint must respect remaining shield");
    auto sh=battle({C::Brace,C::Shatter});play(sh,C::Brace);play(sh,C::Shatter);
    need(sh.view(0).enemyUnit.hp==44 && sh.view(0).players[0].unit.block==0,"shatter six");
    auto zero=battle({C::Shatter});play(zero,C::Shatter);need(zero.view(0).enemyUnit.hp==56,"shatter zero");
    auto guard=battle({C::Steadfast});play(guard,C::Steadfast);guard=Battle::restoreState(guard.saveState());
    round(guard);need(guard.view(0).players[0].unit.block==11,"keep remaining shield");
    round(guard);need(guard.view(0).players[0].unit.block==5,"one-time shield expired");
    auto poison=battle({C::SporeBurst,C::Detonate});play(poison,C::SporeBurst);play(poison,C::Detonate);
    need(poison.view(0).enemyUnit.hp==48 && poison.view(0).enemyUnit.poison==3,"consume six");
    auto dual=battle({C::Venom,C::DualTincture});play(dual,C::Venom);play(dual,C::DualTincture);
    need(dual.view(0).enemyUnit.hp==55 && dual.view(0).enemyUnit.poison==5,"keep poison");
    auto slash=battle({C::Brace,C::TurnSlash});play(slash,C::Brace);play(slash,C::TurnSlash);
    need(slash.view(0).enemyUnit.hp==55 && slash.view(0).ownHand.size()==1,"guarded draw");
    auto sample=battle({C::Venom,C::Sample});play(sample,C::Venom);play(sample,C::Sample);
    need(sample.view(0).enemyUnit.hp==56 && sample.view(0).ownHand.size()==1,"sample draw");
    auto hold=battle({C::Reserve,C::Strike,C::Strike,C::Strike,C::Strike,C::Strike,C::Strike,C::Strike});
    for(int i=0;i<2;++i){
        auto h=hold.view(0).ownHand;auto pos=std::find(h.begin(),h.end(),C::Reserve);
        if(pos==h.end()){round(hold);continue;}
        int ix=int(pos-h.begin()); auto start=hold.saveState();
        need(hold.playCard(0,ix,Target::Self,hold.view(0).revision,0,ix)==Error::WrongTarget && hold.saveState()==start,"reserve self");
        need(hold.playCard(0,ix,Target::Self,hold.view(0).revision,0,ix==0?1:0)==Error::None,"reserve select");
        hold=Battle::restoreState(hold.saveState());round(hold);
        need(hold.view(0).ownHand.size()==6 && hold.view(0).ownHand.front()==C::Strike,"retained + normal draw");break;
    }
    ember::Session ui;ui.game.start(0);ui.game.s.deck.assign(8,{int(C::Scout),0});
    ui.game.s.deck[0]={int(C::Strike),0};ui.game.s.deck[1]={int(C::Brace),0};
    ui.game.route(0);ui.refresh();auto top=ui.game.s.scoutTop;need(top.size()==3,"scout preview");
    int ix=0;while(ui.game.s.hand.at(ix).id!=int(C::Scout))++ix;
    need(ui.action(int(ember::Command::SelectCard),ix)&&ui.game.s.energy==3,"scout opens without cost");
    need(ui.click(640,340) && ui.game.s.hand.back()==top[1] && ui.game.s.energy==2,"take middle card");
    need(ui.game.s.scoutTop==std::vector<ember::Card>{top[0],top[2]},"top order");
    for(int role:{0,1})for(int floor=1;floor<=10;++floor){
        auto normal=ember::offersFor(role,floor,ember::Quality::Normal);
        auto elite=ember::offersFor(role,floor,ember::Quality::Elite);
        auto boss=ember::offersFor(role,floor,ember::Quality::Boss);
        need(boss.size()==size_t(floor==5?2:0),"boss gate");
        need(elite.size()==size_t(floor<3?0:floor<6?2:3),"elite gate");
        need((std::find(normal.begin(),normal.end(),int(C::Scout))!=normal.end())==(floor>=6),"scout gate");
        for(auto id:normal)need(ember::quality(id)==ember::Quality::Normal,"tier leak");
    }
}
int main(){try{
    newCards();
    need(cardCount==26&&ember::database().size()==cardCount,"card database incomplete");std::set<Card> all,shared;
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
    for(auto path:{"../tests/fixtures/v8-map.dat","../tests/fixtures/v8-battle.dat","../tests/fixtures/v3-save.dat"}){ember::Game old;need(old.load(path)&&old.valid(),"legacy campaign incompatible");auto pathBefore=old.s.path;ember::Game restored;need(restored.decode(old.encode())&&restored.s.path==pathBefore,"legacy path not preserved");}
    for(int role=0;role<2;++role){ember::Game game;game.start(role);game.s.stage=2;game.s.path={0,2};need(game.route(6)&&game.s.stock.size()==3,"new shop");int purchased=game.s.stock[1].id;need(ember::quality(purchased)==ember::Quality::Normal&&game.dispatch(ember::Command::Buy,1)&&game.s.deck.back().id==purchased,"new card purchase");need(game.dispatch(ember::Command::Leave)&&game.route(9),"next encounter");bool drawn=false;for(int turn=0;turn<3&&game.s.phase==ember::Phase::Battle;++turn){for(auto card:game.s.hand)if(card.id==purchased)drawn=true;if(drawn)break;game.endTurn();}need(drawn,"purchased card not drawn in later battle");
        game.start(role);game.s.phase=ember::Phase::Reward;game.s.rewards={{int(role?Card::Catalyst:Card::ArmorPiercer),0}};need(game.dispatch(ember::Command::Reward,0)&&game.s.deck.back().id==(int(role?Card::Catalyst:Card::ArmorPiercer)),"new reward not in deck");need(game.save("new-cards.dat"),"new save");ember::Game restored;need(restored.load("new-cards.dat")&&restored.encode()==game.encode(),"new ID save restore");
    }
    // Exercise older IDs in all three campaign piles and in a live battle's three piles.
    std::ostringstream legacyCore;
    legacyCore << "BATTLE_A_3 0 0 0 1 0 36 36 0 0 0 0 1 "
               << "1 49 49 0 0 3 0 1 6 3 6 7 17 1 7 0 0 " << std::mt19937(17);
    std::ostringstream legacyCampaign;
    legacyCampaign << "CAMPAIGN_A_3 2 1 49 0 0 0 60 7651 0 -1 0 0 0 "
                   << "5 6 6 7 17 7 1 6 1 17 0 " << std::quoted("") << ' ' << std::quoted(legacyCore.str());
    ember::Game migrated;
    need(migrated.decode(legacyCampaign.str()),"pre-merge mid-battle save rejected");
    const std::vector<ember::Card> hand={{int(Card::Strike),0},{int(Card::Brace),0},{int(Card::TacticalPlan),0}};
    need(migrated.s.hand==hand && migrated.s.deck.size()==5 && migrated.s.deck[0]==migrated.s.deck[1] &&
        migrated.s.rewards.front()==hand[0] && migrated.s.stock.front()==hand[2],"old card order, copies, rewards or stock changed");
    need(migrated.s.hand[0].name()=="攻击" && migrated.s.hand[1].name()=="防御" && migrated.s.hand[2].name()=="休整","shared card names after loading an old save");
    const auto canonical=migrated.encode();
    ember::Game again;need(again.decode(canonical)&&again.encode()==canonical,"canonical save not stable");
    need(migrated.play(2) && migrated.s.hand.size()==4,"migrated draw pile and discard cannot be used");
    ember::Game formats;formats.start(0);formats.s.deck.push_back({int(Card::ToxicLance),0});auto obsolete=formats.encode();obsolete.replace(0,std::string("CAMPAIGN_A_3").size(),"CAMPAIGN_A_2");ember::Game invalid;need(!invalid.decode(obsolete),"legacy format accepts newer card identities");
    ember::Session settings;settings.refresh();settings.action(123);need(settings.view.buttons.size()==5,"settings clutter");for(auto& m:settings.view.marks)need(m.text.find("试听")==std::string::npos,"audition label remains");for(auto& b:settings.view.buttons)need(b.command!=126&&b.command!=127,"audition hitbox remains");
    settings.action(105);settings.game.start(0);for(int i=0;i<35;++i)settings.game.s.deck.push_back({i%int(cardCount),0});settings.action(102);need(settings.action(129)&&settings.deckPage==1,"deck pagination");need(settings.action(128)&&settings.deckPage==0,"deck previous page");
    // All new cards have an in-bounds art crop and share the same rules in UI/core.
    for(int id=int(Card::Holdfast);id<int(cardCount);++id){ember::Session ui;ui.game.start(id<int(Card::ToxicWard)?0:1);ui.game.s.deck.assign(8,{id,0});ui.game.battle(1,false);ui.refresh();auto saved=ui.game.encode();ember::Game restored;need(restored.decode(saved)&&restored.encode()==saved,"new battle ID roundtrip");for(auto& m:ui.view.marks)if(m.shape==ember::Shape::Image&&m.text=="card-art.png")need(m.crop[0]>=0&&m.crop[1]>=0&&m.crop[0]+m.crop[2]<=10000&&m.crop[1]+m.crop[3]<=10000,"new art outside atlas");need(ui.action(int(ember::Command::SelectCard),0),"new UI card rejected");if(ember::database()[id].targeted)need(ui.action(int(ember::Command::Target),0),"new UI target rejected");if(ember::choiceCard(id))need(ui.action(int(ember::Command::Choose),1),"card choice");need(ui.game.s.revision==1,"new UI card not committed");}
    std::cout<<"{\"content_checks\":"<<checks<<",\"card_types\":26,\"role_pool_size\":16,\"starter_cards\":8,\"shared_card_types\":6,\"poison_talent\":true,\"draw_and_shuffle\":true,\"new_card_campaign_persistence\":true,\"legacy_save_import\":true,\"settings_no_audition\":true}"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
