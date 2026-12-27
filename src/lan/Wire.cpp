#include "Wire.hpp"
#include <stdexcept>

namespace ember::lan::wire {
namespace {
// The wire protocol contains bounded integers and quoted UTF-8 strings.
// It never calls saveState, Game::encode, or serializes a shuffle seed.
struct Reader {
    std::istringstream stream;
    explicit Reader(const std::string &bytes, const char *magic) : stream(bytes) {
        std::string header;
        if (bytes.size() > kMaxPayload || !(stream >> header) || header != magic) invalid();
    }
    [[noreturn]] static void invalid() { throw std::runtime_error("invalid LAN message"); }
    int number(int low = 0, int high = 10000000) {
        int result;
        if (!(stream >> result) || result < low || result > high) invalid();
        return result;
    }
    uint64_t counter() {
        uint64_t n;
        if (!(stream >> n) || n > 1000000000u) invalid();
        return n;
    }
    bool flag() { return number(0, 1) != 0; }
    std::string text() {
        std::string word;
        if (!(stream >> std::quoted(word)) || word.size() > 1024 || word.find('\0') != std::string::npos)
            invalid();
        return word;
    }
    void finish() {
        stream >> std::ws;
        if (!stream.eof()) invalid();
    }
};
} // namespace

std::string encode(Request a) {
    return "ACT4 " + std::to_string(a.ticket) + " " + std::to_string(int(a.op)) + " " +
           std::to_string(a.value) + " " + std::to_string(a.target);
}
Request request(const std::string &bytes) {
    Reader r(bytes, "ACT4");
    Request a{r.counter(), static_cast<Op>(r.number(0, int(Op::Remove))), r.number(-1, 8191),
              r.number(-1, 99)};
    r.finish();
    return a;
}

std::string encode(const Snapshot &state) {
    const auto &s = state.self;
    const auto &p = state.mate;
    std::ostringstream out;
    out << "EP4 " << state.ticket << ' ' << state.seat << ' ' << state.active << ' ' << state.connected
        << ' ' << state.ready << ' ' << state.mateReady << ' ' << state.waiting << ' ' << state.enemyPhase
        << ' ' << state.played << ' ' << std::quoted(state.error) << ' ' << p.role << ' ' << p.hp << ' '
        << p.maxHp << ' ' << p.block << ' ' << p.poison << ' ' << p.energy << ' ' << int(s.phase) << ' '
        << s.role << ' ' << s.hp << ' ' << s.maxHp << ' ' << s.block << ' ' << s.energy << ' ' << s.stage
        << ' ' << s.turn << ' ' << s.totalTurns << ' ' << s.wins << ' ' << s.gold << ' ' << s.playerPoison
        << ' ' << s.drawCount << ' ' << s.discardCount << ' ' << s.revision << ' ' << s.boss;
    out<<' '<<s.cycle<<' '<<s.power<<' '<<s.guard<<' '<<s.kills<<' '<<s.drop<<' '<<s.runId
       <<' '<<std::quoted(s.killer)<<' '<<s.acquired.size();
    for(auto id:s.acquired)out<<' '<<id;
    out<<' '<<s.events.size();
    for(auto& e:s.events)out<<' '<<e.id<<' '<<std::quoted(e.detail);
    for (auto *pile : {&s.deck, &s.hand, &s.rewards, &s.stock, &s.scoutTop}) {
        out << ' ' << pile->size();
        for (auto c : *pile)
            out << ' ' << c.id;
    }
    out << ' ' << s.path.size();
    for (auto node : s.path)
        out << ' ' << node;
    out << ' ' << s.enemies.size();
    for (size_t i = 0; i < s.enemies.size(); ++i) {
        const auto &e = s.enemies[i];
        const auto &a = s.intents.at(i);
        out << ' ' << e.kind << ' ' << e.hp << ' ' << e.maxHp << ' ' << e.block << ' ' << e.poison << ' '
            << a.damage << ' ' << a.shield << ' ' << a.purge << ' ' << a.poison << ' ' << a.target << ' ' << std::quoted(a.name) << ' ' << std::quoted(a.hint);
    }
    out << ' ' << s.logs.size();
    for (const auto &item : s.logs)
        out << ' ' << std::quoted(item);
    out << ' ' << std::quoted(s.notice);
    return out.str();
}

Snapshot snapshot(const std::string &bytes) {
    Reader r(bytes, "EP4");
    Snapshot state;
    state.ticket = r.counter();
    state.seat = r.number(0, 1);
    state.active = r.number(-1, 1);
    state.connected = r.flag();
    state.ready = r.flag();
    state.mateReady = r.flag();
    state.waiting = r.flag();
    state.enemyPhase = r.flag();
    state.played = r.number(-1, int(adventure::cardCount) - 1);
    state.error = r.text();
    state.mate = {r.number(0, 1), r.number(0, 1000000), r.number(1, 1000000), r.number(), r.number(), r.number(0, 3)};
    State &s = state.self;
    s.rng = 0;
    s.phase = static_cast<Phase>(r.number(0, int(Phase::Defeat)));
    s.role = r.number(0, 1);
    s.hp = r.number(0, 1000000);
    s.maxHp = r.number(1, 1000000);
    s.block = r.number();
    s.energy = r.number(0, 3);
    s.stage = r.number(0, 10);
    s.turn = r.number();
    s.totalTurns = r.number();
    s.wins = r.number();
    s.gold = r.number();
    s.playerPoison = r.number();
    s.drawCount = r.number(0, 8192);
    s.discardCount = r.number(0, 8192);
    s.revision = r.counter();
    s.boss = r.flag();
    s.cycle=r.number(0,100000);s.power=r.number();s.guard=r.number();s.kills=r.number();
    s.drop=r.number(-1,adventure::relicCount+3);
    if(!(r.stream>>s.runId)||s.hp>s.maxHp||state.mate.hp>state.mate.maxHp)Reader::invalid();
    s.killer=r.text();
    for(int n=r.number(0,adventure::relicCount);n>0;--n){
        int id=r.number(0,adventure::relicCount-1);
        if(s.relics[id])Reader::invalid();
        s.relics[id]=true;s.acquired.push_back(id);
    }
    for(int n=r.number(0,24);n>0;--n)s.events.push_back({r.number(0,adventure::relicCount-1),r.text()});
    for (auto *pile : {&s.deck, &s.hand, &s.rewards, &s.stock, &s.scoutTop}) {
        int maxCards = pile == &s.rewards || pile == &s.stock || pile == &s.scoutTop ? 3 : 8192;
        for (int n = r.number(0, maxCards); n > 0; --n)
            pile->push_back({r.number(0, int(adventure::cardCount) - 1), 0});
    }
    for (int n = r.number(0, 10); n > 0; --n)
        s.path.push_back(r.number(0, 22));
    for (int n = r.number(0, 3); n > 0; --n) {
        s.enemies.push_back(
            {r.number(0, 3), r.number(), r.number(1, 10000000), r.number(), r.number()});
        Intent a{r.number(), r.number(), r.number(), r.number(), {}, {}, r.number(-1, 1)};
        a.name = r.text();
        a.hint = r.text();
        s.intents.push_back(a);
    }
    for (int n = r.number(0, 48); n > 0; --n)
        s.logs.push_back(r.text());
    s.notice = r.text();
    r.finish();
    if(s.scoutTop.size()>size_t(s.drawCount) || (!s.scoutTop.empty() && state.active!=state.seat))
        Reader::invalid();
    if ((s.phase == Phase::Battle) != (state.active != -1) ||
        (s.phase == Phase::Battle &&
         (s.enemies.empty() || (state.active != state.seat && !s.hand.empty()))))
        Reader::invalid();
    return state;
}
} // namespace ember::lan::wire
