// Included inside View. The top bar stays clear of actor health and turn controls.
Records records;
int board=0, removeIndex=-1;
bool discovery=false;
float discoverMs=0, recordMs=0;
struct Flash { int id; std::string detail; float age; };
std::vector<Flash> flashes;
void medallion(int x,int y,int r,int id,bool lit=false){
    const auto color=id==1 || id>=10?0x306455u:id>=7?0x804635u:0x344453u;
    if(lit)ellipse(x-r-3,y-r-3,2*r+6,2*r+6,0xFFF0AD);
    ellipse(x-r,y-r,2*r,2*r,0x3F291E);
    ellipse(x-r+2,y-r+2,2*r-4,2*r-4,lit?0xFFF59A:0xEEC56F);
    ellipse(x-r+4,y-r+4,2*r-8,2*r-8,color);
    const uint32_t gold=0xFFD07A, pearl=0xFFF6D2, copper=0xD8894B, mint=0x96EDCF;
    auto X=[&](int a){return x+int(std::round(r*a*.01));};
    auto Y=[&](int a){return y+int(std::round(r*a*.01));};
    auto gem=[&](int a,int b,int radius,uint32_t c){
        int d=std::max(1,X(radius)-x);
        ellipse(X(a)-d,Y(b)-d,2*d,2*d,c);
    };
    auto icon=[&](uint32_t c,std::initializer_list<std::array<int,2>> pts){
        std::vector<std::array<int,2>> q;
        for(auto p:pts)q.push_back({X(p[0]),Y(p[1])});
        poly(q,c);
    };
    switch(adventure::Relic(id)){
    case adventure::Relic::BronzeBell:
        gem(0,-46,10,gold);gem(0,37,13,copper);gem(0,-12,30,gold);
        icon(gold,{{-30,-12},{30,-12},{36,15},{48,29},{-48,29},{-36,15}});
        icon(copper,{{14,-36},{30,-12},{36,15},{48,29},{22,29}});
        icon(pearl,{{-20,-19},{-10,-28},{-15,10},{-24,13}});
        icon(pearl,{{-47,24},{47,24},{47,32},{-47,32}});break;
    case adventure::Relic::CopperCoil:
        for(int i=0;i<3;++i){int b=-24+24*i;
            icon(i==1?pearl:gold,{{-46,b-3},{32,b-17},{45,b-5},{-32,b+10}});}
        break;
    case adventure::Relic::NightLantern:
        gem(0,-38,15,gold);gem(0,-38,8,color);
        icon(gold,{{-39,-22},{39,-22},{24,37},{-24,37}});
        icon(color,{{-25,-12},{25,-12},{15,25},{-15,25}});
        icon(pearl,{{0,-11},{12,10},{0,23},{-12,10}});break;
    case adventure::Relic::Feather:
        icon(pearl,{{-33,24},{-24,-21},{11,-46},{48,-51},{35,-9},{14,0},{23,3},{-15,28}});
        icon(gold,{{-45,49},{-38,29},{34,-37}});break;
    case adventure::Relic::Purse:
        gem(0,10,36,copper);icon(gold,{{-27,-44},{27,-44},{12,-19},{-12,-19}});
        gem(0,10,24,gold);icon(copper,{{0,-3},{11,10},{0,23},{-11,10}});break;
    case adventure::Relic::Dew:
        icon(mint,{{0,-55},{32,3},{-32,3}});gem(0,10,33,mint);
        gem(-12,12,9,pearl);break;
    case adventure::Relic::Flint:
        icon(copper,{{-44,11},{-20,-22},{-13,-4},{10,-55},{39,4},{28,33},{0,46},{-30,32}});
        icon(pearl,{{0,-17},{18,22},{0,41},{-20,24}});break;
    case adventure::Relic::Rivet:
        icon(pearl,{{-44,-34},{0,-47},{44,-34},{34,18},{0,50},{-34,18}});
        icon(copper,{{0,-34},{31,-25},{23,14},{0,36}});gem(0,-5,13,gold);break;
    case adventure::Relic::Anvil:
        icon(gold,{{-44,38},{11,-19},{23,-7},{-33,50}});
        icon(pearl,{{-13,-46},{4,-56},{49,-9},{34,8},{-19,-32}});break;
    case adventure::Relic::Buckle:
        gem(0,0,44,gold);gem(0,0,29,color);
        icon(pearl,{{-7,-42},{7,-42},{7,12},{-7,12}});break;
    case adventure::Relic::Still:
        icon(pearl,{{-14,-47},{14,-47},{14,-12},{44,34},{-44,34},{-14,-12}});
        icon(mint,{{-18,4},{18,4},{32,26},{-32,26}});gem(28,-35,7,mint);break;
    case adventure::Relic::Vial:
        gem(0,12,35,pearl);gem(0,14,26,copper);gem(-9,8,8,gold);
        icon(gold,{{-17,-47},{17,-47},{14,-15},{-14,-15}});break;
    default:
        icon(pearl,{{0,-52},{39,-4},{15,-4},{15,41},{-15,41},{-15,-4},{-39,-4}});break;
    }
}
void sparkles(int x,int y,int width,int height,float time){
    for(int i=0;i<26;++i){
        float angle=i*2.4f, distance=std::fmod(time/1050+i*.279f,1.f);
        int px=x+int(std::cos(angle)*width*distance),py=y+int(std::sin(angle)*height*distance);
        int r=1+i%3;
        poly({{px,py-r*2},{px+r,py},{px,py+r*2},{px-r,py}},i%2?0xFFDD84:0xFFF3CE);
    }
}
void relicPanel(const State& s){
    int hover=-1;
    for(int k=0;k<int(s.acquired.size());++k){
        int id=s.acquired[k],x=41+k*42;
        bool hot=Box{x-19,70,39,41}.contains(pointerX,pointerY);
        bool lit=std::any_of(flashes.begin(),flashes.end(),[&](auto& f){return f.id==id && f.age>=0;});
        medallion(x,91,lit?21:18,id,lit||hot);
        if(hot)hover=id;
    }
    if(hover>=0){
        panel({19,118,462,85});
        text(36,128,414,28,adventure::relicName(adventure::Relic(hover)),18,GOLD);
        text(36,160,430,37,adventure::relicDescription(adventure::Relic(hover)),15);
    }
}
void celebrations(const State& s){
    if(discovery && (s.phase==Phase::Reward || s.phase==Phase::Victory)){
        buttons.clear();
        rawRect(0,0,1280,800,0x100E18);marks.back().opacity=182;
        bool growth=s.drop>=adventure::relicCount;
        bevel({351,155,578,474},0xDAB771,20);
        bevel({355,159,570,466},0x24212B,18);
        text(571,192,240,48,growth?"余烬赐福":"发现遗物",32,0xFFE6AD);
        int r=24+int(33*std::min(1.f,discoverMs/380));
        sparkles(640,319,257,83,discoverMs);
        medallion(640,319,r,s.drop,true);
        std::string name=growth?growthLabel(s.drop):adventure::relicName(adventure::Relic(s.drop));
        std::string desc=growth?"本职业遗物已集齐，奖励已转化为本局成长。":adventure::relicDescription(adventure::Relic(s.drop));
        text(640-int(name.size()/3)*13,400,460,45,name,26,0xFFE3A0);
        int width=0;
        for(unsigned char b:desc)width+=b<128?10:b>=192?18:0;
        text(640-std::min(240,width/2),458,495,56,desc,18,0xF9ECD2);
        button({515,536,250,53},growth?"收取成长奖励":"收取遗物 · 自动装备",140,0,true,true);
    }
    if(recordMs>0){
        int x=s.phase==Phase::Map?864:456,y=s.phase==Phase::Map?680:discovery?80:66;
        bevel({x,y,368,46},0xEBC374,9);bevel({x+2,y+2,364,42},0x49301D,8);
        text(x+42,y+8,322,35,"新纪录  ·  已通关 "+std::to_string(s.cleared())+" 层",21,0xFFE198);
        sparkles(x+185,y+22,225,49,recordMs);
    }
    int row=0;
    for(auto& f:flashes){
        if(f.age<0 || row>=4)continue;
        int x=discovery?32:24,y=discovery?260:126;
        if(s.phase==Phase::Battle && pointerY>=69 && pointerY<=111 && pointerX<440)x+=470;
        if(s.phase==Phase::Battle && row>=2){x+=280;y-=74;}
        y+=row++*37-int(f.age/65);
        auto start=marks.size();
        bevel({x,y,267,34},0x302923,6);
        text(x+13,y+5,246,28,std::string(adventure::relicName(adventure::Relic(f.id)))+"  ·  "+f.detail,16,0xFFDD91);
        for(;start<marks.size();++start)marks[start].opacity=std::clamp(int((1250-f.age)*.85f),0,255);
    }
}
void leaderboard(){
    text(145,98,390,42,"冒险记录",27,GOLD);
    button({510,93,150,39},"单人记录",141,0,true,board==0);
    button({672,93,150,39},"双人记录",141,1,true,board==1);
    button({834,93,161,39},"历史对决",141,2,true,board==2);
    if(board==2){
        if(history.empty())text(160,242,850,61,"还没有完成的对决，开始一场新的冒险吧。",22,MUTED);
        for(int i=0;i<std::min(15,int(history.size()));++i)
            text(148,169+i*34,980,33,history[history.size()-1-i],16,i?MUTED:GOLD);
        return;
    }
    auto& list=records.rows[board];
    text(151,158,900,48,"历史最高   "+std::to_string(records.best(board))+" 层",26,GOLD);
    const int x[]={157,233,358,458,550,644,740,873};
    const char* heads[]={"名次","角色","通关层数","遗物","卡牌","击败数","结局 / 败因","记录时间"};
    for(int i=0;i<8;++i)text(x[i],224,175,30,heads[i],16,MUTED);
    line(150,255,1122,255,theme().edge);
    if(list.empty())text(164,315,900,47,"还没有完成的对决，开始一场新的冒险吧。",21,MUTED);
    int rank=0;
    for(auto& r:list){
        int y=267+rank*38;
        std::string cols[]={std::to_string(++rank),r.role?"雾药师":"铸盾人",std::to_string(r.floor),
            std::to_string(r.relics),std::to_string(r.cards),std::to_string(r.kills),r.result,r.date};
        for(int k=0;k<8;++k)text(x[k],y,k==7?245:120,32,cols[k],17,rank==1?GOLD:INK);
    }
    text(149,668,940,34,records.failed?"记录保存失败，请检查游戏目录写入权限。":
        "本机前 10 名   ·   每局只记最高通关层数，双人记录显示自己的牌组与全队击败数。",16,MUTED);
}
void removeCards(const State& s){
    text(144,100,832,45,"精简牌组   /   每张 40 金币    ·    持有 "+std::to_string(s.gold)+" 金币",23,GOLD);
    int page=std::clamp(deckPage,0,(int(s.deck.size())-1)/12);
    for(int i=page*12;i<std::min(int(s.deck.size()),page*12+12);++i){
        int x=145+i%3*329,y=164+i%12/3*104;
        button({x,y,310,44},s.deck[i].name(),143,i,true,i==removeIndex);
        text(x+7,y+49,304,48,effectText(s.deck[i]),14,MUTED);
    }
    button({145,610,132,45},"上一页",128,0,page>0);
    button({292,610,132,45},"下一页",129,0,(page+1)*12<int(s.deck.size()));
    bool valid=removeIndex>=0 && removeIndex<int(s.deck.size()) && s.deck.size()>1 && s.gold>=removePrice;
    button({686,609,421,50},valid?"确认移除「"+s.deck[removeIndex].name()+"」":"请先选择一张牌",144,removeIndex,valid,true);
    text(148,675,890,32,"确认后立即扣款，牌组至少保留一张牌。",16,MUTED);
}
