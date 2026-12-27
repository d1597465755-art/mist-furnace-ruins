// Included by View.hpp, inside namespace ember.
inline void Session::leaveLan(std::string reason) {
    link_.close();
    impacts_.clear();
    view.room = {};
    if (!reason.empty()) {
        view.room.screen = lan::Screen::Setup;
        view.room.error = std::move(reason);
    }
    game = Game{};
    overlay = deckPage = animation_ = 0;
    choosingRole = false;
    before_.reset();
    pending_.reset();
    view.hitSeat = -1;
    cancel();
}

inline bool Session::inputAddress(int key) {
    auto &room = view.room;
    if (room.screen != lan::Screen::Setup) return false;
    if (key == 27) return action(lan::Back);
    if (key == 13) return action(lan::Join);
    if (key == 8 || key == 127) {
        if (!room.ip.empty()) room.ip.pop_back();
    } else if (key == 0)
        room.ip.clear();
    else if ((key >= '0' && key <= '9') || key == '.') {
        if (room.ip.size() < 15) room.ip += char(key);
    } else
        return false;
    room.error.clear();
    refresh();
    return true;
}

inline bool Session::pumpLan() {
    auto &room = view.room;
    if (!room.online() || room.screen == lan::Screen::Setup) return false;
    try {
        link_.poll();
        if (!animating()) {
            if (auto s = link_.next()) {
                applyLan(std::move(*s));
                return true;
            }
        }
    } catch (const std::exception &ex) {
        if (pending_ && (pending_->s.phase == Phase::Victory || pending_->s.phase == Phase::Defeat)) {
            link_.close();
            room.state.connected = false;
            pending_->s.notice = "队友已离开，可返回主菜单。";
        } else if (game.s.phase == Phase::Victory || game.s.phase == Phase::Defeat) {
            link_.close();
            room.state.connected = false;
            game.s.notice = "队友已离开，可返回主菜单。";
            refresh();
        } else {
            if (room.screen == lan::Screen::Connecting) {
                link_.close();
                room.screen = lan::Screen::Setup;
                room.error = lan::joinMessage(ex);
                refresh();
            } else {
                leaveLan("联机已断开，本局结束。可以重新建房或加入。");
            }
        }
        return true;
    }
    return false;
}

inline void Session::applyLan(lan::Snapshot update) {
    auto &room = view.room;
    auto &state = room.state;
    const Phase prior = game.s.phase;
    const bool isBattle = update.self.phase == Phase::Battle;
    const bool newTurn = isBattle && (prior != Phase::Battle || update.active != state.active ||
                                      update.self.turn != game.s.turn);
    const bool enemy = prior == Phase::Battle && update.enemyPhase && update.error.empty();
    Game incoming;
    incoming.s = std::move(update.self);
    if (!update.error.empty()) incoming.s.notice = update.error;
    if (incoming.s.phase == Phase::Map)
        incoming.s.notice = update.waiting ? "已完成本站选择，等待队友。"
                            : update.seat  ? "队伍将在房主选路后一起前进。"
                                           : "点击亮起的下一站，两人一起前进。";
    if (prior != incoming.s.phase) overlay = deckPage = 0;
    pressed = dragged = hovered = -1;
    hoverCandidate_ = unitTooltip_ = -2;
    room.screen = incoming.s.phase == Phase::Menu ? lan::Screen::Lobby : lan::Screen::Playing;
    room.pending = link_.pending();
    view.hitSeat = -1;
    if (enemy) {
        before_ = std::make_unique<Game>(game);
        pending_ = std::make_unique<Game>(std::move(incoming));
        beforeMate_ = state.mate;
        acted_ = {};
        for (const auto &a : game.s.intents) {
            acted_.damage += a.damage;
            acted_.shield += a.shield;
            acted_.purge += a.purge;
            if (a.damage) view.hitSeat = a.target;
        }
        acted_.name = "敌方行动";
        const int ownDamage = std::max(0, game.s.hp - pending_->s.hp);
        const int mateDamage = std::max(0, state.mate.hp - update.mate.hp);
        poisonKill_ = pending_->s.phase == Phase::Reward || pending_->s.phase == Phase::Victory;
        if (poisonKill_)
            outcome_ = "最后的敌人因中毒倒下";
        else if (ownDamage || mateDamage)
            outcome_ =
                "你的生命 −" + std::to_string(ownDamage) + "    队友生命 −" + std::to_string(mateDamage);
        else if (acted_.damage)
            outcome_ = "队伍挡住了本轮的攻击";
        else
            outcome_ = acted_.purge ? "敌人驱散中毒" : "敌人架起护盾";
        animation_ = 1;
        elapsed_ = 0;
        committed_ = drawCuePlayed_ = false;
        cue(Cue::Turn);
    } else {
        int target = -1;
        Enemy old{};
        if (update.played >= 0 && database()[update.played].targeted) {
            for (size_t i=0;i<game.s.enemies.size() && i<incoming.s.enemies.size();++i) {
                const auto& a=game.s.enemies[i]; const auto& b=incoming.s.enemies[i];
                if (a.hp!=b.hp || a.block!=b.block || a.poison!=b.poison) {
                    old=a; target=int(i); break;
                }
            }
        }
        const int blockBefore=state.active==state.seat?game.s.block:state.mate.block;
        game = std::move(incoming);
        if (update.played >= 0)
            playedCard(update.played,target,old,blockBefore);
        else if (!update.error.empty())
            cue(Cue::Return);
        else if (prior != game.s.phase || newTurn)
            cue(Cue::Turn);
        recordResult(prior);
        if (newTurn) {
            animation_ = 2;
            elapsed_ = 0;
            if (update.active == update.seat) cue(Cue::Draw);
        }
    }
    state = std::move(update);
    refresh();
}

