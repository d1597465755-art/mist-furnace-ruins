#pragma once
#include "Bot.hpp"
#include <cstdlib>
#include <set>
#include <iostream>

// Opt-in QA driver. This header is excluded from release builds.
struct CocosSmoke {
    std::string seat = std::getenv("EMBER_TEST_SEAT") ? std::getenv("EMBER_TEST_SEAT") : "";
    std::string dir = std::getenv("EMBER_TEST_DIR") ? std::getenv("EMBER_TEST_DIR") : "";
    bool guest = seat == "guest";
    std::set<std::string> images;
    bool capturing = false, finished = false;
    int frames = 0, endCount = 0;
    std::string last;
    bool step(ember::Session &ui) {
        using namespace ember;
        using namespace ember::lan;
        if (seat.empty() || finished) return false;
        if (++frames > 4500) {
            std::cerr << "timeout\n";
            finished = true;
            cocos2d::Director::getInstance()->end();
            return false;
        }
        auto &room = ui.view.room;
        const auto &s = ui.game.s;
        const auto &v = room.state;
        ui.quickAnimations = true;
        ui.soundEnabled = false;
        auto shot = [&](std::string name) {
            if (dir.empty() || !images.insert(name).second) return false;
            capturing = true;
            cocos2d::utils::captureScreen(
                [this](bool ok, const std::string &) {
                    if (!ok) std::cerr << "capture failed\n";
                    capturing = false;
                },
                dir + "/" + seat + "-" + name + ".png");
            return true;
        };
        if (capturing || frames < 6) return false;
        if (room.screen == Screen::Off) {
            if (shot("menu")) return false;
            return ui.click(640, 475);
        }
        if (room.screen == Screen::Setup) {
            if (!room.error.empty()) {
                std::cerr << room.error << std::endl;
                finished = true;
                cocos2d::Director::getInstance()->end();
                return false;
            }
            if (shot("setup")) return false;
            if (guest) {
                std::string address =
                    std::getenv("EMBER_TEST_ADDRESS") ? std::getenv("EMBER_TEST_ADDRESS") : "127.0.0.1";
                for (char c : address)
                    ui.inputAddress(c);
                return ui.click(722, 490);
            }
            return ui.click(317, 490);
        }
        if (room.pending || room.screen == Screen::Connecting) return false;
        if (room.screen == Screen::Lobby) {
            if (!v.connected) return false;
            if (shot("room")) return false;
            return !v.ready && ui.click(977, 643);
        }
        std::string key = std::to_string(s.stage) + " phase " + std::to_string(int(s.phase));
        if (last != key) {
            last = key;
            std::cerr << seat << " " << key << " HP " << s.hp << " turns " << s.totalTurns << std::endl;
        }
        if (ui.dragged >= 0) return ui.pointerUp(ui.pointerX, ui.pointerY);
        if (ui.animating()) {
            if (ui.view.hideHand) shot("attack");
            return false;
        }
        if (s.phase == Phase::Victory || s.phase == Phase::Defeat) {
            if (shot("result")) return false;
            std::ofstream(std::filesystem::u8path(dir)/(seat+"-result.txt"))
                << (s.phase==Phase::Victory?"victory":"defeat") << " stage=" << s.stage << " turns=" << s.totalTurns;
            if (++endCount >= 35) {
                finished = true;
                cocos2d::Director::getInstance()->end();
            }
            return false;
        }
        if (s.phase == Phase::Map) {
            if (shot("map" + std::to_string(s.stage)) || !room.canRoute()) return false;
            int path[] = {0,1,3,8,10,13,15,18,20,22};
            for (auto &n : RouteMap::nodes())
                if (n.layer == s.stage && n.id == path[s.stage]) return ui.click(n.x, n.y);
            return false;
        }
        if (s.phase == Phase::Battle) {
            if (shot("battle" + std::to_string(s.stage) + "-p" + std::to_string(v.active)) ||
                !room.canPlay())
                return false;
        } else if (shot("phase" + std::to_string(int(s.phase))))
            return false;
        auto projection = v;
        projection.self = s;
        auto a = bot::choose(projection);
        switch (a.op) {
        case Op::End:
            return ui.click(1170, 710);
        case Op::Play: {
            if(choiceCard(s.hand[a.value].id))
                return ui.action(int(Command::SelectCard),a.value) && ui.action(int(Command::Choose),a.target);
            auto pose = View::basePose(a.value, int(s.hand.size()));
            int x = int(pose.x), y = int(pose.y);
            // Use real hit testing for dragging, including translucent cards.
            if (a.target >= 0 && ui.view.handHit(x, y) == a.value) {
                auto b = View::foeBox(a.target, int(s.enemies.size()), s.enemies[a.target].kind);
                int tx = b.x + b.w / 2, ty = b.y + 70;
                ui.pointerDown(x, y);
                ui.pointerMove(tx, ty);
                if (shot("drag")) return true;
                return ui.pointerUp(tx, ty);
            }
            if (!ui.action(int(Command::SelectCard), a.value)) return false;
            return a.target < 0 || ui.action(int(Command::Target), a.target);
        }
        case Op::Event:return ui.action(int(Command::EventChoice),a.value);
        case Op::Heal:
            return ui.click(620, 669);
        case Op::Buy:
            return ui.action(int(Command::Buy), a.value);
        case Op::Leave:
            return ui.click(1060, 680);
        case Op::Reward:
            return ui.action(int(Command::Reward), a.value);
        default:
            return false;
        }
    }
};
