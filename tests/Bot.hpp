#pragma once
#include "../src/lan/Party.hpp"

namespace bot {
using namespace ember;
using namespace ember::lan;
inline Request choose(const Snapshot &v, bool tactical = true) {
    const auto &s = v.self;
    auto request = [&](Op op, int i = 0, int t = -1) { return Request{v.ticket, op, i, t}; };
    if (s.phase == Phase::Reward) return request(Op::Reward, 0);
    if (s.phase == Phase::Camp) return request(Op::Heal);
    if (s.phase == Phase::Shop)
        return s.gold >= 40 && !s.stock.empty() ? request(Op::Buy, 0) : request(Op::Leave);
    if (s.phase == Phase::Event) return request(Op::Event, 0);
    if (s.phase != Phase::Battle) return request(Op::End);
    int target = -1, threat = 0;
    for (int i = 0; i < int(s.enemies.size()); ++i) {
        const auto &e = s.enemies[i];
        if (e.hp <= 0) continue;
        if (s.intents[i].target == v.seat) threat += s.intents[i].damage;
        if (target < 0 || e.hp < s.enemies[target].hp) target = i;
    }
    if (target < 0) return request(Op::End);
    int hand = -1, best = -1;
    for (int i = 0; i < int(s.hand.size()); ++i) {
        const auto &c = adventure::cardInfo(adventure::Card(s.hand[i].id));
        if (c.cost > s.energy) continue;
        if(c.effect==adventure::Effect::Reserve && s.hand.size()<2)continue;
        if(c.effect==adventure::Effect::Scout && s.scoutTop.empty())continue;
        int score = 0;
        if (!c.cost)
            score = 100;
        else if (c.target == adventure::Target::Self)
            score = s.block < threat ? 24 : 2;
        else if (c.effect == adventure::Effect::ShieldBash)
            score = 9 + s.block;
        else if (c.effect == adventure::Effect::Poison)
            score = 16;
        else if (c.effect == adventure::Effect::Distill)
            score = s.enemies[target].poison ? 18 : 4;
        else
            score = 12;
        if (score > best) {
            best = score;
            hand = i;
        }
        if (!tactical) break;
    }
    if(hand>=0 && choiceCard(s.hand[hand].id))
        return request(Op::Play,hand,s.hand[hand].id==int(adventure::Card::Scout)?0:(hand==0?1:0));
    return hand < 0 ? request(Op::End)
                    : request(Op::Play, hand, database()[s.hand[hand].id].targeted ? target : -1);
}
} // namespace bot
