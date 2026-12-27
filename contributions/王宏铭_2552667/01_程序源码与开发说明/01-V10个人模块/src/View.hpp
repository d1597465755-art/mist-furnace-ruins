#pragma once
#include "Game.hpp"
#include "Theme.hpp"
#include "Sound.hpp"
#include "RouteMap.hpp"
#include <cmath>
#include <ctime>

namespace ember {
constexpr int WIDTH=1280,HEIGHT=800;
struct Box {int x,y,w,h;bool contains(int px,int py)const{return px>=x&&py>=y&&px<x+w&&py<y+h;}};
enum class Shape{Rect,Ellipse,Line,Poly,Text,Image,Push,Pop};
struct Mark {Shape shape;Box box;uint32_t color;std::string text;int size=16;std::vector<std::array<int,2>> points;std::array<int,4> crop{{0,0,10000,10000}};bool cover=true;int opacity=255;};
struct Button {Box box;int command,value;bool enabled;};
constexpr uint32_t BG=0x10252A,PANEL=0x182F32,INK=0xECE9D8,MUTED=0xA8B7AC,GOLD=0xD8B777,LINE=0x38504E,TEAL=0x74A796,RED=0xD88D79,PAPER=0xE4E1CC;
struct View {
    std::vector<Mark> marks;
    std::vector<Button> buttons;
    struct Pose{int index;float x,y,angle,scale;};
    std::vector<Pose> poses;
    int hovered=-1,dragged=-1,pointerX=0,pointerY=0,sceneIndex=0,unitTooltip=-2,deckPage=0;
    bool enlargeCards=true,quickAnimations=false;std::vector<std::string> history;
    // Tight alpha bounds measured from the atlas; the anchor is the visible feet, not cell bottom.
    static std::array<int,4> actorCrop(int sprite){static const int bounds[6][4]={{21,47,479,442},{14,37,470,453},{20,86,478,377},{11,18,482,453},{27,13,455,461},{84,64,336,390}};auto b=bounds[std::clamp(sprite,0,5)];return {{(sprite%2)*5000+b[0]*10000/1024,(sprite/2)*3333+b[1]*10000/1536,b[2]*10000/1024,b[3]*10000/1536}};}
    static Box groundedBox(int x,int feet,int height,int sprite){auto c=actorCrop(sprite);float aspect=(c[2]*1024.f)/(c[3]*1536.f);int width=int(height*aspect+.5f);return {x-width/2,feet-height,width,height};}
    static Box heroBox(int role=0){return groundedBox(260,506,208,role);}
    static Box foeBox(int index,int count,int kind=0){int x=count==1?1010:count==2?830+index*240:690+index*205;int sprite=kind==0?2:kind==1?3:4;int height=kind==0?155:kind==1?186:204;if(count>=3)height=int(height*.94f);return groundedBox(x,494,height,sprite);}
    static Pose heldPose(int x,int y){return {-1,float(std::clamp(x,100,1180)),float(std::clamp(y,128,672)),0,1};}
    void actorSprite(Box box,int sprite){image(box,"characters.png",actorCrop(sprite));}
    void contactShadow(Box box){int width=int(box.w*.70f);ellipse(box.x+(box.w-width)/2,box.y+box.h-5,width,9,0x35403A);}
    static Box unitHitBox(Box b){return {b.x,b.y-84,b.w,b.h+84};}
    bool choosingRole=false,locked=false,hideHand=false;float drawProgress=1,enemyOffset=0,heroOffset=0;
    std::string actionTitle,actionDetail;bool inCard=false;int themeIndex=-1;bool soundEnabled=true,audioAvailable=true;int soundVolume=60;
    const Theme& theme()const{return themeFor(themeIndex<0?sceneIndex:themeIndex);}
    static int sceneFor(const State& s){return std::clamp(s.stage-(s.phase==Phase::Reward?1:0),0,5);}
    static const char* sceneName(int i){static const char* names[]={"雾林入口","落灯林径","旅人集市","月下残厅","暮色石桥","赤心熔炉"};return names[std::clamp(i,0,5)];}
    void image(Box box,const std::string& asset,std::array<int,4> crop={{0,0,10000,10000}},bool cover=true){Mark m{Shape::Image,box,0,asset};m.crop=crop;m.cover=cover;marks.push_back(m);}
    void push(float x,float y,float angle=0,float scale=1,int opacity=255){Mark m{Shape::Push,{int(x),int(y),int(scale*1000),int(angle*1000)},0,{}};m.opacity=opacity;marks.push_back(m);}
    void pop(){marks.push_back({Shape::Pop,{},0,{}});}
    static Pose basePose(int index,int count){float d=float(index)-(count-1)*.5f;float gap=count<=5?125.f:std::min(108.f,840.f/std::max(1,count-1));return {index,640+d*gap,692+std::min(25.f,d*d*4),d*std::min(5.f,28.f/std::max(1,count-1)),.94f};}
    static bool inside(const Pose& p,float x,float y){float a=-p.angle*3.14159265f/180;float dx=x-p.x,dy=y-p.y;float xx=(std::cos(a)*dx-std::sin(a)*dy)/p.scale,yy=(std::sin(a)*dx+std::cos(a)*dy)/p.scale;return std::abs(xx)<=87&&std::abs(yy)<=113;}
    int handHit(int x,int y)const{for(auto it=poses.rbegin();it!=poses.rend();++it)if(inside(*it,float(x),float(y)))return it->index;for(auto it=poses.rbegin();it!=poses.rend();++it)if(inside(basePose(it->index,int(poses.size())),float(x),float(y)))return it->index;return -1;}
    void sprite(Box box,int index){image(box,"characters.png",{{(index%2)*5000,(index/2)*3333,5000,3333}});}

