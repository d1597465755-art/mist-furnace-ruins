#include <set>
#include "../src/lan/Addresses.hpp"
#include <cstdlib>
#include "../src/View.hpp"
#include "../src/lan/Wire.hpp"
#include "Bot.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace ember;
using namespace ember::lan;

namespace {
int checks = 0;
void require(bool ok, const char *message) {
    ++checks;
    if (!ok) throw std::runtime_error(message);
}
template <class F> void rejects(F f) {
    try {
        f();
    } catch (const std::exception &) {
        ++checks;
        return;
    }
    throw std::runtime_error("invalid packet accepted");
}
void accepted(Party &party, int seat, Op op, int value = 0, int target = -1) {
    require(party.apply(seat, {party.view(seat).ticket, op, value, target}).empty(),
            "legal action rejected");
}
void start(Party &party, int host, int guest) {
    party.connect(true);
    auto a = party.view(0), b = party.view(1);
    require(party.apply(0, {a.ticket, Op::Role, host}).empty(), "host role");
    require(party.apply(1, {b.ticket, Op::Role, guest}).empty(), "concurrent role");
    accepted(party, 1, Op::Ready, 1);
    require(party.view(1).ready && party.view(0).mateReady, "ready not shared");
    accepted(party, 1, Op::Role, 1 - guest);
    require(!party.view(0).mateReady, "role change must clear ready");
    accepted(party, 1, Op::Role, guest);
    a = party.view(0);
    b = party.view(1);
    require(party.apply(0, {a.ticket, Op::Ready, 1}).empty() && party.view(0).self.phase == Phase::Menu,
            "premature start");
    require(party.apply(1, {b.ticket, Op::Ready, 1}).empty(), "concurrent ready");
    require(party.view(0).self.phase == Phase::Map && party.view(1).self.phase == Phase::Map, "map");
}
void compare(Party &party) {
    auto a = party.view(0), b = party.view(1);
    for (const auto *state : {&a, &b}) {
        const auto &v = *state;
        auto serialized = wire::encode(v);
        Snapshot read;
        try{read=wire::snapshot(serialized);}catch(...){
            std::cerr<<"Malformed snapshot stage "<<v.self.stage<<" phase "<<int(v.self.phase)<<" active "<<v.active<<" seat "<<v.seat<<" wins "<<v.self.wins<<" scout "<<v.self.scoutTop.size()<<std::endl;throw;
        }
        require(wire::encode(read) == serialized, "network round trip");
        require(serialized.find("BATTLE_A") == std::string::npos &&
                    serialized.find("CAMPAIGN_A") == std::string::npos,
                "private save leaked");
        require(read.self.hand == v.self.hand && read.self.deck == v.self.deck && read.self.rng == 0,
                "owner hand/deck");
        const auto pool = adventure::rewardPool(v.self.role ? adventure::Hero::Alchemist : adventure::Hero::Sentinel);
        for (const auto &card : read.self.deck)
            require(std::find(pool.begin(), pool.end(), static_cast<adventure::Card>(card.id)) != pool.end(),
                    "unexpected card in private deck");
    }
    auto &x = a.self;
    auto &y = b.self;
    require(x.hp == b.mate.hp && y.hp == a.mate.hp && x.block == b.mate.block && y.block == a.mate.block,
            "players out of sync");
    require(x.path == y.path && x.logs == y.logs && x.revision == y.revision && a.active == b.active,
            "public state mismatch");
    require(x.enemies.size() == y.enemies.size(), "enemy count");
    for (size_t i = 0; i < x.enemies.size(); ++i) {
        auto &u = x.enemies[i];
        auto &v = y.enemies[i];
        auto &first = x.intents[i];
        auto &second = y.intents[i];
        require(u.hp == v.hp && u.block == v.block && u.poison == v.poison && u.kind == v.kind &&
                    first.name == second.name && first.target == second.target &&
                    first.damage == second.damage && first.purge == second.purge &&
                    first.shield == second.shield,
                "formation mismatch");
    }
    if (a.active != -1) require((a.active ? x : y).hand.empty(), "private hand leaked on standby");
}
void sameExpedition() {
    // Exercise at least one complete two-seat journey through every directed edge.
    std::set<std::pair<int,int>> visited;
    std::set<int> rooms;
    std::vector<std::vector<int>> work{{}};
    int trips = 0;
    while (!work.empty()) {
        auto path = work.back();
        work.pop_back();
        if (path.size() < 10) {
            for (int id : World::next(path, int(path.size()))) {
                auto child = path;
                child.push_back(id);
                work.push_back(std::move(child));
            }
            continue;
        }
        bool needed = false;
        for (size_t i=1; i<path.size(); ++i)
            if (!visited.count({path[i-1],path[i]})) needed=true;
        if (!needed) continue;
        Party party(100 + trips++);
        start(party,0,1);
        for (int node : path) {
            auto before = party.view(0);
            Game solo;
            solo.s = before.self;
            require(solo.route(node), "single-player route rejected");
            accepted(party,0,Op::Route,node);
            rooms.insert(node);
            for (int seat : {0,1}) {
                auto paired = party.view(seat).self;
                require(paired.phase==solo.s.phase && paired.stage==solo.s.stage &&
                        paired.path==solo.s.path && paired.boss==solo.s.boss, "different room at same node");
                if (paired.phase!=Phase::Battle) continue;
                require(paired.enemies.size()==solo.s.enemies.size(),"formation size differs");
                for (size_t i=0; i<paired.enemies.size(); ++i) {
                    auto &a=paired.enemies[i], &b=solo.s.enemies[i];
                    auto &x=paired.intents[i], &y=solo.s.intents[i];
                    require(a.kind==b.kind && a.maxHp==b.maxHp && a.hp==b.hp && a.block==b.block &&
                        x.damage==y.damage && x.shield==y.shield && x.poison==y.poison && x.purge==y.purge,
                        "different solo and co-op enemy stats");
                }
            }
            for(int step=0; step<250; ++step) {
                auto v=party.view(0);
                if((v.self.phase==Phase::Map && !v.waiting) || v.self.phase==Phase::Victory)break;
                require(v.self.phase!=Phase::Defeat,"parity journey lost");
                int seat=v.active>=0?v.active:(v.waiting?1:0);
                auto own=party.view(seat);
                if(own.self.phase==Phase::Reward) {
                    Quality tier=node==10?Quality::Boss:World::nodes()[node].elite()?Quality::Elite:Quality::Normal;
                    auto pool=offersFor(own.self.role,own.self.stage,tier);
                    require(own.self.rewards.size()==std::min<size_t>(3,pool.size()),"reward count differs");
                    for(auto c:own.self.rewards)
                        require(std::find(pool.begin(),pool.end(),c.id)!=pool.end(),"wrong reward tier");
                }
                require(party.apply(seat,bot::choose(own)).empty(),"parity journey action rejected");
            }
        }
        for(int seat:{0,1}){
            auto ending=party.view(seat);
            require(ending.self.phase==Phase::Victory && ending.self.boss && ending.self.stage==10,
                    "missing shared victory or final boss marker");
        }
        for(size_t i=1;i<path.size();++i)visited.insert({path[i-1],path[i]});
    }
    require(visited.size()==World::trails().size() && rooms.size()==World::nodes().size(),"incomplete map coverage");
    Game a,b;
    a.start(0); b.start(1);
    auto boss=Game::expeditionBattle(22,{a.playerConfig(),b.playerConfig()},55);
    for(int seat:{0,1})require(boss->endTurn(seat,boss->view(seat).revision)==adventure::Error::None,"boss turn");
    require(boss->view(0).enemyIntent->value==11,"two players increased pressure shield");
    auto restored=adventure::Battle::restoreState(boss->saveState());
    require(restored.view(0).enemyIntent->value==11,"pressure changed after restore");
    std::cout << trips<<" dual victories covering "<<rooms.size()<<" rooms and "<<visited.size()<<" paths, boss shield 11\n";
}
void campaigns() {
    int victories = 0, defeats = 0;
    for (int seed = 1; seed <= 16; ++seed) {
        Party p(seed);
        start(p, (seed >> 2) & 1, (seed >> 3) & 1);
        require(!p.apply(1, {p.view(1).ticket, Op::Route, 0}).empty(), "guest chose route");
        require(!p.apply(0, {p.view(0).ticket, Op::Route, 3}).empty(), "skipped map");
        int path[] = {0,seed%2?1:2,seed%2?3:5,8,10,seed%4==1?12:13,seed%4==1?14:15,seed%3==0?18:17,seed%2?20:21,22};
        for (int i = 0; i < 400; ++i) {
            compare(p);
            const auto v = p.view(0);
            const auto &s = v.self;
            if (s.phase == Phase::Victory || s.phase == Phase::Defeat) {
                if (s.phase == Phase::Victory) {
                    require(s.path == std::vector<int>(path, path + 10), "path changed");
                    ++victories;
                } else
                    ++defeats;
                accepted(p, 0, Op::Again);
                accepted(p, 1, Op::Again);
                require(p.view(0).self.phase == Phase::Menu && p.view(1).self.path.empty(), "replay");
                break;
            }
            if (s.phase == Phase::Map && !v.waiting) {
                accepted(p, 0, Op::Route, path[s.stage]);
            } else if (s.phase == Phase::Battle) {
                int seat = v.active;
                auto turn = p.view(seat), other = p.view(1 - seat);
                require(!p.apply(1 - seat, {other.ticket, Op::End}).empty(), "out-of-turn accepted");
                require(!p.apply(seat, {turn.ticket, Op::Play, 999, 0}).empty(), "invalid card accepted");
                require(!p.apply(seat, {turn.ticket, Op::Play, 0, 101}).empty(), "invalid target accepted");
                auto after = p.view(seat);
                require(turn.self.hand == after.self.hand && turn.self.energy == after.self.energy &&
                            turn.self.revision == after.self.revision,
                        "rejected action spent resources");
                auto a = bot::choose(turn);
                require(p.apply(seat, a).empty(), "bot action rejected");
                require(!p.apply(seat, a).empty(), "same hand index replayed");
            } else {
                int seat = v.waiting ? 1 : 0;
                auto personal = p.view(seat);
                if (personal.self.phase == Phase::Shop && personal.self.gold >= 40 &&
                    !personal.self.stock.empty()) {
                    auto other = p.view(1 - seat);
                    accepted(p, seat, Op::Buy, 0);
                    require(p.view(seat).self.gold == personal.self.gold - 40 &&
                                p.view(1 - seat).self.gold == other.self.gold,
                            "wallet not private");
                } else {
                    auto a = bot::choose(personal);
                    if (personal.self.phase == Phase::Event) a.value = seat;
                    require(p.apply(seat, a).empty(), "personal action rejected");
                }
                if (p.view(0).waiting)
                    require(!p.apply(0, {p.view(0).ticket, Op::Route, 2}).empty(), "left teammate behind");
            }
        }
    }
    std::cout<<victories<<" victories, "<<defeats<<" defeats\n";
    require(victories >= 12 && victories + defeats == 16, "campaign softlock");
    Party p(39);
    start(p, 0, 1);
    accepted(p, 0, Op::Route, 0);
    for (int i = 0; i < 100 && p.view(0).active != -1; ++i)
        accepted(p, p.view(0).active, Op::End);
    require(p.view(0).self.phase == Phase::Defeat && p.view(1).self.phase == Phase::Defeat, "team defeat");
}

bool contains(const View &v, const std::string &word) {
    for (const auto &m : v.marks)
        if (m.text.find(word) != std::string::npos) return true;
    return false;
}
void networkUI() {
    Session h, g;
    bool hostEnemy = false, guestEnemy = false;
    auto pump = [&](auto ready) {
        for (int i = 0; i < 3000; ++i) {
            h.tick(2000);
            g.tick(2000);
            hostEnemy |= h.view.hideHand;
            guestEnemy |= g.view.hideHand;
            if (!h.animating() && !g.animating() && !g.view.room.pending && ready()) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        throw std::runtime_error("UI network timed out");
    };
    h.refresh();
    g.refresh();
    h.savePath = g.savePath = "sentinel-save.dat";
    {
        std::ofstream sentinel(h.savePath);
        sentinel << "untouched";
    }
    require(h.click(600, 475) && g.click(600, 475), "main menu LAN entry");
    require(h.click(335, 484), "create room");
    std::string address = "127.0.0.1";
    if (std::getenv("EMBER_TEST_ROOM_IP")) {
        address = h.view.room.address.substr(0, h.view.room.address.find(' '));
        std::cout << "Connecting to advertised host " << address << std::endl;
        require(address != "127.0.0.1", "no active LAN address");
    }
    for (char c : address)
        require(g.inputAddress(c), "IP entry");
    require(g.inputAddress(13), "join");
    pump([&] { return h.view.room.state.connected && g.view.room.screen == Screen::Lobby; });
    require(h.click(760, 351) && g.click(310, 365), "select heroes");
    pump([&] { return h.game.s.role == 1 && g.game.s.role == 0 && h.view.room.state.mate.role == 0; });
    require(h.click(935, 648) && g.click(935, 648), "ready");
    pump([&] { return h.game.s.phase == Phase::Map && g.game.s.phase == Phase::Map; });
    require(!g.click(618, 113), "guest advanced");
    require(!g.action(100) && !h.action(101), "LAN file access");
    std::string data;
    std::ifstream input(h.savePath);
    input >> data;
    require(data == "untouched", "overwrote solo save");
    require(h.click(618, 113), "host enter");
    pump([&] { return g.game.s.phase == Phase::Battle && h.game.s.phase == Phase::Battle; });
    for (auto *client:{&h,&g})
        require(client->game.s.enemies.at(0).maxHp==18 && client->game.intent(0).damage==4,
                "TCP game still uses boosted stats");
    require(h.game.s.hand.size() == 5 && g.game.s.hand.empty(), "turn privacy");
    require(!g.action(int(Command::EndTurn)) && !g.action(int(Command::SelectCard), 0),
            "wrong player acted");
    require(contains(h.view, "P2 铸盾人") && contains(g.view, "P1 雾药师") && contains(h.view, "→ P1"),
            "party HUD missing");
    int i = 0;
    for (auto c : h.game.s.hand) {
        if (database()[c.id].targeted && c.id!=int(adventure::Card::Strike)) break;
        ++i;
    }
    if(i==5){
        i=0;while(i<5 && !database()[h.game.s.hand[i].id].targeted)++i;
    }
    require(i < 5, "no attack fixture");
    int played=h.game.s.hand[i].id;
    h.takeImpacts();g.takeImpacts();
    auto pose = View::basePose(i, 5);
    const auto enemy = h.game.s.enemies[1];
    h.pointerDown(int(pose.x), int(pose.y));
    h.pointerMove(1070, 420);
    require(h.dragged == i && h.pointerUp(1070, 420), "drag to second target");
    pump([&] { return g.game.s.revision == 1; });
    auto &e = g.game.s.enemies[1];
    require(e.hp < enemy.hp || e.poison > 0, "bad target");
    for(auto client:{&h,&g}){
        auto hits=client->takeImpacts();
        auto motion=played==int(adventure::Card::Venom)?CardMotion::Mist:
                    played==int(adventure::Card::Distill)?CardMotion::Distill:CardMotion::Flask;
        require(hits.size()==1 && hits[0].caster==0 && hits[0].target==1 &&
                hits[0].motion==motion,"host effect on both clients");
    }
    require(h.action(int(Command::EndTurn)), "host end");
    pump([&] { return g.view.room.canPlay(); });
    require(h.game.s.hand.empty() && g.game.s.hand.size() == 5, "handover privacy");
    h.takeImpacts();g.takeImpacts();
    using Basic=adventure::Card;
    int slot=0;
    for(auto c:g.game.s.hand){
        if(c.id==int(Basic::Strike) || c.id==int(Basic::Brace) || c.id==int(Basic::TacticalPlan))break;
        ++slot;
    }
    int basic=g.game.s.hand.at(slot).id;
    auto rev=g.game.s.revision;
    require(g.action(int(Command::SelectCard),slot),"P2 basic");
    if(basic==int(Basic::Strike))require(g.action(int(Command::Target),0),"P2 strike");
    pump([&] { return h.game.s.revision>rev && h.game.s.revision==g.game.s.revision; });
    for(auto client:{&h,&g}){
        auto hits=client->takeImpacts();
        auto expected=basic==int(Basic::Strike)?CardMotion::Greatsword:
                      basic==int(Basic::Brace)?CardMotion::Bulwark:CardMotion::Forge;
        require(hits.size()==1 && hits[0].caster==1 && hits[0].motion==expected,"P2 animation on both clients");
    }
    require(g.action(int(Command::EndTurn)) && !g.action(int(Command::EndTurn)), "pending replay");
    pump([&] { return h.game.s.turn == 2 && g.game.s.turn == 2; });
    require(hostEnemy && guestEnemy, "missing enemy turn animation");
    require(h.view.room.canPlay() && !g.view.room.canPlay() && h.game.s.hp == g.view.room.state.mate.hp,
            "enemy state");
    require(g.action(int(Command::Menu)) && g.action(lan::Quit), "quit");
    pump([&] { return h.view.room.screen == Screen::Setup; });
    require(!h.view.room.error.empty() && g.game.s.phase == Phase::Menu, "disconnect feedback");
    require(h.action(lan::Back) && h.action(110) && h.action(111) && h.game.s.phase == Phase::Map,
            "return to single");
    require(h.click(618, 113) && h.game.s.enemies[0].hp == 18 && h.game.intent(0).damage == 4,
            "solo balance changed");
}
} // namespace

int main() {
    try {
        // Exercise malformed current messages as well as the previous protocol.
        rejects([] { wire::snapshot("EP4 1 0 0"); });
        rejects([] { wire::request("ACT4 3 3 1 2 3"); });
        rejects([] { wire::request("ACT4 3 3 1 100"); });
        rejects([] { wire::request("ACT4 3 80 1 2"); });
        rejects([] { wire::snapshot("EP3 1 0 0"); });
        rejects([] { wire::request("ACT3 3 3 1 2 3"); });
        rejects([] { wire::request("ACT3 3 3 1 100"); });
        rejects([] { wire::request("ACT3 3 80 1 2"); });
        require(roomAddresses({{"192.168.28.1",false,false,false,1},
                               {"192.168.110.1",false,false,false,1},
                               {"172.19.0.1",false,true,false,1},
                               {"100.78.1.2",true,true,true,30}})=="100.78.1.2", "VMware hid Wi-Fi");
        require(roomAddresses({{"192.168.28.1",false,false,false,1}})=="127.0.0.1","virtual-only fallback");
        require(roomAddresses({{"10.1.2.3",true,false,false,3},{"10.0.1.2",true,true,true,20}})==
                "10.0.1.2 / 10.1.2.3", "two physical interfaces");
        Session failed;
        failed.refresh();
        require(failed.click(600,475), "test failed join");
        for(char c:std::string("127.0.0.1")) failed.inputAddress(c);
        failed.inputAddress(13);
        for(int i=0; i<600 && failed.view.room.screen==Screen::Connecting; ++i){
            failed.tick(16);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        require(failed.view.room.screen==Screen::Setup && failed.view.room.ip=="127.0.0.1" &&
                !failed.view.room.error.empty(), "failed join must preserve address and show reason");
        sameExpedition();
        campaigns();
        networkUI();
        std::cout << checks << " co-op checks, 16 campaigns and real TCP UI test passed\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}
