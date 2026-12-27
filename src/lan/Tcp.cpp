#include "Tcp.hpp"

#include "Wire.hpp"

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace ember::lan::tcp {
namespace {

constexpr std::size_t kHeaderSize = 4;
constexpr std::size_t kMaxQueuedBytes = 4 * wire::kMaxPayload;

#ifdef _WIN32
using AddressLength = int;
int socketError() {
    return WSAGetLastError();
}
bool wouldWait(int code) {
    return code == WSAEWOULDBLOCK || code == WSAEINPROGRESS || code == WSAEINTR;
}
void closeSocket(Handle socket) {
    closesocket(socket);
}
#else
using AddressLength = socklen_t;
int socketError() {
    return errno;
}
bool wouldWait(int code) {
    return code == EAGAIN || code == EWOULDBLOCK || code == EINPROGRESS || code == EINTR;
}
void closeSocket(Handle socket) {
    ::close(socket);
}
#endif

std::system_error failure(const std::string &operation, int code = socketError()) {
    return std::system_error(code, std::system_category(), operation);
}

Socket openSocket() {
#ifdef _WIN32
    struct Winsock {
        Winsock() {
            WSADATA startup{};
            const int result = WSAStartup(MAKEWORD(2, 2), &startup);
            if (result != 0) {
                throw failure("Could not initialize Winsock", result);
            }
        }
        ~Winsock() { WSACleanup(); }
    };
    static Winsock winsock;
#endif
    const Handle handle = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (handle == kInvalidHandle) {
        throw failure("Could not open TCP socket");
    }
    return Socket(handle);
}

void makeNonblocking(Handle socket) {
#ifdef _WIN32
    u_long enabled = 1;
    if (ioctlsocket(socket, FIONBIO, &enabled) != 0) {
        throw failure("Could not set socket to nonblocking");
    }
#else
    const int flags = fcntl(socket, F_GETFL, 0);
    if (flags < 0 || fcntl(socket, F_SETFL, flags | O_NONBLOCK) < 0) {
        throw failure("Could not set socket to nonblocking");
    }
#endif
}

void setOption(Handle socket, int level, int option, int enabled) {
    if (setsockopt(socket, level, option, reinterpret_cast<const char *>(&enabled), sizeof(enabled)) != 0) {
        throw failure("Could not configure TCP socket");
    }
}

bool connectionComplete(Handle socket) {
#ifdef _WIN32
    fd_set writable;
    fd_set errors;
    FD_ZERO(&writable);
    FD_ZERO(&errors);
    FD_SET(socket, &writable);
    FD_SET(socket, &errors);
    timeval wait{0, 0};
    const int result = select(0, nullptr, &writable, &errors, &wait);
#else
    pollfd check{socket, POLLOUT, 0};
    const int result = ::poll(&check, 1, 0);
#endif
    if (result < 0 && !wouldWait(socketError())) {
        throw failure("Could not check connection");
    }
    if (result <= 0) {
        return false;
    }
    int error = 0;
    AddressLength size = sizeof(error);
    if (getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &size) != 0) {
        throw failure("Could not inspect connection");
    }
    if (error != 0) {
        throw failure("Could not connect to host", error);
    }
    return true;
}

std::vector<std::string> takeFrames(std::string &input) {
    std::vector<std::string> frames;
    std::size_t offset = 0;
    while (input.size() - offset >= kHeaderSize) {
        std::uint32_t length = 0;
        for (std::size_t i = 0; i < kHeaderSize; ++i) {
            length = (length << 8) | static_cast<unsigned char>(input[offset + i]);
        }
        if (length == 0 || length > wire::kMaxPayload) {
            throw std::runtime_error("Invalid TCP frame length");
        }
        if (input.size() - offset - kHeaderSize < length) {
            break;
        }
        frames.emplace_back(input, offset + kHeaderSize, length);
        offset += kHeaderSize + length;
    }
    input.erase(0, offset);
    return frames;
}

} // namespace

Socket::~Socket() {
    if (handle_ != kInvalidHandle) {
        closeSocket(handle_);
    }
}

Socket::Socket(Socket &&other) noexcept : handle_(std::exchange(other.handle_, kInvalidHandle)) {
}

