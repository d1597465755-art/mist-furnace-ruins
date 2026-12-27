#include "../src/View.hpp"
#include <iostream>
#include <set>
#include <stdexcept>
using namespace ember;
int checks=0;
void need(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
int main(){try{
    const auto& nodes=RouteMap::nodes();auto edges=RouteMap::trails();need(nodes.size()==23&&edges.size()==39,"route topology");
    for(auto &e:edges)need(nodes[e.to].layer==nodes[e.from].layer+1,"backwards edge");
    int scenarios=0;
    std::vector<std::vector<int>> work{{}};
    std::set<int> seen;
    while(!work.empty()){
        auto path=work.back();work.pop_back();
        int stage=int(path.size());
        if(stage==10){need(path[4]==10&&path[9]==22,"boss bypass");continue;}
        Session ui;ui.game.start(0);ui.game.s.stage=stage;ui.game.s.path=path;ui.refresh();
        if(path==std::vector<int>{0,1})need(ui.game.routes()==std::vector<int>{3,4} &&
          RouteMap::status(ui.game.s,5)==RouteStatus::Skipped,"wrong hunting trail");
        if(stage==6 && path.back()==13)need(ui.game.routes()==std::vector<int>{15,16},"missing bridge crossing");
        if(stage==7 && path.back()==15)need(ui.game.routes()==std::vector<int>{17,18},"missing elite detour");
        std::set<int> available;int visited=0;
        for(int i=0;i<int(nodes.size());++i){auto state=RouteMap::status(ui.game.s,i);
            if(state==RouteStatus::Available)available.insert(nodes[i].id);
            if(nodes[i].layer<stage){bool chosen=path[nodes[i].layer]==nodes[i].id;need((state==RouteStatus::Visited)==chosen,"wrong branch marked visited");visited+=chosen;}
            else need(state!=RouteStatus::Visited,"future marked visited");
            for(int j=0;j<i;++j){auto a=View::routeHit(nodes[i]),b=View::routeHit(nodes[j]);need(a.x>=b.x+b.w||b.x>=a.x+a.w||a.y>=b.y+b.h||b.y>=a.y+a.h,"overlapping room hitboxes");}
        }
        auto options=ui.game.routes();need(available==std::set<int>(options.begin(),options.end()),"map disagrees with game options");need(visited==stage,"history incomplete");
        auto before=ui.game.encode();for(int i=0;i<int(nodes.size());++i)if(RouteMap::status(ui.game.s,i)!=RouteStatus::Available){need(!ui.click(nodes[i].x,nodes[i].y)&&before==ui.game.encode(),"locked room changes state");}
        need(!options.empty(),"dead end");
        for(auto option:options){seen.insert(option);auto next=path;next.push_back(option);work.push_back(next);Session room;room.game=ui.game;room.refresh();int index=-1;for(int i=0;i<int(nodes.size());++i)if(nodes[i].layer==stage&&nodes[i].id==option)index=i;
            need(index>=0&&room.click(nodes[index].x,nodes[index].y),"room click rejected");need(room.game.s.path.size()==size_t(stage+1)&&room.game.s.path.back()==option,"choice not recorded");
            auto saved=room.game.encode();Game restored;need(restored.decode(saved)&&restored.s.path==room.game.s.path,"chosen path save restore");
            if(option==8||option==16||option==20){need(room.game.s.phase==Phase::Camp,"camp phase");need(room.action(int(Command::CampHeal))&&room.game.s.stage==stage+1,"camp advance");}
            else if(option==6||option==7||option==17){need(room.game.s.phase==Phase::Shop,"shop phase");need(room.action(int(Command::Leave))&&room.game.s.stage==stage+1,"shop advance");}
            else if(option==2||option==5||option==13||option==21){need(room.game.s.phase==Phase::Event,"event phase");need(room.action(int(Command::EventChoice),1)&&room.game.s.stage==stage+1,"event advance");}
            else need(room.game.s.phase==Phase::Battle&&room.animating(),"battle entry");
        }
        ++scenarios;
    }
    need(seen.size()==23,"unreachable node");
    Session hover;hover.game.start(0);hover.game.s.stage=1;hover.game.s.path={0};hover.refresh();need(hover.pointerMove(nodes[1].x,nodes[1].y),"route hover no refresh");
    bool detail=false;for(auto& m:hover.view.marks)if(m.text.find("点击前往")!=std::string::npos)detail=true;need(detail,"route hover detail");
    need(!hover.pointerMove(nodes[1].x+1,nodes[1].y),"route hover repeated redraw");
    std::cout<<"{\"route_checks\":"<<checks<<",\"progress_scenarios\":"<<scenarios<<",\"rooms\":23,\"connections\":39,\"branch_clicks\":true,\"save_path_roundtrip\":true,\"skipped_branches\":true}"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
