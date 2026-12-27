#pragma once
#include "Game.hpp"
#include <ctime>

namespace ember {
struct Score {
    uint64_t id=0;
    int floor=0, role=0, relics=0, cards=0, kills=0;
    std::string date, result;
};
struct Records {
    std::array<std::vector<Score>,2> rows;
    bool failed=false;
    int best(int mode) const {return rows[mode].empty()?0:rows[mode].front().floor;}
    void load(const std::string& path){
        rows={};
        if(path.empty())return;
        std::ifstream file(std::filesystem::u8path(path));
        int mode;
        Score r;
        while(file>>mode>>r.id>>r.floor>>r.role>>r.relics>>r.cards>>r.kills>>std::quoted(r.date)>>std::quoted(r.result)){
            if(mode<0||mode>1||rows[mode].size()>=10||r.floor<0||r.floor>1000010||r.date.size()>24||r.result.size()>48)break;
            rows[mode].push_back(r);
        }
    }
    void update(const State& s,int mode,const std::string& path){
        auto& list=rows[mode];
        auto at=std::find_if(list.begin(),list.end(),[&](const Score& r){return r.id==s.runId;});
        if(at!=list.end() && at->floor>s.cleared())return;
        if(at==list.end() && list.size()==10 && list.back().floor>s.cleared())return;
        std::time_t now=std::time(nullptr);
        std::ostringstream stamp;stamp<<std::put_time(std::localtime(&now),"%Y-%m-%d %H:%M");
        Score row{s.runId,s.cleared(),s.role,s.owned(),int(s.deck.size()),s.kills,stamp.str(),
                  s.phase==Phase::Defeat?s.killer:s.phase==Phase::Victory?"通关":"已过关"};
        if(at==list.end())list.insert(list.begin(),row);else *at=row;
        std::stable_sort(list.begin(),list.end(),[](auto& a,auto& b){return a.floor>b.floor;});
        if(list.size()>10)list.resize(10);
        if(path.empty())return;
        auto target=std::filesystem::u8path(path);
        auto tmp=target;tmp+=".tmp";
        std::ofstream f(tmp);
        for(int i=0;i<2;++i)for(auto& r:rows[i])
            f<<i<<' '<<r.id<<' '<<r.floor<<' '<<r.role<<' '<<r.relics<<' '<<r.cards<<' '<<r.kills<<' '
             <<std::quoted(r.date)<<' '<<std::quoted(r.result)<<'\n';
        f.close();
        std::error_code ec;
        if(f)std::filesystem::rename(tmp,target,ec);
        failed=!f || bool(ec);
    }
};
}