inline bool Session::sendLan(lan::Op op, int value, int target) {
    auto &room = view.room;
    if (room.pending || animating()) return false;
    try {
        bool accepted = link_.submit({room.state.ticket, op, value, target});
        room.pending = link_.pending();
        if (!room.pending)
            pumpLan();
        else
            refresh();
        return accepted;
    } catch (const std::exception &) {
        leaveLan("连接已断开，请重新创建房间或加入。");
        return false;
    }
}

inline bool Session::lanAction(int command, int value) {
    using namespace lan;
    auto &room = view.room;
    if (command == Back || command == Quit) {
        if (command == Back && room.screen == Screen::Connecting) {
            link_.close();
            room.screen = Screen::Setup;
            refresh();
        } else
            leaveLan();
        return true;
    }
    if (command == Open) {
        if (game.s.phase != Phase::Menu || overlay || room.online()) return false;
        room.screen = Screen::Setup;
        cue(Cue::Click);
        refresh();
        return true;
    }
    if (room.screen == Screen::Setup) {
        if (command == Key) return inputAddress(value);
        if (command != Host && command != Join) return false;
        try {
            if (command == Host) {
                link_.host();
                room.screen = Screen::Lobby;
            } else {
                link_.join(room.ip);
                room.screen = Screen::Connecting;
            }
            room.address = link_.address();
            room.error.clear();
            cue(Cue::Click);
            pumpLan();
            refresh();
            return true;
        } catch (const std::exception &ex) {
            room.error = command == Host ? "无法创建房间，请检查 TCP 42760 端口是否被占用。"
                       : dynamic_cast<const std::invalid_argument *>(&ex) ? "请输入正确的 IPv4 地址。"
                       : joinMessage(ex);
            refresh();
            return false;
        }
    }
    if (room.screen == Screen::Lobby) {
        if (command == Ready) return sendLan(Op::Ready, !room.state.ready);
        if (command == int(Command::Role)) return sendLan(Op::Role, value);
        return false;
    }
    if (!room.playing()) return false;
    auto &s = game.s;
    if (command == 100 || command == 101) {
        s.notice = "联机期间不能保存或读取单机进度。";
        refresh();
        return false;
    }
    if (command == Again) return room.state.connected && sendLan(Op::Again);
    if (overlay || room.pending) return false;
    if (command == int(Command::Menu)) {
        overlay = 4;
        refresh();
        return true;
    }
    if (s.phase == Phase::Battle) {
        if (!room.canPlay()) return false;
        if (command == int(Command::EndTurn)) return sendLan(Op::End);
        if (command == int(Command::SelectCard)) {
            if (value < 0 || value >= int(s.hand.size())) return false;
            const auto &card = database()[s.hand[value].id];
            if (s.energy < card.cost) {
                s.notice = "能量不足。";
                cue(Cue::Return);
                refresh();
                return false;
            }
            if(choiceCard(s.hand[value].id)){
                bool ok=game.selectChoice(value);refresh();return ok;
            }
            if (!card.targeted) return sendLan(Op::Play, value);
            s.selected = s.selected == value ? -1 : value;
            s.notice = s.selected < 0 ? "已取消选牌。" : "请选择一名敌人，或按 Esc 取消。";
            cue(Cue::Pick);
            refresh();
            return true;
        }
        if(command==int(Command::Choose) && selectedChoice(s)>=0)
            return sendLan(Op::Play,s.selected,value);
        if (command == int(Command::Target) && s.selected >= 0) return sendLan(Op::Play, s.selected, value);
        return false;
    }
    switch (static_cast<Command>(command)) {
    case Command::Endless:
        return room.state.connected && sendLan(Op::Endless);
    case Command::Remove:
        return sendLan(Op::Remove,value);
    case Command::Route:
        return room.canRoute() && sendLan(Op::Route, value);
    case Command::Reward:
        return sendLan(Op::Reward, value);
    case Command::CampHeal:
        return sendLan(Op::Heal);
    case Command::Buy:
        return sendLan(Op::Buy, value);
    case Command::Leave:
        return sendLan(Op::Leave);
    case Command::EventChoice:
        return sendLan(Op::Event, value);
    default:
        return false;
    }
}