    void rawRect(int x,int y,int w,int h,uint32_t col){marks.push_back({Shape::Rect,{x,y,w,h},col,{}});}
    void ellipse(int x,int y,int w,int h,uint32_t col){marks.push_back({Shape::Ellipse,{x,y,w,h},col,{}});}
    void line(int x,int y,int x2,int y2,uint32_t col){marks.push_back({Shape::Line,{x,y,x2-x,y2-y},col==LINE?theme().edge:col,{}});}
    void poly(std::vector<std::array<int,2>> points,uint32_t col){Mark m{Shape::Poly,{},col,{}};m.points=std::move(points);marks.push_back(std::move(m));}
    void bevel(Box b,uint32_t col,int cut){int c=std::max(1,std::min({cut,b.w/3,b.h/3}));poly({{b.x+c,b.y},{b.x+b.w-c,b.y},{b.x+b.w,b.y+c},{b.x+b.w,b.y+b.h-c},{b.x+b.w-c,b.y+b.h},{b.x+c,b.y+b.h},{b.x,b.y+b.h-c},{b.x,b.y+c}},col);}
    void leaf(int x,int y,int direction,uint32_t col){poly({{x,y+7},{x+direction*4,y},{x+direction*13,y-2},{x+direction*12,y+6},{x+direction*5,y+11}},col);line(x,y+7,x+direction*11,y+1,blend(col,theme().frame,28));}
    void panel(Box b,bool button=false,bool primary=false,bool enabled=true){const auto& t=theme();bool slim=b.h<40;int cut=slim?4:8;uint32_t face=button?(enabled?(primary?t.accent:t.button):blend(t.button,t.paper,40)):t.paper;
        bevel({b.x+2,b.y+3,b.w,b.h},blend(t.frame,0x1F2923,30),cut);bevel(b,t.frame,cut);bevel({b.x+2,b.y+2,b.w-4,b.h-4},t.edge,cut-1);bevel({b.x+5,b.y+5,b.w-10,b.h-10},face,std::max(2,cut-3));
        line(b.x+cut,b.y+4,b.x+b.w-cut,b.y+4,blend(t.edge,t.bright,35));line(b.x+cut,b.y+b.h-4,b.x+b.w-cut,b.y+b.h-4,blend(t.frame,t.edge,25));
        uint32_t texture=blend(face,button?t.frame:t.fiber,button?18:28);
        if(t.material==0||t.material==1||t.material==4){for(int row=0;row<3;++row){int y=b.y+10+row*(std::max(1,b.h-20)/3);line(b.x+9,y,b.x+std::max(12,b.w/3),y+1,texture);line(b.x+b.w*2/3,y+2,b.x+b.w-10,y,texture);}}
        if(t.material==2){for(int x=b.x+12;x<b.x+b.w-10;x+=18){line(x,b.y+6,x+4,b.y+9,texture);line(x,b.y+b.h-9,x+4,b.y+b.h-6,texture);}}
        if(t.material==3){for(int x=b.x+19;x<b.x+b.w-12;x+=56){line(x,b.y+6,x+7,b.y+6,texture);line(x+7,b.y+6,x+9,b.y+9,texture);}}
        if(t.material==5){line(b.x+12,b.y+7,b.x+b.w-12,b.y+7,blend(t.accent,face,30));}
        if(!slim){for(int x:{b.x+7,b.x+b.w-8}){ellipse(x-2,b.y+7,4,4,t.frame);ellipse(x-1,b.y+7,2,2,t.bright);ellipse(x-2,b.y+b.h-11,4,4,t.frame);}}
        if(!button&&b.w>250&&b.h>100){if(t.material<=1||t.material==4){leaf(b.x+10,b.y+18,1,t.button);leaf(b.x+b.w-10,b.y+b.h-18,-1,t.button);}else{int x=b.x+b.w-19,y=b.y+18;poly({{x,y-6},{x+5,y},{x,y+6},{x-5,y}},t.accent);}}
    }
    void rect(int x,int y,int w,int h,uint32_t col){if(!inCard&&(col==BG||col==PANEL)){panel({x,y,w,h});return;}rawRect(x,y,w,h,col);}
    uint32_t ink(uint32_t col)const{if(inCard)return col;if(col==INK||col==BG)return theme().ink;if(col==MUTED)return theme().muted;if(col==GOLD)return blend(theme().frame,theme().button,24);if(col==TEAL)return 0x4D7466;return col;}
    void text(int x,int y,int w,int h,const std::string& t,int size=16,uint32_t col=INK){marks.push_back({Shape::Text,{x,y,w,h},ink(col),t,size});}
    void glyph(int command,int x,int y,int size,uint32_t col){int z=std::max(10,size),cx=x+z/2,cy=y+z/2;
        if(command==102){poly({{x,y+2},{cx,y+4},{x+z,y+2},{x+z,y+z-1},{cx,y+z+1},{x,y+z-1}},col);line(cx,y+4,cx,y+z,theme().button);}
        else if(command==123||command==121||command==122){for(int i=0;i<4;++i){float a=i*3.14159f/2;int px=cx+int(std::cos(a)*z*.42f),py=cy+int(std::sin(a)*z*.42f);ellipse(px-2,py-2,5,5,col);}ellipse(x+2,y+2,z-3,z-3,col);ellipse(cx-2,cy-2,5,5,theme().button);}
        else if(command==103||command==120){bevel({x+1,y,z-2,z+2},col,2);for(int i=0;i<3;++i)line(x+4,y+4+i*4,x+z-3,y+4+i*4,theme().button);}
        else if(command==int(Command::EndTurn)||command==101||command==111){line(x,y+z/2,x+z-4,y+z/2,col);poly({{x+z-6,y},{x+z,y+z/2},{x+z-6,y+z}},col);}
        else if(command==110){line(x,y+z,x+z-2,y+2,col);poly({{x+z-7,y+1},{x+z,y},{x+z-1,y+7}},col);line(x,y+z-5,x+5,y+z,col);}
        else {poly({{cx,y},{x+z,cy},{cx,y+z},{x,cy}},col);ellipse(cx-2,cy-2,4,4,theme().button);}
    }
    void button(Box r,const std::string& label,int cmd,int value=0,bool enabled=true,bool primary=false){bool highlighted=primary||(enabled&&!locked&&dragged<0&&r.contains(pointerX,pointerY));panel(r,true,highlighted,enabled);uint32_t col=enabled?(highlighted?theme().ink:theme().bright):blend(theme().bright,theme().button,38);glyph(cmd,r.x+11,r.y+r.h/2-7,14,col);text(r.x+34,r.y+9,r.w-42,r.h-12,label,16,col);buttons.push_back({r,cmd,value,enabled});}
    void button(Box r,const std::string& label,Command cmd,int value=0,bool enabled=true,bool primary=false){button(r,label,int(cmd),value,enabled,primary);}
    void bar(int x,int y,int w,int hp,int maxHp,uint32_t color=GOLD){const auto& t=theme();bevel({x-1,y-1,w+2,13},t.frame,4);bevel({x,y,w,11},blend(t.frame,t.paper,36),3);int fill=int((w-2)*std::clamp(double(hp)/std::max(1,maxHp),0.0,1.0));if(fill>0){uint32_t body=color==RED?0xAC5147:0x6E9673;bevel({x+1,y+1,fill,9},body,2);rawRect(x+3,y+2,std::max(0,fill-4),2,blend(body,0xF7D5A0,36));}}
    void hero(int x,int y,int role,int scale=1){sprite({x-75*scale+int(heroOffset),y-147*scale,150*scale,150*scale},role);}
    void enemy(int x,int y,int kind,float scale=1){sprite({x-int(125*scale)+int(enemyOffset),y-int(245*scale),int(250*scale),int(250*scale)},kind==0?2:kind==1?3:4);}
    void forest(int x,int y,int w,int h){image({x,y,w,h},"scenes.png",{{(sceneIndex%2)*5000,(sceneIndex/2)*3333,5000,3333}});}
    void battleBackground(){
        // Keep the full wide composition. Stretch only the foreground ground plane downward.
        static const int horizon[]={7400,7800,7600,7300,7800,7600};
        int x=(sceneIndex%2)*5000+12,y=(sceneIndex/2)*3333+25,h=3283,split=h*horizon[sceneIndex]/10000;
        image({0,0,1280,450},"scenes.png",{{x,y,4976,split}},false);
        image({0,450,1280,350},"scenes.png",{{x,y+split,4976,h-split}},false);
    }
    static std::string effectText(const Card& c){return database().at(c.id).description;}
    void card(Card c,Box r,int cmd,int value,bool enabled=true,bool selected=false){inCard=true;
        rect(r.x+5,r.y+7,r.w,r.h,0x091317);rect(r.x,r.y,r.w,r.h,selected?GOLD:0x667360);rect(r.x+3,r.y+3,r.w-6,r.h-6,0x232E30);
        rect(r.x+8,r.y+8,r.w-16,r.h-16,PAPER);rect(r.x+10,r.y+41,r.w-20,86,0x3C4C44);
        static const int artwork[]={0,1,2,3,4,5,6,7,8,9,10,11,3,2,4,5,8,11,9,10};int art=artwork[c.id];image({r.x+11,r.y+42,r.w-22,84},"card-art.png",{{(art%3)*3333,(art/3)*2500,3333,2500}});
        text(r.x+43,r.y+12,r.w-50,28,c.name(),16,BG);ellipse(r.x-6,r.y-6,38,38,selected?GOLD:0x355650);text(r.x+7,r.y-4,24,32,std::to_string(database()[c.id].cost),23,INK);
        text(r.x+14,r.y+137,r.w-28,r.h-145,effectText(c),14,enabled?BG:0x80665A);
        if(!enabled)text(r.x+15,r.y+r.h-26,r.w-27,22,"能量不足",12,0x915A42);
        if(cmd>=0){buttons.push_back({r,cmd,value,enabled});}inCard=false;
    }
    void fan(const Game& g){poses.clear();if(hideHand)return;int n=int(g.s.hand.size());std::vector<int> order;for(int i=0;i<n;++i)if(i!=hovered&&i!=dragged&&i!=g.s.selected)order.push_back(i);if(g.s.selected>=0&&g.s.selected<n&&g.s.selected!=dragged&&g.s.selected!=hovered)order.push_back(g.s.selected);if(hovered>=0&&hovered<n&&hovered!=dragged)order.push_back(hovered);
        for(int i:order){auto p=basePose(i,n);if(drawProgress<1){float t=std::clamp(drawProgress*(1+.15f*(n-1))-.15f*i,0.f,1.f);if(t<=0)continue;t=1-(1-t)*(1-t)*(1-t);p.x=90+(p.x-90)*t;p.y=724+(p.y-724)*t;p.angle=-45+(p.angle+45)*t;p.scale=.55f+.45f*t;}if((i==hovered&&enlargeCards)||i==g.s.selected){p.y=658;p.angle=0;p.scale=1.04f;}poses.push_back(p);push(p.x,p.y,p.angle,p.scale);card(g.s.hand[i],{-87,-113,174,226},-1,i,database()[g.s.hand[i].id].cost<=g.s.energy,i==hovered||i==g.s.selected);pop();}
        if(dragged>=0&&dragged<n){auto held=heldPose(pointerX,pointerY);push(held.x,held.y,held.angle,held.scale,pointerY<650?145:235);card(g.s.hand[dragged],{-87,-113,174,226},-1,dragged,database()[g.s.hand[dragged].id].cost<=g.s.energy,true);pop();}
    }

