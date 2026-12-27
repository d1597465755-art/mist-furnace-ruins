#pragma once
#include "../src/View.hpp"
namespace fxcheck {
using C=adventure::Card;
using M=ember::CardMotion;
struct Fixture { C card; int role; M motion; };
inline constexpr Fixture examples[]={
    {C::Sweep,0,M::Sweep},{C::SporeBurst,1,M::Spores},
    {C::Shatter,0,M::Shatter},{C::Detonate,1,M::Detonate},
    {C::ArmorPiercer,0,M::Pierce},{C::DualTincture,1,M::Dual},
    {C::ToxicLance,1,M::Lance},{C::Catalyst,1,M::Catalyst},
    {C::ShieldBash,0,M::Bash},{C::Riposte,0,M::Riposte},
    {C::ShieldEdge,0,M::Edge},{C::TurnSlash,0,M::Turn},
    {C::Feint,0,M::FeintBlade},{C::Feint,1,M::FeintDart},
    {C::Venom,1,M::Mist},{C::Distill,1,M::Distill},
    {C::ToxicWard,1,M::Ward},{C::Sample,1,M::Sample}
};
inline int prepare(ember::Session& s,Fixture ex){
    auto& g=s.game;g.start(ex.role);
    bool poison=ex.card==C::DualTincture || ex.card==C::Detonate || ex.card==C::Sample ||
                ex.card==C::Distill || ex.card==C::Catalyst;
    bool block=ex.card==C::Shatter || ex.card==C::TurnSlash;
    C setup=poison?C::Venom:C::Brace;
    g.s.deck.assign(4,{int(ex.card),0});
    g.s.deck.insert(g.s.deck.end(),4,{int(setup),0});
    g.battle(0);
    auto slot=[&](C c){
        int i=0;while(g.s.hand.at(i).id!=int(c))++i;return i;
    };
    if((poison || block) && !g.play(slot(setup),poison?1:-1))throw std::runtime_error("effect setup");
    s.cancel();s.takeImpacts();s.refresh();return slot(ex.card);
}
}