Socket &Socket::operator=(Socket &&other) noexcept {
    if (this != &other) {
        Socket previous(std::move(other));
        std::swap(handle_, previous.handle_);
    }
    return *this;
}

Channel::Channel(Socket socket, bool connecting) : socket_(std::move(socket)), connecting_(connecting) {
    // Winsock can reject TCP_NODELAY while nonblocking connect is pending.
    if (!connecting_) setOption(socket_.get(), IPPROTO_TCP, TCP_NODELAY, 1);
#ifdef SO_NOSIGPIPE
    setOption(socket_.get(), SOL_SOCKET, SO_NOSIGPIPE, 1);
#endif
}

Channel Channel::connect(const std::string &ipv4, std::uint16_t port) {
    auto socket = openSocket();
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (inet_pton(AF_INET, ipv4.c_str(), &address.sin_addr) != 1 || port == 0) {
        throw std::invalid_argument("Enter a numeric IPv4 address and a port from 1 to 65535");
    }
    makeNonblocking(socket.get());
    const int result =
        ::connect(socket.get(), reinterpret_cast<const sockaddr *>(&address), sizeof(address));
    if (result != 0 && !wouldWait(socketError())) {
        throw failure("Could not connect to host");
    }
    return Channel(std::move(socket), result != 0);
}

void Channel::queue(std::string_view payload) {
    if (payload.empty() || payload.size() > wire::kMaxPayload ||
        output_.size() + kHeaderSize + payload.size() > kMaxQueuedBytes) {
        throw std::runtime_error("The connection's send queue is full");
    }
    const auto length = static_cast<std::uint32_t>(payload.size());
    for (int shift = 24; shift >= 0; shift -= 8) {
        output_.push_back(static_cast<char>((length >> shift) & 0xff));
    }
    output_.append(payload);
}

std::vector<std::string> Channel::poll() {
    if (connecting_) {
        connecting_ = !connectionComplete(socket_.get());
        if (connecting_) {
            return {};
        }
        setOption(socket_.get(), IPPROTO_TCP, TCP_NODELAY, 1);
    }

    std::array<char, 8192> buffer;
    for (int read = 0; read < 8 && !peerClosed_; ++read) {
        const auto received = recv(socket_.get(), buffer.data(), static_cast<int>(buffer.size()), 0);
        if (received > 0) {
            input_.append(buffer.data(), static_cast<std::size_t>(received));
        } else if (received == 0) {
            peerClosed_ = true;
        } else {
            if (!wouldWait(socketError())) {
                throw failure("Lost TCP connection while receiving");
            }
            break;
        }
    }

    auto frames = takeFrames(input_);
    if (!peerClosed_ && !output_.empty()) {
#ifdef MSG_NOSIGNAL
        constexpr int sendFlags = MSG_NOSIGNAL;
#else
        constexpr int sendFlags = 0;
#endif
        const auto count = static_cast<int>(std::min(output_.size(), wire::kMaxPayload));
        const auto sent = send(socket_.get(), output_.data(), count, sendFlags);
        if (sent > 0) {
            output_.erase(0, static_cast<std::size_t>(sent));
        } else if (sent < 0 && !wouldWait(socketError())) {
            throw failure("Lost TCP connection while sending");
        }
    }
    return frames;
}

Listener::Listener(std::uint16_t port) : socket_(openSocket()) {
#ifdef _WIN32
    setOption(socket_.get(), SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
    setOption(socket_.get(), SOL_SOCKET, SO_REUSEADDR, 1);
#endif
    makeNonblocking(socket_.get());
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(socket_.get(), reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0 ||
        listen(socket_.get(), 4) != 0) {
        throw failure("Could not listen on the selected port");
    }
    AddressLength size = sizeof(address);
    if (getsockname(socket_.get(), reinterpret_cast<sockaddr *>(&address), &size) != 0) {
        throw failure("Could not read assigned port");
    }
    port_ = ntohs(address.sin_port);
}

std::optional<Channel> Listener::acceptOne() {
    const auto handle = accept(socket_.get(), nullptr, nullptr);
    if (handle == kInvalidHandle) {
        if (wouldWait(socketError())) {
            return std::nullopt;
        }
        throw failure("Could not accept guest");
    }
    Socket socket(handle);
    makeNonblocking(handle);
    return Channel(std::move(socket), false);
}

} // namespace ember::lan::tcp