    void centeredButton(int y,const std::string& label,int command,bool primary=false){Box r{470,y,340,54};bool highlighted=primary||r.contains(pointerX,pointerY);panel(r,true,highlighted);uint32_t col=highlighted?theme().ink:theme().bright;int chars=int(label.size()/3),start=r.x+(r.w-chars*22-28)/2;glyph(command,start,r.y+18,18,col);text(start+30,r.y+12,r.w-45,36,label,22,col);buttons.push_back({r,command,0,true});}
    void actorHud(Box b,const std::string& name,int hp,int maximum,int block,int poison,const std::string& action=""){
        int x=b.x+b.w/2-93,y=b.y-75;rect(x-7,y-4,200,72,BG);text(x,y,185,24,name,16);text(x+107,y+2,84,23,std::to_string(hp)+"/"+std::to_string(maximum),14,GOLD);bar(x,y+29,185,hp,maximum,RED);
        std::string status=action;if(block)status+=(status.empty()?"":"  ")+std::string("护盾 ")+std::to_string(block);if(poison)status+=(status.empty()?"":"  ")+std::string("中毒 ")+std::to_string(poison);if(!status.empty())text(x,y+44,190,18,status,12,action.empty()?TEAL:GOLD);
    }
    void tooltip(const Game& g){if(unitTooltip==-2)return;int height=unitTooltip==-1?208:270;int x=std::clamp(pointerX+20,12,866),y=std::clamp(pointerY-height-18,74,HEIGHT-height-48);panel({x,y,400,height});
        if(unitTooltip==-1){text(x+18,y+15,360,30,g.roleName()+" · 天赋",21,GOLD);text(x+18,y+58,360,136,g.passive()+"\n\n遗物效果可在牌组面板查看。",17,INK);}
        else if(unitTooltip<int(g.s.enemies.size())){auto e=g.s.enemies[unitTooltip];text(x+18,y+15,360,30,e.name(),21,GOLD);
            std::string traits=e.kind==0?"特性：成群行动、每轮扑击，背上生着岩屑般的硬毛。":e.kind==1?"特性：以石甲为盾；体内中毒达到5层时会准备驱散。":"特性：炉火驱动的古代构装体，会架盾，并每三轮爆发重击。";
            std::string story=e.kind==0?"传闻：矿道废弃后，它们循着熔炉余温迁入林间，仍守着不再归来的矿工。":e.kind==1?"往事：它曾是修道院的守门石像。钟声消失后，仍在月下缓慢巡逻。":"往事：城里最后一盏灯熄灭后，炉心仍记得工匠留下的点火口令。";
            text(x+18,y+59,362,82,traits,17,INK);line(x+18,y+147,x+380,y+147,LINE);text(x+18,y+164,362,89,story,17,MUTED);
        }
    }
    void overlayView(const Game& g,int overlay){if(!overlay)return;buttons.clear();panel({104,74,1072,654});button({1030,91,118,39},"关闭",105);
        if(overlay==1){
            text(140,98,800,40,"牌组与遗物 · "+std::to_string(g.s.deck.size())+"张",25,GOLD);
            int pages=std::max(1,(int(g.s.deck.size())+14)/15),page=std::clamp(deckPage,0,pages-1);
            text(782,146,130,28,std::to_string(page+1)+" / "+std::to_string(pages)+" 页",16,MUTED);
            button({907,141,112,34},"上一页",128,0,page>0);button({1030,141,112,34},"下一页",129,0,page+1<pages);
            int start=page*15,end=std::min(start+15,int(g.s.deck.size()));
            for(int i=start;i<end;++i){int slot=i-start,x=144+(slot%5)*194,y=185+(slot/5)*104;
                text(x,y,187,26,g.s.deck[i].name(),18);text(x,y+29,181,66,effectText(g.s.deck[i]),13,MUTED);}
            line(144,511,1134,511,LINE);text(145,520,900,27,"已装备遗物 · 效果按下列顺序结算",18,GOLD);
            for(int i=0;i<3;++i){auto relic=static_cast<adventure::Relic>(i);int y=558+i*48;
                text(146,y,150,30,adventure::relicName(relic),18,g.s.relics[i]?GOLD:MUTED);
                text(303,y,815,44,g.s.relics[i]?adventure::relicDescription(relic):"尚未获得",16,MUTED);}
        }
        if(overlay==2){text(140,98,800,40,"战斗日志",25,GOLD);int start=std::max(0,int(g.s.logs.size())-17);for(int i=start;i<int(g.s.logs.size());++i)text(144,162+(i-start)*30,972,30,g.s.logs[i],15,MUTED);}
        if(overlay==3){text(140,98,800,40,"游戏规则",25,GOLD);text(145,154,970,550,"每位旅人有独立的8张初始牌组，每轮3能量、抽5张。\n新增抽牌效果同样遵守牌堆规则：牌库空时洗回弃牌堆，两堆均空则停止。\n攻击/施毒牌需选中存活敌人；防御与过牌可单击或拖入战场。\n错误回合、目标或费用不足时，拒绝操作且不消耗卡牌与能量。\n\n普通伤害先扣护盾；穿透伤害和中毒绕过护盾。\n玩家自己回合开始清盾：铸盾人保留剩余的一半，雾药师清空。\n中毒在各单位自己的行动开始时扣血，再减少1层；雾药师毒伤减半，向下取整。\n敌人行动前清除旧护盾，先结算中毒，再执行当前意图；架盾/驱散回合不攻击。\n施毒、催化或萃取改变敌人状态时，会立即更新其意图；毒死的敌人停止行动。\n\n青铜铃：每场开始获得4护盾；铜线圈：施毒牌结算后，活目标额外中毒1层。\n夜行灯：自己回合结束，已出至少2牌则获得3护盾；随后弃手牌、敌人行动。\n同一时机按已装备遗物的列表顺序结算。详细效果见D牌组面板。\n\n每个角色有10种可获得卡牌。胜利选牌与商店购买会加入后续战斗牌组。\n空格结束回合，数字1—5选牌；D牌组、L日志、H规则，Esc取消或关闭。\nF5保存、F9读取。动画期间暂停游戏命令；历史对决是成绩记录，不是逐步回放。",17,MUTED);}
        if(overlay==4){text(190,250,820,52,"返回主菜单？",30);text(190,332,820,48,"当前进度不会自动保存。可先关闭此面板，按F5保存。",18,MUTED);button({320,445,270,54},"确认返回",106,0,true,true);button({670,445,270,54},"继续对决",105);}
        if(overlay==5){text(140,98,800,40,"历史对决 · 本机记录",25,GOLD);if(history.empty())text(170,282,880,62,"还没有完成的对决，开始一场新的冒险吧。",22,MUTED);else{int start=std::max(0,int(history.size())-15);for(int i=int(history.size())-1;i>=start;--i)text(148,169+(int(history.size())-1-i)*34,980,33,history[i],16,i==int(history.size())-1?GOLD:MUTED);}}
        if(overlay==6){text(140,98,800,40,"设置",25,GOLD);text(280,176,720,40,"战斗表现与声音",23);button({280,236,720,51},quickAnimations?"动画速度：快速（点击切换）":"动画速度：标准（点击切换）",121,0,true,true);button({280,307,720,51},enlargeCards?"手牌悬停放大：开启（点击切换）":"手牌悬停放大：关闭（点击切换）",122);button({280,378,720,51},soundEnabled?"游戏音效：开启（点击切换）":"游戏音效：关闭（点击切换）",124);button({280,449,720,51},"音效音量："+std::to_string(soundVolume)+"%（点击切换）",125);text(280,552,730,74,audioAvailable?"设置会自动保存在本机。":"未能打开声音设备，游戏仍可正常运行。\n可检查系统音频输出后重新启动。",17,MUTED);}

    }
    static Box routeHit(const RouteNode& n){return {n.x-66,n.y-42,132,137};}
    void routeRoad(int x,int y,int xx,int yy,uint32_t color,bool solid){
        // Smooth roads are painted first so medallions always cover their ends.
        const float dx=float(xx-x);int previousX=x,previousY=y;
        for(int i=1;i<=42;++i){float t=i/42.f,u=1-t;
            int px=int(u*u*u*x+3*u*u*t*(x+dx*.45f)+3*u*t*t*(xx-dx*.45f)+t*t*t*xx);
            int py=int(u*u*u*y+3*u*u*t*y+3*u*t*t*yy+t*t*t*yy);
            if(solid){line(previousX,previousY,px,py,color);if(i%2==0)ellipse(px-2,py-2,4,4,color);}
            else if(i%3==0)ellipse(px-2,py-2,4,4,color);
            previousX=px;previousY=py;
        }
    }
    void routeIcon(int id,int x,int y,uint32_t col,uint32_t face){
        if(id==4){ // Small fire and crossed logs.
            poly({{x-16,y+8},{x-10,y-5},{x-5,y-18},{x+3,y-8},{x+9,y-25},{x+15,y-5},{x+17,y+9},{x+7,y+19},{x-5,y+18}},col);
            poly({{x-5,y+13},{x-1,y+2},{x+5,y-5},{x+9,y+9},{x+3,y+16}},face);
            line(x-20,y+23,x+18,y+19,col);line(x-18,y+19,x+20,y+23,col);
        }else if(id==5){
            bevel({x-19,y-9,38,32},col,5);bevel({x-15,y-4,30,21},face,4);
            line(x-10,y-10,x-6,y-20,col);line(x-6,y-20,x+6,y-20,col);line(x+6,y-20,x+10,y-10,col);
            ellipse(x-5,y+1,10,10,col);
        }else if(id==6){
            poly({{x,y-26},{x+23,y},{x,y+26},{x-23,y}},col);
            poly({{x,y-22},{x+19,y},{x,y+22},{x-19,y}},face);
            text(x-8,y-24,24,43,"?",29,col);
        }else if(id==3){
            poly({{x-24,y-12},{x-12,y-3},{x,y-24},{x+12,y-3},{x+24,y-12},{x+18,y+15},{x-18,y+15}},col);
            poly({{x,y-5},{x+6,y+3},{x,y+11},{x-6,y+3}},face);line(x-19,y+21,x+19,y+21,col);
        }else{
            poly({{x-21,y-23},{x-11,y-20},{x+18,y+11},{x+12,y+17},{x-18,y-13}},col);
            poly({{x+21,y-23},{x+11,y-20},{x-18,y+11},{x-12,y+17},{x+18,y-13}},col);
            line(x-24,y+7,x-6,y+24,col);line(x+24,y+7,x+6,y+24,col);
            line(x-22,y+22,x-13,y+13,col);line(x+22,y+22,x+13,y+13,col);
        }
    }
    void routeMap(const Game& g){
        const auto& s=g.s;const auto& nodes=RouteMap::nodes();
        const uint32_t paper=0xEAD4A6,sepia=0x886A48,faint=0xB39B73,green=0x527568,active=0xB97835,dark=0x513C2B;
        panel({378,92,524,67});text(423,107,470,45,"雾炉遗迹 · 路线图",30);
        text(455,170,570,28,"沿着余烬前行 · 选择亮起的下一站",17,dark);
        routeRoad(105,410,nodes[0].x,nodes[0].y,s.stage==0?active:green,true);
        // Unchosen roads behind the route actually travelled.
        auto edges=RouteMap::edges();
        for(int pass=0;pass<2;++pass)for(auto edge:edges){
            auto a=nodes[edge[0]],b=nodes[edge[1]];
            bool visited=b.layer<s.stage&&RouteMap::chosen(s,a.layer)==edge[0]&&RouteMap::chosen(s,b.layer)==edge[1];
            bool next=b.layer==s.stage&&RouteMap::chosen(s,a.layer)==edge[0];
            if((visited||next)!=(pass==1))continue;
            routeRoad(a.x,a.y,b.x,b.y,visited?green:next?active:faint,visited||next);
        }
        ellipse(96,401,18,18,dark);ellipse(100,405,10,10,paper);text(82,434,60,27,"起点",15,sepia);
        for(int i=0;i<int(nodes.size());++i){auto n=nodes[i];auto state=RouteMap::status(s,i);bool enabled=state==RouteStatus::Available;
            bool visited=state==RouteStatus::Visited,skipped=state==RouteStatus::Skipped;
            bool hover=enabled&&routeHit(n).contains(pointerX,pointerY);
            uint32_t rim=enabled?active:visited?green:faint,body=enabled?(hover?0xF5DFAC:0xEDD5A1):paper;
            int radius=n.id==3?40:35;
            if(enabled){ellipse(n.x-radius-9,n.y-radius-9,2*radius+18,2*radius+18,0xC7A772);ellipse(n.x-radius-6,n.y-radius-6,2*radius+12,2*radius+12,paper);}
            ellipse(n.x-radius+2,n.y-radius+4,2*radius,2*radius,0xB29A73);
            ellipse(n.x-radius,n.y-radius,2*radius,2*radius,rim);
            ellipse(n.x-radius+3,n.y-radius+3,2*radius-6,2*radius-6,body);
            routeIcon(n.id,n.x,n.y,enabled?dark:visited?green:sepia,body);
            if(visited){ellipse(n.x+18,n.y-35,20,20,green);line(n.x+22,n.y-25,n.x+27,n.y-20,0xF3E8CC);line(n.x+27,n.y-20,n.x+34,n.y-29,0xF3E8CC);}
            if(skipped){line(n.x-21,n.y+24,n.x+21,n.y-24,faint);}
            // Paper labels keep the roads and background illustration out of the text.
            bevel({n.x-62,n.y+43,124,49},paper,5);
            std::string name=n.id==6?"旅人遗物":Game::routeName(n.id);
            int length=int(name.size()/3),labelX=n.x-length*18/2;
            text(labelX,n.y+44,124,26,name,18,enabled?dark:visited?green:sepia);
            std::string caption=enabled?"点击前往":visited?"已走过":skipped?"未经过":state==RouteStatus::Unknown?"历史未记录":"第 "+std::to_string(n.layer+1)+" 站";
            int chars=int(caption.size()/3);if(!enabled&&!visited&&!skipped&&state!=RouteStatus::Unknown)chars=4;
            text(n.x-std::max(28,chars*7),n.y+71,125,20,caption,13,enabled?active:sepia);
            buttons.push_back({routeHit(n),int(Command::Route),n.id,enabled});
        }
        int location=RouteMap::location(s);int px=location<0?105:nodes[location].x,py=location<0?410:nodes[location].y;
        if(s.stage==0||location>=0){
            poly({{px,py-53},{px-8,py-68},{px+8,py-68}},green);ellipse(px-9,py-83,18,18,green);ellipse(px-4,py-78,8,8,paper);
            text(px-31,py-109,100,23,"当前位置",15,green);
        }
        ellipse(335,656,10,10,green);text(352,647,150,29,"已走路线",16,dark);
        ellipse(518,656,10,10,active);text(535,647,150,29,"可前往",16,dark);
        ellipse(690,656,10,10,faint);text(707,647,180,29,"尚未探索",16,dark);
        const char* help="每站前进一次；两处分支在苔关汇合，最终抵达熔炉心。";
        for(int i=0;i<int(nodes.size());++i)if(RouteMap::status(s,i)==RouteStatus::Available&&routeHit(nodes[i]).contains(pointerX,pointerY)){
            int id=nodes[i].id;help=id==4?"营火 · 歇息恢复22点生命，为下一场战斗做准备。":id==5?"商店 · 每张卡牌40金币；离开后不能返回。":id==6?"事件 · 药匣与金币，旅人可以带走其中一份。":id==3?"首领 · 熔炉心与它的守卫，在旅程的终点等候。":"战斗 · 击败整组敌人，获得金币与选牌奖励。";
        }
        panel({280,686,815,49});text(299,697,778,32,help,17,dark);
    }
    void compose(const Game& g,int overlay=0){marks.clear();buttons.clear();poses.clear();const auto& s=g.s;sceneIndex=sceneFor(s);themeIndex=s.phase==Phase::Menu?4:s.phase==Phase::Map?1:-1;if(s.phase==Phase::Battle)battleBackground();else if(s.phase==Phase::Menu)image({0,0,WIDTH,HEIGHT},"menu-background.png");else if(s.phase==Phase::Map)image({0,0,WIDTH,HEIGHT},"map-background.png");else forest(0,0,WIDTH,HEIGHT);
        if(s.phase==Phase::Menu){
            if(!choosingRole){rect(402,113,476,566,BG);text(518,143,310,34,"EMBER PATH",24,GOLD);text(478,202,390,87,"余烬行者",55);centeredButton(328,"开始对决",110,true);centeredButton(410,"继续冒险",101);centeredButton(492,"历史对决",120);centeredButton(574,"设置",123);text(490,718,410,35,"单机 · 第一章 / 按 H 查看规则",16,INK);}
            else{rect(62,70,1156,666,BG);text(103,98,1020,48,"选择旅人",34);text(104,157,1030,29,"两种战斗方式，选一个出发。",17,MUTED);for(int r=0;r<2;++r){int x=104+r*550;panel({x,217,516,358});if(s.role==r){line(x+18,224,x+498,224,theme().accent);line(x+18,567,x+498,567,theme().accent);}hero(x+126,514,r,2);text(x+280,268,220,37,r?"雾药师":"铸盾人",28);text(x+280,329,220,35,r?"49 生命":"54 生命",19,GOLD);text(x+280,385,220,120,r?"药性耐受\n自身中毒伤害减半。\n施毒与萃取组合。":"余盾守护\n保留一半剩余护盾。\n护盾与反击组合。",17,MUTED);buttons.push_back({{x,217,516,358},int(Command::Role),r,true});}button({104,626,260,53},"确认，进入冒险",111,0,true,true);button({920,626,280,53},"返回",112);}
            if(s.notice.rfind("未找到有效存档",0)==0){text(330,752,820,38,"还没有存档，请先开始冒险。",19,GOLD);}overlayView(g,overlay);return;
        }
        // Compact persistent controls; actor details live on the battlefield.
        rect(16,12,472,49,BG);text(32,24,438,31,"第 "+std::to_string(sceneIndex+1)+" 层 · "+sceneName(sceneIndex)+"    金币 "+std::to_string(s.gold),18,INK);
        button({756,15,98,39},"牌组",102);button({862,15,98,39},"记录",103);button({968,15,98,39},"设置",123);button({1074,15,98,39},"菜单",int(Command::Menu));button({1180,15,84,39},"规则",104);
        if(s.phase==Phase::Battle){
            Box hb=heroBox(s.role);hb.x+=int(heroOffset);contactShadow(hb);actorSprite(hb,s.role);actorHud(hb,g.roleName(),s.hp,s.maxHp,s.block,s.playerPoison);
            for(int i=0;i<int(s.enemies.size());++i){auto e=s.enemies[i];Box b=foeBox(i,int(s.enemies.size()),e.kind);if(e.hp<=0){text(b.x+25,470,b.w,35,"已击败",17,MUTED);continue;}auto a=g.intent(i);b.x+=a.damage?int(enemyOffset):0;contactShadow(b);actorSprite(b,e.kind==0?2:e.kind==1?3:4);
                std::string intent=a.name+" "+std::to_string(a.damage?a.damage:a.shield?a.shield:a.purge);if(a.poison)intent+=" +毒"+std::to_string(a.poison);actorHud(b,e.name(),e.hp,e.maxHp,e.block,e.poison,intent);buttons.push_back({unitHitBox(b),int(Command::Target),i,!locked});
                if(s.selected>=0)text(b.x-5,510,b.w+20,26,"松手释放到此目标",13,GOLD);
            }
            ellipse(23,642,94,94,theme().frame);ellipse(27,646,86,86,theme().edge);ellipse(31,650,78,78,theme().button);ellipse(37,656,66,66,blend(theme().button,0x8CC4BB,16));text(45,669,70,44,std::to_string(s.energy)+"/3",28,theme().bright);poly({{66,639},{73,629},{80,639},{73,645}},theme().accent);
            panel({18,744,132,28});text(30,746,113,25,"牌库 "+std::to_string(s.drawCount),15);panel({1120,744,142,28});text(1132,746,120,25,"弃牌 "+std::to_string(s.discardCount),15);
            button({1080,687,182,48},locked?"结算与抽牌中…":"结束回合 / 空格",Command::EndTurn,0,!locked,true);fan(g);
            if(dragged>=0&&dragged<int(s.hand.size())&&database()[s.hand[dragged].id].targeted){for(int i=0;i<int(s.enemies.size());++i){if(s.enemies[i].hp<=0)continue;auto b=unitHitBox(foeBox(i,int(s.enemies.size()),s.enemies[i].kind));if(b.contains(pointerX,pointerY)){auto origin=basePose(dragged,int(s.hand.size()));line(int(origin.x),int(origin.y)-119,pointerX,pointerY,TEAL);ellipse(pointerX-7,pointerY-7,14,14,TEAL);for(int x:{b.x,b.x+b.w})for(int y:{b.y,b.y+b.h}){int dx=x==b.x?18:-18,dy=y==b.y?18:-18;line(x,y,x+dx,y,theme().accent);line(x,y,x,y+dy,theme().accent);}}}}
            if(!actionTitle.empty()){rect(408,128,468,57,BG);text(432,139,430,40,actionTitle,24,GOLD);rect(350,192,580,54,PANEL);text(369,203,546,40,actionDetail,17,INK);}if(!locked)tooltip(g);
        }else if(s.phase==Phase::Map){routeMap(g);
        }else if(s.phase==Phase::Reward){rect(160,88,960,123,BG);text(201,109,900,45,"将这场胜利，编入牌组。",31);text(204,169,840,32,"挑选一张牌；奖励25金币和一件尚未获得的遗物。",17,MUTED);for(int i=0;i<int(s.rewards.size());++i)card(s.rewards[i],{260+i*275,266,210,270},int(Command::Reward),i);button({890,665,230,48},"跳过，不增加卡牌",Command::Reward,-1);
        }else if(s.phase==Phase::Camp){sprite({472,350,230,230},5);rect(145,120,990,170,BG);text(182,145,920,48,"营火旁，片刻喘息。",32);text(184,214,900,48,"炉火将为下一场战斗恢复22点生命。",19,MUTED);button({470,650,340,55},"休息 · 恢复22生命",Command::CampHeal,0,true,true);
        }else if(s.phase==Phase::Shop){rect(160,88,960,123,BG);text(201,110,900,45,"旅人的旧物铺。",31);text(204,167,840,32,"每张40金币；离开后无法返回。",17,MUTED);for(int i=0;i<int(s.stock.size());++i){card(s.stock[i],{260+i*275,266,210,270},int(Command::Buy),i,s.gold>=40);panel({302+i*275,547,145,40});text(323+i*275,556,113,31,"40 金币",19,GOLD);}button({960,660,230,51},"离开商店",Command::Leave,0,true,true);
        }else if(s.phase==Phase::Event){rect(170,180,940,224,BG);text(210,216,850,53,"旅人留下的赠礼",33);text(210,301,820,61,"一只药匣与一袋金币留在空着的摊位上。你可以带走其中一份。",20,MUTED);button({210,498,390,56},"打开药匣 · 恢复12生命",Command::EventChoice,0,true,true);button({680,498,390,56},"取走35金币",Command::EventChoice,1);
        }else{rect(185,201,910,388,BG);text(308,249,800,67,s.phase==Phase::Victory?"余烬，重燃。":"雾林记住了你。",42,GOLD);text(309,357,700,76,"击败 "+std::to_string(s.wins)+"组敌人 / "+std::to_string(s.totalTurns)+"回合\n"+s.notice,20,MUTED);button({468,494,340,55},"再次出发",110,0,true,true);}
        if(!s.notice.empty()&&!locked){rawRect(0,773,1280,27,theme().paper);line(0,774,1280,774,theme().edge);line(0,799,1280,799,theme().frame);text(155,776,1010,24,s.notice,13,MUTED);}overlayView(g,overlay);
    }
};
class Session {
    std::unique_ptr<Game> before_,pending_;
    Intent acted_;
    bool committed_=false,poisonKill_=false;
    float elapsed_=0;
    int animation_=0; // 0 idle, 1 enemy phase, 2 deal hand
    std::vector<Cue> sounds_;bool drawCuePlayed_=false;
    void cue(Cue event){if(sounds_.size()<32)sounds_.push_back(event);}
    void cardCue(int id){if(id<0||id>=int(database().size()))return;auto effect=database()[id].effects[0].type;cue(effect==EffectType::Draw?Cue::Draw:effect==EffectType::Cleanse?Cue::Cleanse:effect==EffectType::Block?Cue::Block:effect==EffectType::Poison||effect==EffectType::Distill?Cue::Poison:Cue::Slash);}
    std::string outcome_;int hoverCandidate_=-2,unitTooltip_=-2;float hoverElapsed_=0;
    void recordResult(Phase prior){if(prior!=Phase::Battle||game.s.phase==Phase::Battle)return;cue(game.s.phase==Phase::Defeat?Cue::Lose:Cue::Win);std::time_t now=std::time(nullptr);std::tm* time=std::localtime(&now);std::ostringstream line;line<<std::put_time(time,"%m-%d %H:%M")<<"  "<<game.roleName()<<"  "<<(game.s.phase==Phase::Defeat?"战败":"胜利")<<"  第"<<std::max(1,game.s.stage+(game.s.phase==Phase::Defeat?1:0))<<"层  "<<game.s.turn<<"回合";history.push_back(line.str());if(history.size()>100)history.erase(history.begin());if(!historyPath.empty()){std::ofstream out(std::filesystem::u8path(historyPath));for(auto& h:history)out<<std::quoted(h)<<'\n';}}
    void saveSettings(){if(settingsPath.empty())return;std::ofstream out(std::filesystem::u8path(settingsPath));out<<"EMBER_SETTINGS_2 "<<quickAnimations<<' '<<enlargeCards<<' '<<soundEnabled<<' '<<soundVolume;}

