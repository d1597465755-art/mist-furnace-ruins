#pragma once
#include "Party.hpp"
#include <stdexcept>
#include <system_error>

namespace ember::lan {
struct JoinError : std::runtime_error { using std::runtime_error::runtime_error; };
inline std::string joinMessage(const std::exception &ex) {
    if (dynamic_cast<const JoinError *>(&ex)) return ex.what();
    if (const auto *err = dynamic_cast<const std::system_error *>(&ex)) {
        const auto code = err->code();
        if (code == std::errc::connection_refused || code.value() == 10061)
            return "连接被拒绝。请确认房主已创建双人远征房间，且 IP 正确。";
        return "无法连接房主（错误 " + std::to_string(code.value()) + "）。请检查网络互访和 TCP 42760。";
    }
    return "房间已关闭、已满或版本不匹配。请确认两人使用同一版本和模式。";
}
// Non-blocking. Only the main loop touches the session or TCP channels.
class Link {
    struct Impl;
    std::unique_ptr<Impl> impl_;

  public:
    Link();
    ~Link();
    void host(uint16_t requested = port);
    void join(const std::string &address, uint16_t requested = port);
    uint16_t boundPort() const;
    void close();
    void poll();
    std::optional<Snapshot> next();
    bool submit(const Request &a);
    bool pending() const;
    std::string address() const;
};
} // namespace ember::lan
