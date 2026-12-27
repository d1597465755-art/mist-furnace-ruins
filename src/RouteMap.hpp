#pragma once
#include "Game.hpp"
namespace ember {
enum class RouteStatus {Future,Available,Visited,Skipped,Unknown};
struct RouteMap : World {
    static int chosen(const State& s,int layer){
        return layer>=0 && layer<int(s.path.size()) ? s.path[layer] : -1;
    }
    static RouteStatus status(const State& s,int index){
        const auto& n=nodes().at(index);
        if(n.layer<s.stage)return chosen(s,n.layer)==index?RouteStatus::Visited:RouteStatus::Skipped;
        std::array<bool,23> reachable{};
        for(int i:next(s.path,s.stage))reachable[i]=true;
        for(auto &e:trails())if(reachable[e.from])reachable[e.to]=true;
        if(!reachable[index])return RouteStatus::Skipped;
        return n.layer==s.stage && s.phase==Phase::Map?RouteStatus::Available:RouteStatus::Future;
    }
    static int location(const State& s){return chosen(s,s.stage-1);}
};
}