    bool utilityHit(int x,int y)const{for(const auto& b:view.buttons)if(b.command!=int(Command::Target)&&b.box.contains(x,y))return true;return false;}
    int utilityHoverAt(int x,int y)const{for(int i=0;i<int(view.buttons.size());++i){const auto& b=view.buttons[i];if(b.enabled&&b.command!=int(Command::Target)&&b.box.contains(x,y))return i;}return -1;}
    bool beginEnemy(){
        if(game.s.phase!=Phase::Battle)return false;
        before_=std::make_unique<Game>(game);pending_=std::make_unique<Game>(game);acted_={};for(int i=0;i<int(game.s.enemies.size());++i){auto a=game.intent(i);acted_.damage+=a.damage;acted_.shield+=a.shield;acted_.purge+=a.purge;}acted_.name="敌方行动";
        if(!pending_->endTurn()){before_.reset();pending_.reset();return false;}
        poisonKill_=std::all_of(pending_->s.enemies.begin(),pending_->s.enemies.end(),[](const Enemy& e){return e.hp<=0;});
        int lost=game.s.hp-pending_->s.hp;
        if(poisonKill_)outcome_="中毒击败敌人，攻击被中断";
        else if(acted_.damage)outcome_=lost>0?"本轮生命 −"+std::to_string(lost)+(game.s.playerPoison?"（含中毒）":""):"护盾挡住了攻击";
        else if(acted_.shield)outcome_="敌人架盾 +"+std::to_string(acted_.shield)+"，本轮不攻击";
        else outcome_="敌人驱散中毒，本轮不攻击";
        animation_=1;elapsed_=0;committed_=false;drawCuePlayed_=false;game.s.selected=-1;cue(Cue::Turn);return true;
    }
public:
    Game game;View view;int overlay=0,deckPage=0;std::string savePath="ember-save.dat";bool choosingRole=false;
    int hovered=-1,pressed=-1,dragged=-1,downX=0,downY=0,pointerX=0,pointerY=0;
    std::string historyPath,settingsPath;std::vector<std::string> history;bool quickAnimations=false,enlargeCards=true,soundEnabled=true,audioAvailable=true;int soundVolume=60;
    std::vector<Cue> takeSounds(){auto out=std::move(sounds_);sounds_.clear();return out;}
    void loadLocal(){history.clear();if(!historyPath.empty()){std::ifstream in(std::filesystem::u8path(historyPath));std::string line;while(history.size()<100&&in>>std::quoted(line)){if(line.size()>1000)break;history.push_back(line);}}
        std::ifstream settings(std::filesystem::u8path(settingsPath));std::string magic;bool quick,enlarge,enabled=true;int volume=60;if(settings>>magic>>quick>>enlarge){bool valid=magic=="EMBER_SETTINGS_1";if(magic=="EMBER_SETTINGS_2")valid=bool(settings>>enabled>>volume)&&volume>=0&&volume<=100;if(valid){quickAnimations=quick;enlargeCards=enlarge;soundEnabled=enabled;soundVolume=volume;}}}
    uint64_t pressRevision=0;
    bool animating()const{return animation_!=0;}
    void refresh(){
        view.deckPage=deckPage;view.hovered=hovered;view.dragged=dragged;view.pointerX=pointerX;view.pointerY=pointerY;view.choosingRole=choosingRole;view.history=history;view.quickAnimations=quickAnimations;view.enlargeCards=enlargeCards;view.unitTooltip=unitTooltip_;view.soundEnabled=soundEnabled;view.soundVolume=soundVolume;view.audioAvailable=audioAvailable;
        view.locked=animating();view.hideHand=false;view.drawProgress=1;view.enemyOffset=view.heroOffset=0;view.actionTitle.clear();view.actionDetail.clear();
        const Game* visible=&game;Game frame;
        if(animation_==1&&before_&&elapsed_<800){
            frame=*before_;frame.s.selected=-1;frame.s.hand.clear();frame.s.energy=0;
            if(committed_){frame.s.hp=game.s.hp;frame.s.block=game.s.block;frame.s.playerPoison=game.s.playerPoison;frame.s.enemies=game.s.enemies;}
            visible=&frame;view.hideHand=true;view.actionTitle=poisonKill_?"中毒结算":"敌方回合";
            view.actionDetail=elapsed_<320?(acted_.damage?"存活敌人依次行动，攻击合计 "+std::to_string(acted_.damage):"正在"+acted_.name):outcome_;
            if(acted_.damage&&!poisonKill_){view.enemyOffset=elapsed_<320?-90.f*std::sin(elapsed_/320.f*3.14159f):0; if(elapsed_>=320&&elapsed_<500)view.heroOffset=std::sin(elapsed_*.12f)*6;}
        }else if(animating()&&game.s.phase==Phase::Battle){view.drawProgress=std::clamp((elapsed_-(animation_==1?800:0))/560.f,0.f,1.f);view.actionTitle="你的回合 · 抽牌";view.actionDetail="3 能量 · 抽取5张手牌";}
        view.compose(*visible,overlay);
    }
    bool tick(float milliseconds){
        if(!animating()){if(hoverCandidate_!=-2&&unitTooltip_!=hoverCandidate_){hoverElapsed_+=milliseconds;if(hoverElapsed_>=420){unitTooltip_=hoverCandidate_;refresh();return true;}}return false;}
        elapsed_+=std::max(0.f,milliseconds)*(quickAnimations?1.65f:1.f);
        if(animation_==1&&!committed_&&elapsed_>=320){Phase prior=game.s.phase;int hpBefore=game.s.hp;
            bool poisonTick=false;for(size_t i=0;i<game.s.enemies.size()&&i<pending_->s.enemies.size();++i)if(pending_->s.enemies[i].hp<game.s.enemies[i].hp)poisonTick=true;
            game=std::move(*pending_);pending_.reset();committed_=true;
            if(poisonTick)cue(Cue::Poison);
            if(game.s.hp<hpBefore)cue(Cue::Hit);
            else if((acted_.damage&&!poisonKill_)||acted_.shield)cue(Cue::Block);
            if(acted_.purge&&!poisonKill_)cue(Cue::Cleanse);
            recordResult(prior);}
        if(animation_==1&&elapsed_>=800&&!drawCuePlayed_&&game.s.phase==Phase::Battle){cue(Cue::Draw);drawCuePlayed_=true;}
        if((animation_==1&&(elapsed_>=1360||(elapsed_>=800&&game.s.phase!=Phase::Battle)))||(animation_==2&&elapsed_>=560)){animation_=0;before_.reset();pending_.reset();}
        refresh();return true;
    }
    void cancel(){pressed=dragged=hovered=-1;hoverCandidate_=unitTooltip_=-2;refresh();}
    void pointerDown(int x,int y){pointerX=downX=x;pointerY=downY=y;pressed=dragged=-1;if(!animating()&&!overlay&&game.s.phase==Phase::Battle&&!utilityHit(x,y)){pressed=view.handHit(x,y);pressRevision=game.s.revision;}refresh();}
    bool pointerMove(int x,int y){int oldHover=hovered,oldDrag=dragged,oldButton=utilityHoverAt(pointerX,pointerY);bool changed=(pointerX!=x||pointerY!=y);pointerX=x;pointerY=y;if(animating())return false;
        if(pressed>=0&&std::abs(x-downX)+std::abs(y-downY)>8)dragged=pressed;
        if(dragged<0&&!overlay&&game.s.phase==Phase::Battle&&!utilityHit(x,y))hovered=view.handHit(x,y);else hovered=-1;
        int unit=-2;if(hovered<0&&dragged<0&&!overlay&&game.s.phase==Phase::Battle){if(View::unitHitBox(View::heroBox(game.s.role)).contains(x,y))unit=-1;for(int i=0;i<int(game.s.enemies.size());++i)if(game.s.enemies[i].hp>0&&View::unitHitBox(View::foeBox(i,int(game.s.enemies.size()),game.s.enemies[i].kind)).contains(x,y))unit=i;}
        bool tooltipDirty=false;if(unit!=hoverCandidate_){hoverCandidate_=unit;unitTooltip_=-2;hoverElapsed_=0;tooltipDirty=true;}
        if(oldDrag<0&&dragged>=0)cue(Cue::Pick);
        bool dirty=oldButton!=utilityHoverAt(x,y)||tooltipDirty||oldHover!=hovered||oldDrag!=dragged||(dragged>=0&&changed)||(unitTooltip_!=-2&&changed);if(dirty)refresh();return dirty;
    }
    bool pointerUp(int x,int y){int source=pressed;bool wasDrag=dragged>=0;pressed=dragged=hovered=-1;pointerX=x;pointerY=y;
        if(animating())return false;
        if(wasDrag){if(overlay||game.s.phase!=Phase::Battle){refresh();return false;}int target=-1;for(auto b:view.buttons)if(b.command==int(Command::Target)&&b.enabled&&b.box.contains(x,y))target=b.value;
            if(game.s.revision!=pressRevision){game.s.notice="战斗已更新，旧拖牌已取消。";refresh();return false;}
            if(source<0||source>=int(game.s.hand.size())){refresh();return false;}bool needs=database()[game.s.hand[source].id].targeted;
            if((needs&&target<0)||(!needs&&!Box{0,62,1280,575}.contains(x,y))){game.s.notice="未放入有效区域，卡牌已退回。";cue(Cue::Return);refresh();return false;}
            int playedId=game.s.hand[source].id;Phase prior=game.s.phase;bool ok=game.playChecked(source,target,pressRevision)==adventure::Error::None;if(ok)cardCue(playedId);else cue(Cue::Return);recordResult(prior);refresh();return ok;}
        if(source>=0)return action(int(Command::SelectCard),source);
        return click(x,y);
    }
    bool action(int command,int value=0){
        if(animating())return false;
        hoverCandidate_=unitTooltip_=-2;
        if(command==124){soundEnabled=!soundEnabled;saveSettings();cue(Cue::Click);refresh();return true;}
        if(command==125){soundVolume=soundVolume==30?60:soundVolume==60?90:30;saveSettings();cue(Cue::Click);refresh();return true;}
        
        if(command==120){overlay=5;cue(Cue::Click);refresh();return true;}if(command==123){overlay=6;cue(Cue::Click);refresh();return true;}
        if(command==121){quickAnimations=!quickAnimations;saveSettings();cue(Cue::Click);refresh();return true;}if(command==122){enlargeCards=!enlargeCards;saveSettings();cue(Cue::Click);refresh();return true;}
        if(command!=100)pressed=dragged=hovered=-1;
        if(command==110){if(game.s.phase!=Phase::Menu)game.dispatch(Command::Menu);choosingRole=true;overlay=0;cue(Cue::Click);refresh();return true;}
        if(command==111){if(!choosingRole)return false;choosingRole=false;bool ok=game.dispatch(Command::Start);cue(Cue::Click);refresh();return ok;}
        if(command==112){choosingRole=false;cue(Cue::Click);refresh();return true;}
        if(command==100){game.s.notice=game.save(savePath)?"存档成功。":"保存失败：请检查目录是否可写。";cue(Cue::Click);refresh();return true;}
        if(command==101){bool ok=game.load(savePath);if(ok){overlay=0;choosingRole=false;}game.s.notice=ok?"存档已恢复，牌序与随机状态保持一致。":"未找到有效存档，当前进度未改变。";cue(ok?Cue::Click:Cue::Return);refresh();return ok;}
        if(command==128||command==129){if(overlay!=1)return false;int pages=std::max(1,(int(game.s.deck.size())+14)/15);deckPage=std::clamp(deckPage+(command==128?-1:1),0,pages-1);cue(Cue::Click);refresh();return true;}
        if(command==102||command==103||command==104){overlay=command-101;deckPage=0;cue(Cue::Click);refresh();return true;}
        if(command==105){overlay=0;cue(Cue::Click);refresh();return true;}
        if(command==106){overlay=0;choosingRole=false;game.dispatch(Command::Menu);cue(Cue::Click);refresh();return true;}
        if(overlay)return false;
        if(command==int(Command::Menu)&&game.s.phase!=Phase::Menu){overlay=4;refresh();return true;}
        if(command==int(Command::EndTurn)){bool ok=beginEnemy();refresh();return ok;}
        int playedId=-1;auto revision=game.s.revision;
        if(command==int(Command::SelectCard)&&value>=0&&value<int(game.s.hand.size())&&!database()[game.s.hand[value].id].targeted)playedId=game.s.hand[value].id;
        if(command==int(Command::Target)&&game.s.selected>=0&&game.s.selected<int(game.s.hand.size()))playedId=game.s.hand[game.s.selected].id;
        Phase prior=game.s.phase;bool ok=game.dispatch(static_cast<Command>(command),value);if(ok&&game.s.revision!=revision&&playedId>=0)cardCue(playedId);else if(ok&&command==int(Command::SelectCard))cue(Cue::Pick);else if(ok)cue(Cue::Click);recordResult(prior);
        if(ok&&prior!=Phase::Battle&&game.s.phase==Phase::Battle){animation_=2;elapsed_=0;cue(Cue::Draw);}
        refresh();return ok;
    }
    bool click(int x,int y){if(animating())return false;auto buttons=view.buttons;for(auto i=buttons.rbegin();i!=buttons.rend();++i)if(i->command!=int(Command::Target)&&i->box.contains(x,y)){if(i->enabled)return action(i->command,i->value);return false;}
        if(!overlay&&game.s.phase==Phase::Battle){int index=view.handHit(x,y);if(index>=0)return action(int(Command::SelectCard),index);}
        for(auto i=buttons.rbegin();i!=buttons.rend();++i){if(i->enabled&&i->box.contains(x,y))return action(i->command,i->value);}return false;
    }
};
}
