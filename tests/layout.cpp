#include "../src/View.hpp"
#include <iostream>
#include <stdexcept>
using namespace ember;
int checks=0,cases=0;
void need(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
struct Bounds{float left,top,right,bottom;};
bool overlaps(Bounds a,Bounds b){return a.left<b.right&&b.left<a.right&&a.top<b.bottom&&b.top<a.bottom;}
void inspect(const View& v){std::vector<Bounds> actors,cards;std::vector<int> opacity;std::vector<Mark> backgrounds;
    for(const auto& m:v.marks){auto b=m.box;if(m.shape==Shape::Image&&m.text=="characters.png")actors.push_back({float(b.x),float(b.y),float(b.x+b.w),float(b.y+b.h)});
        if(m.shape==Shape::Image&&m.text=="scenes.png")backgrounds.push_back(m);
        // Conservative bounds include the renderer's full transparent card cache, not just the visible card.
        if(m.shape==Shape::Push){float angle=b.h/1000.f*3.14159265f/180,scale=b.w/1000.f;float hx=scale*(112*std::abs(std::cos(angle))+136*std::abs(std::sin(angle))),hy=scale*(136*std::abs(std::cos(angle))+112*std::abs(std::sin(angle)));cards.push_back({b.x-hx,b.y-hy,b.x+hx,b.y+hy});opacity.push_back(m.opacity);}}
    for(size_t i=0;i<cards.size();++i)for(auto actor:actors)need(!overlaps(cards[i],actor)||opacity[i]<=160,"opaque card covers an actor");
    need(backgrounds.size()==2,"background must cover both distance and foreground");auto a=backgrounds[0],b=backgrounds[1];need(a.box.x==0&&a.box.y==0&&a.box.w==1280&&a.box.y+a.box.h==b.box.y&&b.box.w==1280&&b.box.y+b.box.h==800,"background destination has gap");need(!a.cover&&!b.cover&&a.crop[1]+a.crop[3]==b.crop[1],"ground crop has a seam/gap");
    for(auto actor:actors){need(actor.bottom>450&&actor.bottom<520,"feet outside walkable ground band");}++cases;
}
int main(){try{
    Session ui;
    for(int role=0;role<2;++role)for(int floor=0;floor<10;++floor)for(int group=1;group<=3;++group){ui.game.start(role);if(group==1)ui.game.battle(floor==9?22:1,false);else if(group==2)ui.game.battle(floor==9?22:0);else ui.game.battle(11);ui.game.s.stage=floor;ui.cancel();ui.refresh();inspect(ui.view);int n=int(ui.game.s.hand.size());
        for(int i=0;i<n;++i){ui.hovered=i;ui.refresh();inspect(ui.view);ui.hovered=-1;ui.game.s.selected=i;ui.refresh();inspect(ui.view);}ui.game.s.selected=-1;
        for(int step=0;step<=20;++step){ui.view.drawProgress=step/20.f;ui.view.compose(ui.game);inspect(ui.view);}ui.view.drawProgress=1;
        for(int x=50;x<1280;x+=200){for(int y=100;y<800;y+=160){ui.dragged=0;ui.hovered=-1;ui.pointerX=x;ui.pointerY=y;ui.refresh();inspect(ui.view);}}ui.cancel();
    }
    for(int role=0;role<2;++role){ui.game.start(role);ui.game.s.deck.assign(8,{int(adventure::Card::TacticalPlan),0});ui.game.battle(0);for(int i=0;i<3;++i)need(ui.game.play(0),"overdraw fixture");need(ui.game.s.hand.size()==8,"expanded hand size");ui.cancel();inspect(ui.view);for(int i=0;i<8;++i){ui.hovered=i;ui.refresh();inspect(ui.view);}ui.cancel();}
    std::cout<<"{\"layout_checks\":"<<checks<<",\"rendered_cases\":"<<cases<<",\"floors\":6,\"hero_types\":2,\"formations\":3,\"idle_hover_selected_deal_clear\":true,\"drag_transparency\":true,\"continuous_ground\":true,\"eight_card_hand_clear\":true}"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
