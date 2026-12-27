#pragma once

#ifdef _WIN32
#include <winsock2.h>
#endif

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ember::lan::tcp {

#ifdef _WIN32
using Handle = SOCKET;
constexpr Handle kInvalidHandle = INVALID_SOCKET;
#else
using Handle = int;
constexpr Handle kInvalidHandle = -1;
#endif

class Socket {
  public:
    explicit Socket(Handle handle) : handle_(handle) {}
    ~Socket();
    Socket(Socket &&other) noexcept;
    Socket &operator=(Socket &&other) noexcept;

    [[nodiscard]] Handle get() const { return handle_; }

  private:
    Handle handle_;
};

class Channel {
  public:
    Channel(Socket socket, bool connecting);
    static Channel connect(const std::string &ipv4, std::uint16_t port);

    void queue(std::string_view payload);
    std::vector<std::string> poll();
    [[nodiscard]] bool peerClosed() const { return peerClosed_; }

  private:
    Socket socket_;
    bool connecting_;
    bool peerClosed_ = false;
    std::string input_;
    std::string output_;
};

class Listener {
  public:
    explicit Listener(std::uint16_t port);
    [[nodiscard]] std::uint16_t port() const { return port_; }
    std::optional<Channel> acceptOne();

  private:
    Socket socket_;
    std::uint16_t port_ = 0;
};

} // namespace ember::lan::tcp
