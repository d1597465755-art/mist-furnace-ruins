#pragma once
#include "Link.hpp"
namespace ember::lan {
enum class Screen { Off, Setup, Connecting, Lobby, Playing };
enum ButtonId { Open = 200, Host, Join, Back, Key, Ready, Again, Quit, Focus };
struct Room {
    Screen screen = Screen::Off;
    Snapshot state;
    std::string ip, address, error;
    bool pending = false;
    bool online() const { return screen != Screen::Off; }
    bool playing() const { return screen == Screen::Playing; }
    bool canPlay() const { return !online() || (playing() && !pending && state.seat == state.active); }
    bool canRoute() const {
        return !online() || (playing() && !pending && !state.waiting && state.seat == 0);
    }
};
} // namespace ember::lan
