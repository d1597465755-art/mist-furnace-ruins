// Included by View.hpp, inside namespace ember.
inline void View::lobby(const Game &g) {
    using namespace lan;
    const auto &state = room.state;
    if (room.screen == Screen::Lobby) {
        panel({75, 65, 1130, 666});
        text(123, 100, 385, 54, "双人远征", 34);
        const bool localOnly = !state.seat && room.address == "127.0.0.1";
        text(475, 105, 685, 44, localOnly ? "未检测到局域网地址，仅本机测试 127.0.0.1"
            : (state.seat ? "房主地址  " : "房间地址  ") + room.address, 22, GOLD);
        std::string mine = state.seat ? "P2 · 队员" : "P1 · 房主";
        text(125, 163, 998, 35, mine + "    沿用单机十层路线与敌人数值。选好旅人后，两人都准备即可出发。", 18, MUTED);
        for (int role = 0; role < 2; ++role) {
            int x = 125 + role * 520;
            bool selected = g.s.role == role;
            Box cardBox{x, 215, 505, 293};
            if (selected) bevel({x - 4, 211, 513, 301}, theme().accent, 10);
            panel(cardBox);
            auto body = groundedBox(x + 125, 468, 181, role);
            contactShadow(body);
            actorSprite(body, role);
            text(x + 255, 260, 220, 46, role ? "雾药师" : "铸盾人", 29);
            text(x + 255, 318, 225, 36, role ? "49 生命 · 药性耐受" : "54 生命 · 余盾守护", 18, GOLD);
            text(x + 255, 362, 225, 78,
                 role ? "自身毒伤减半\n擅长施毒与萃取" : "回合开始保留半数护盾\n擅长格挡与反击", 16, MUTED);
            text(x + 255, 450, 217, 35, selected ? "◆ 已选择" : "点击选择", 18, selected ? TEAL : MUTED);
            buttons.push_back({cardBox, int(Command::Role), role, !room.pending && !selected});
        }
        text(127, 543, 435, 40, state.ready ? "你已准备" : "你尚未准备", 20, state.ready ? TEAL : GOLD);
        std::string peer = state.connected
                               ? std::string("队友 · ") + (state.mate.role ? "雾药师" : "铸盾人") +
                                     (state.mateReady ? "   已准备" : "   未准备")
                               : "等待队友输入房间地址加入…";
        text(645, 543, 502, 40, peer, 20, state.mateReady ? TEAL : GOLD);
        button({126, 620, 225, 53}, "离开房间", Back);
        button({855, 620, 295, 53}, state.ready ? "取消准备" : "准备出发", Ready, 0, !room.pending, true);
        text(374, 635, 458, 36, "更换角色后需要重新准备。", 16, MUTED);
        return;
    }
    panel({140, 93, 1000, 616});
    text(205, 140, 800, 56, "局域网联机", 36);
    text(206, 213, 850, 34, "两台电脑连接同一局域网。房主创建房间，队友输入房主的 IPv4 地址。", 18, MUTED);
    line(204, 270, 1076, 270, LINE);
    if (room.screen == Screen::Connecting) {
        text(230, 356, 810, 60, "正在连接  " + room.ip + " …", 28, GOLD);
        button({218, 589, 200, 50}, "取消", Back);
        return;
    }
    text(210, 302, 355, 42, "我是房主", 24);
    text(210, 361, 361, 93, "建房后请把房间地址告诉队友。\n仅同机测试使用 127.0.0.1。", 17, MUTED);
    button({210, 468, 310, 52}, "创建房间", Host, 0, true, true);
    line(570, 298, 570, 563, LINE);
    text(630, 302, 420, 42, "加入队友的房间", 24);
    panel({630, 358, 450, 60});
    text(649, 372, 427, 37, room.ip.empty() ? "输入房主 IP 地址" : room.ip + "｜", 22,
         room.ip.empty() ? MUTED : INK);
    buttons.push_back({{630, 358, 450, 60}, Focus, 0, true});
    text(632, 431, 445, 29, "键盘输入数字和小数点，回车加入。", 15, MUTED);
    button({630, 468, 231, 52}, "加入房间", Join, 0, !room.ip.empty(), true);
    button({877, 468, 202, 52}, "清空", Key, 0);
    text(211, 557, 870, 33, room.error, 17, 0x903B29);
    button({210, 611, 211, 50}, "返回主菜单", Back);
    button({435, 611, 217, 50}, "合作竞技场", kOpenLan);
    text(666, 625, 405, 29, "联机进度仅在本局有效", 16, MUTED);
}

inline Box View::partyBox(int seat, int role) {
    return groundedBox(145 + seat * 237, 504, 179, role);
}

inline void View::partyActors(const State &s) {
    const auto &state = room.state;
    for (int seat = 0; seat < 2; ++seat) {
        bool own = state.seat == seat;
        auto p = own ? lan::Partner{s.role, s.hp, s.maxHp, s.block, s.playerPoison, s.energy} : state.mate;
        Box b = partyBox(seat, p.role);
        if (p.hp > 0) {
            if (hitSeat == seat || hitSeat < 0) b.x += int(heroOffset);
            contactShadow(b);
            actorSprite(b, p.role);
            marks.back().actor = own ? -1 : -3;
        } else
            text(b.x + 43, 442, 148, 38, "已倒下", 20, MUTED);
        int x = b.x + b.w / 2 - 105, y = b.y - 96;
        bool turn = seat == state.active && !hideHand;
        if (turn) bevel({x - 3, y - 3, 216, 96}, theme().accent, 8);
        panel({x, y, 210, 90});
        auto label = std::string(seat ? "P2 " : "P1 ") + (p.role ? "雾药师" : "铸盾人") +
                     (own ? " · 你" : " · 队友");
        text(x + 12, y + 9, 188, 26, label, 16, turn ? TEAL : INK);
        bar(x + 12, y + 36, 185, p.hp, p.maxHp, RED);
        text(x + 12, y + 57, 190, 25,
             std::to_string(p.hp) + "/" + std::to_string(p.maxHp) + "   盾 " + std::to_string(p.block) +
                 "   毒 " + std::to_string(p.poison) + "   能 " + std::to_string(p.energy),
             13);
    }
}

inline void View::partyBanner(const State &s) {
    const auto &state = room.state;
    std::string label;
    if (s.phase == Phase::Battle) {
        label = "第 " + std::to_string(s.turn) + " 轮 · ";
        if (hideHand)
            label += "敌人行动";
        else if (room.pending)
            label += "同步中";
        else
            label += state.active == state.seat ? "你的回合" : "队友回合";
    } else if (s.phase == Phase::Map) {
        label = state.waiting ? "等待队友选择" : state.seat ? "等待房主选路" : "请选择路线";
    } else {
        label = state.seat ? "P2 · 队员" : "P1 · 房主";
    }
    panel({498, 12, 246, 49});
    text(514, 24, 218, 31, label, 18, GOLD);
}
