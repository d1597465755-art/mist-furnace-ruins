#pragma once
#include "../src/View.hpp"
namespace finishcheck {
// Reach victory using actual card plays. Exercise both kill orders and both
// direct and turn-start damage, without patching enemy stats or the result.
inline void victory(ember::Session& ui,bool poison,bool bossFirst){
    using namespace ember;
    Game& g=ui.game;g.start(poison?1:0);g.s.stage=9;
    g.s.path={0,1,3,8,10,13,15,18,20};
    g.s.deck.assign(8,{int(poison?adventure::Card::Venom:adventure::Card::Riposte),0});
    if(!g.route(22))throw std::runtime_error("final route fixture");
    ui.cancel();
    for(int i=0;i<100 && g.s.phase==Phase::Battle;++i){
        ui.takeImpacts();
        int target=bossFirst?0:1;
        if(g.s.enemies[target].hp<=0)target=1-target;
        if(g.s.hand.empty() || (poison && !g.s.energy)){
            if(!ui.action(int(Command::EndTurn)))throw std::runtime_error("final end turn");
            ui.tick(3000);
        }else if(!ui.action(int(Command::SelectCard),0) || !ui.action(int(Command::Target),target))
            throw std::runtime_error("final attack");
        if(g.s.phase==Phase::Battle && ui.takeFinale())throw std::runtime_error("premature boss film");
    }
    if(g.s.phase!=Phase::Victory)throw std::runtime_error("final encounter not won");
}
}
