#include "Party.hpp"
#include <stdexcept>

namespace ember::lan {
Party::Party(uint32_t seed) : seed_(seed) {
    runs_[1].dispatch(Command::Role, 1);
}

void Party::connect(bool present) {
    connected_ = present;
    ready_[1] = false;
    ++tickets_[1];
    if (!present) runs_[1].dispatch(Command::Role, 1);
}

Snapshot Party::view(int seat) const {
    Snapshot out;
    out.seat = seat;
    out.self = runs_.at(seat).s;
    out.self.rng = 0;
    const auto &peer = runs_[1 - seat].s;
    out.mate = {peer.role, peer.hp, peer.maxHp, peer.block, peer.playerPoison, peer.energy};
    out.connected = connected_;
    out.ready = ready_[seat];
    out.mateReady = ready_[1 - seat];
    out.waiting = out.self.phase == Phase::Map && peer.phase != Phase::Map;
    out.ticket = tickets_[seat];
    out.active = active_;
    out.played = played_;
    out.enemyPhase = enemyPhase_;
    return out;
}

void Party::enter(int node) {
    for (auto &run : runs_) {
        if (!run.enterNode(node)) throw std::logic_error("inconsistent expedition route");
    }
    if (runs_[0].s.phase != Phase::Battle) return;
    battle_ = Game::expeditionBattle(node, {runs_[0].playerConfig(), runs_[1].playerConfig()},
                                      runs_[0].random());
    syncBattle();
}

void Party::syncBattle() {
    for (int i = 0; i < 2; ++i) {
        auto v = battle_->view(i);
        active_ = v.activePlayer ? int(*v.activePlayer) : -1;
        auto &run = runs_[i];
        run.applyView(v, i);
        auto &s = run.s;
        s.selected = -1;
        if (s.phase == Phase::Battle) {
            s.notice = s.hp == 0      ? "已倒下，等待队友完成战斗。"
                       : active_ == i ? "轮到你了。拖动手牌或点击选牌，空格结束回合。"
                                      : "队友正在行动，你可以查看敌人意图和战斗记录。";
            if (played_ >= 0 && i != active_ && s.hp > 0)
                s.notice =
                    std::string("队友打出了「") + database()[played_].name + "」。等待队友结束回合。";
        } else {
            s.hand.clear();
            s.block = s.energy = s.playerPoison = s.drawCount = s.discardCount = 0;
            if (s.phase == Phase::Reward && !s.hp) {
                s.hp = s.maxHp / 4;
                s.notice = "队友赢下战斗，你以四分之一生命重新加入。请选择奖励。";
            }
        }
    }
    if(active_<0){
        // Victory bonuses belong to a single seat, but both clients read one public log.
        auto log=battle_->view(0).log;
        for(int i=0;i<2;++i)for(auto& event:runs_[i].s.events){
            if(event.id==int(adventure::Relic::Purse) || event.id==int(adventure::Relic::Dew))
                log.push_back("P"+std::to_string(i+1)+" "+adventure::relicName(adventure::Relic(event.id))+" · "+event.detail);
        }
        if(log.size()>48)log.erase(log.begin(),log.end()-48);
        for(auto& run:runs_)run.s.logs=log;
        battle_.reset();
    }
}

std::string Party::apply(int seat, const Request &a) {
    if (seat < 0 || seat > 1 || (seat == 1 && !connected_)) return "玩家未加入。";
    if (tickets_[seat] != a.ticket) return "操作已过期，请按最新画面重试。";
    auto &run = runs_[seat];
    auto &s = run.s;
    const auto phase = s.phase;
    played_ = -1;
    enemyPhase_ = false;
    bool shared = false;
    if (phase == Phase::Menu) {
        if (a.op == Op::Role && run.dispatch(Command::Role, a.value)) {
            ready_[seat] = false;
        } else if (a.op == Op::Ready && (a.value == 0 || a.value == 1)) {
            ready_[seat] = a.value == 1;
        } else
            return "请先选角色并准备。";
        if (connected_ && ready_[0] && ready_[1]) {
            for (auto &g : runs_)
                g.start(g.s.role, ++seed_);
            ready_ = {};
            shared = true;
        }
    } else if (phase == Phase::Victory || phase == Phase::Defeat) {
        if (a.op!=Op::Again && !(phase==Phase::Victory && a.op==Op::Endless))return "冒险已结束。";
        endless_[seat]=a.op==Op::Endless;
        ready_[seat]=true;
        if(ready_[0] && ready_[1]){
            bool next=endless_[0] && endless_[1];
            for(auto& g:runs_)g.dispatch(next?Command::Endless:Command::Menu);
            ready_={};endless_={};shared=true;
        }
    } else if (phase == Phase::Map) {
        if (seat != 0 || a.op != Op::Route) return "由房主选择下一站。";
        if (runs_[1].s.phase != Phase::Map || runs_[1].s.stage != s.stage || runs_[1].s.path != s.path) return "等待队友完成选择。";
        auto routes = run.routes();
        if (std::find(routes.begin(), routes.end(), a.value) == routes.end()) return "路线不可达。";
        enter(a.value);
        shared = true;
    } else if (phase == Phase::Battle) {
        if (active_ != seat || !battle_) return "请等待自己的回合。";
        adventure::Error err;
        if (a.op == Op::Play) {
            if (a.value < 0 || a.value >= int(s.hand.size())) return "无效的手牌。";
            const int card = s.hand[a.value].id;
            const bool attack = database()[card].targeted;
            if ((attack && (a.target < 0 || a.target >= int(s.enemies.size()))) ||
                (!attack && !choiceCard(card) && a.target != -1))
                return "目标不符合这张牌的要求。";
            err = battle_->playCard(seat, a.value,
                                    attack ? adventure::Target::Enemy : adventure::Target::Self, s.revision,
                                    attack ? a.target : 0, choiceCard(card)?a.target:-1);
            if (err == adventure::Error::None) played_ = card;
        } else if (a.op == Op::End) {
            err = battle_->endTurn(seat, s.revision);
            if (err == adventure::Error::None) {
                auto after = battle_->view(seat);
                enemyPhase_ = after.round != s.turn || after.status != adventure::Status::Fighting;
            }
        } else
            return "战斗中只能出牌或结束回合。";
        if (err != adventure::Error::None) return adventure::errorText(err);
        syncBattle();
        shared = true;
    } else {
        Command cmd;
        switch (a.op) {
        case Op::Reward:
            cmd = Command::Reward;
            break;
        case Op::Heal:
            cmd = Command::CampHeal;
            break;
        case Op::Remove:cmd=Command::Remove;break;
        case Op::Buy:
            cmd = Command::Buy;
            break;
        case Op::Leave:
            cmd = Command::Leave;
            break;
        case Op::Event:
            cmd = Command::EventChoice;
            break;
        default:
            return "当前站点无法执行该操作。";
        }
        if (!run.dispatch(cmd, a.value)) return "该选择无效或金币不足。";
        if (s.phase == Phase::Map && runs_[1 - seat].s.phase == Phase::Map) shared = true;
    }
    // Inventory choices and lobby changes are independent. Concurrent actions from
    // different seats remain valid until a common phase transition or battle action.
    ++tickets_[seat];
    if (shared) ++tickets_[1 - seat];
    return {};
}
} // namespace ember::lan
