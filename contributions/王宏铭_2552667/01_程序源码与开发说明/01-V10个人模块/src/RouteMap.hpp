#pragma once
#include "Game.hpp"
namespace ember {
struct RouteNode {int layer,id,x,y;};
enum class RouteStatus {Future,Available,Visited,Skipped,Unknown};
struct RouteMap {
    static const std::array<RouteNode,8>& nodes(){
        static const std::array<RouteNode,8> value{{{0,0,195,410},{1,4,370,295},{1,1,370,525},
            {2,5,570,280},{2,6,570,520},{3,2,785,405},{4,4,955,295},{5,3,1090,490}}};return value;
    }
    static int chosen(const State& s,int layer){
        if(layer<0||layer>=int(s.path.size()))return -1;
        for(int i=0;i<int(nodes().size());++i)if(nodes()[i].layer==layer&&nodes()[i].id==s.path[layer])return i;
        return -1;
    }
    static RouteStatus status(const State& s,int index){
        const auto& n=nodes().at(index);
        if(n.layer<s.stage){int selected=chosen(s,n.layer);return selected<0?RouteStatus::Unknown:selected==index?RouteStatus::Visited:RouteStatus::Skipped;}
        if(n.layer==s.stage&&s.phase==Phase::Map)return RouteStatus::Available;
        return RouteStatus::Future;
    }
    static std::vector<std::array<int,2>> edges(){
        std::vector<std::array<int,2>> out;
        // Both branches at each fork lead to every option in the following layer,
        // exactly as Game::routes permits; there are no decorative dead ends.
        for(int a=0;a<int(nodes().size());++a)for(int b=0;b<int(nodes().size());++b)
            if(nodes()[b].layer==nodes()[a].layer+1)out.push_back({{a,b}});
        return out;
    }
    static int location(const State& s){return chosen(s,s.stage-1);}
};
}
