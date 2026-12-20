#include "engine/socket.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
// clang-format off: winsock2.h must come before the other two.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
// clang-format on
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace fx::sock {

namespace {

#ifdef _WIN32
bool would_block() { return WSAGetLastError() == WSAEWOULDBLOCK; }
bool in_progress() {
    const int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
void set_nonblocking(Handle h) {
    u_long on = 1;
    ioctlsocket(static_cast<SOCKET>(h), FIONBIO, &on);
}
#else
bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK; }
bool in_progress() { return errno == EINPROGRESS; }
void set_nonblocking(Handle h) { fcntl(h, F_SETFL, fcntl(h, F_GETFL, 0) | O_NONBLOCK); }
#endif

void set_nodelay(Handle h) {
    int on = 1;
    setsockopt(static_cast<decltype(socket(0, 0, 0))>(h), IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on),
               sizeof on);
}

std::string g_error;
bool g_accept_failed = false;

void put_u32(std::vector<uint8_t>& v, uint32_t x) {
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i)));
}

}  // namespace

bool startup() {
#ifdef _WIN32
    static bool done = false;
    if (done) return true;
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        g_error = "WSAStartup";
        return false;
    }
    done = true;
#endif
    return true;
}

void close(Handle h) {
    if (h == kInvalid) return;
#ifdef _WIN32
    closesocket(static_cast<SOCKET>(h));
#else
    ::close(h);
#endif
}

std::string last_error() { return g_error; }
bool accept_failed() { return g_accept_failed; }

Handle listen_tcp(uint16_t port, int backlog) {
    if (!startup()) return kInvalid;
    const auto s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    const Handle h = static_cast<Handle>(s);
    if (h == kInvalid) {
        g_error = "socket()";
        return kInvalid;
    }
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof on);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || ::listen(s, backlog > 0 ? backlog : SOMAXCONN) != 0) {
        g_error = "port " + std::to_string(port) + " in use";
        close(h);
        return kInvalid;
    }
    set_nonblocking(h);
    return h;
}

Handle accept_tcp(Handle listener, std::string* peer) {
    sockaddr_in addr{};
#ifdef _WIN32
    int len = sizeof addr;
#else
    socklen_t len = sizeof addr;
#endif
    const auto s = accept(static_cast<decltype(socket(0, 0, 0))>(listener), reinterpret_cast<sockaddr*>(&addr), &len);
    const Handle h = static_cast<Handle>(s);
    g_accept_failed = h == kInvalid && !would_block();
    if (h == kInvalid) return kInvalid;
    set_nonblocking(h);
    set_nodelay(h);
    if (peer) {
        char buf[64] = {};
        inet_ntop(AF_INET, &addr.sin_addr, buf, sizeof buf);
        *peer = buf;
    }
    return h;
}

Handle connect_tcp(const std::string& host, uint16_t port) {
    if (!startup()) return kInvalid;
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res) {
        g_error = "unknown host " + host;
        return kInvalid;
    }
    const auto s = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    const Handle h = static_cast<Handle>(s);
    if (h == kInvalid) {
        freeaddrinfo(res);
        g_error = "socket()";
        return kInvalid;
    }
    set_nonblocking(h);
    set_nodelay(h);
    const int r = connect(s, res->ai_addr, static_cast<int>(res->ai_addrlen));
    freeaddrinfo(res);
    if (r != 0 && !in_progress()) {
        g_error = "connect()";
        close(h);
        return kInvalid;
    }
    return h;
}

int connect_state(Handle h) {
    const auto s = static_cast<decltype(socket(0, 0, 0))>(h);
    fd_set wr, ex;
    FD_ZERO(&wr);
    FD_ZERO(&ex);
    FD_SET(s, &wr);
    FD_SET(s, &ex);
    timeval tv{0, 0};
    if (select(static_cast<int>(s + 1), nullptr, &wr, &ex, &tv) <= 0) return 0;
    int err = 0;
#ifdef _WIN32
    int len = sizeof err;
#else
    socklen_t len = sizeof err;
#endif
    getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&err), &len);
    if (FD_ISSET(s, &ex) || err != 0) {
        g_error = "connection refused";
        return -1;
    }
    return 1;
}

int send_some(Handle h, const uint8_t* data, size_t size) {
    if (size == 0) return 0;
#ifdef _WIN32
    const int n = ::send(static_cast<SOCKET>(h), reinterpret_cast<const char*>(data), static_cast<int>(size), 0);
#else
    const auto n = ::send(h, data, size, MSG_NOSIGNAL);
#endif
    if (n < 0) return would_block() ? 0 : -1;
    return static_cast<int>(n);
}

int recv_some(Handle h, uint8_t* data, size_t size) {
#ifdef _WIN32
    const int n = ::recv(static_cast<SOCKET>(h), reinterpret_cast<char*>(data), static_cast<int>(size), 0);
#else
    const auto n = ::recv(h, data, size, 0);
#endif
    if (n == 0) return -1;  // orderly close
    if (n < 0) return would_block() ? 0 : -1;
    return static_cast<int>(n);
}

void wait_readable(const std::vector<Handle>& handles, int ms) {
    fd_set rd;
    FD_ZERO(&rd);
    int top = 0;
    for (Handle h : handles) {
        if (h == kInvalid) continue;
        const auto s = static_cast<decltype(socket(0, 0, 0))>(h);
        FD_SET(s, &rd);
        if (static_cast<int>(s) + 1 > top) top = static_cast<int>(s) + 1;
    }
#ifdef _WIN32
    if (rd.fd_count == 0) {  // Winsock's select() fails at once with nothing to watch
        Sleep(static_cast<DWORD>(ms));
        return;
    }
#endif
    timeval tv{ms / 1000, (ms % 1000) * 1000};
    select(top, &rd, nullptr, nullptr, &tv);
}

void poll(std::vector<Watch>& watches, int ms) {
#ifdef _WIN32
    std::vector<WSAPOLLFD> fds(watches.size());
#else
    std::vector<pollfd> fds(watches.size());
#endif
    for (size_t i = 0; i < watches.size(); ++i) {
        fds[i].fd = static_cast<decltype(fds[i].fd)>(watches[i].h);
        fds[i].events = static_cast<short>((watches[i].read ? POLLIN : 0) | (watches[i].write ? POLLOUT : 0));
        fds[i].revents = 0;
    }
#ifdef _WIN32
    if (fds.empty()) {
        Sleep(static_cast<DWORD>(ms));
        return;
    }
    WSAPoll(fds.data(), static_cast<ULONG>(fds.size()), ms);
#else
    ::poll(fds.data(), static_cast<nfds_t>(fds.size()), ms);
#endif
    for (size_t i = 0; i < watches.size(); ++i) {
        watches[i].readable = (fds[i].revents & (POLLIN | POLLHUP)) != 0;
        watches[i].writable = (fds[i].revents & POLLOUT) != 0;
        watches[i].failed = (fds[i].revents & (POLLERR | POLLNVAL)) != 0;
    }
}

Handle open_udp(uint16_t port) {
    if (!startup()) return kInvalid;
    const auto s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const Handle h = static_cast<Handle>(s);
    if (h == kInvalid) {
        g_error = "socket()";
        return kInvalid;
    }
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(port);
    if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) {
        g_error = "bind()";
        close(h);
        return kInvalid;
    }
    set_nonblocking(h);
    return h;
}

bool resolve_udp(const std::string& host, uint16_t port, UdpAddress& out) {
    if (!startup()) return false;
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) return false;
    out.host = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr.s_addr;
    out.port = htons(port);
    freeaddrinfo(res);
    return true;
}

bool send_udp(Handle h, const UdpAddress& to, const uint8_t* data, size_t size) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = to.host;
    a.sin_port = to.port;
#ifdef _WIN32
    const int n = ::sendto(static_cast<SOCKET>(h), reinterpret_cast<const char*>(data), static_cast<int>(size), 0,
                           reinterpret_cast<sockaddr*>(&a), sizeof a);
#else
    const auto n = ::sendto(h, data, size, 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
#endif
    return n >= 0;
}

int recv_udp(Handle h, uint8_t* data, size_t size, UdpAddress& from) {
    sockaddr_in a{};
    socklen_t len = sizeof a;
#ifdef _WIN32
    int n = ::recvfrom(static_cast<SOCKET>(h), reinterpret_cast<char*>(data), static_cast<int>(size), 0,
                       reinterpret_cast<sockaddr*>(&a), &len);
    if (n < 0 && WSAGetLastError() == WSAEMSGSIZE) n = static_cast<int>(size);  // longer than the buffer: cut
#else
    const auto n = ::recvfrom(h, data, size, MSG_TRUNC, reinterpret_cast<sockaddr*>(&a), &len);
#endif
    if (n < 0) return would_block() ? 0 : -1;
    from.host = a.sin_addr.s_addr;
    from.port = a.sin_port;
    return static_cast<int>(std::min<size_t>(static_cast<size_t>(n), size));
}

std::vector<std::string> local_addresses() {
    std::vector<std::string> out;
#ifdef _WIN32
    constexpr ULONG kFlags =
        GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS;
    ULONG size = 16384;
    std::vector<uint8_t> buf;
    ULONG r = ERROR_BUFFER_OVERFLOW;
    for (int tries = 0; tries < 3 && r == ERROR_BUFFER_OVERFLOW; ++tries) {
        buf.resize(size);
        r = GetAdaptersAddresses(AF_INET, kFlags, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()), &size);
    }
    if (r != NO_ERROR) return out;
    // Adapters with a gateway first: the others are usually virtual machines'
    // networks, which the other player cannot reach.
    std::vector<std::string> without_gateway;
    for (auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()); a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            char text[64] = {};
            const auto* sin = reinterpret_cast<const sockaddr_in*>(u->Address.lpSockaddr);
            inet_ntop(AF_INET, &sin->sin_addr, text, sizeof text);
            if (std::strncmp(text, "169.254.", 8) == 0) continue;
            (a->FirstGatewayAddress ? out : without_gateway).emplace_back(text);
        }
    }
    if (out.empty()) out = std::move(without_gateway);
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return out;
    for (ifaddrs* a = list; a; a = a->ifa_next) {
        if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
        char text[64] = {};
        inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(a->ifa_addr)->sin_addr, text, sizeof text);
        if (std::strncmp(text, "127.", 4) != 0 && std::strncmp(text, "169.254.", 8) != 0) out.emplace_back(text);
    }
    freeifaddrs(list);
#endif
    return out;
}

// --- Link ------------------------------------------------------------------------------------

Link::~Link() { reset(); }

Link::Link(Link&& o) noexcept
    : h_(std::exchange(o.h_, kInvalid)),
      broken_(o.broken_),
      in_(std::move(o.in_)),
      out_(std::move(o.out_)),
      sent_(std::exchange(o.sent_, 0)) {}

Link& Link::operator=(Link&& o) noexcept {
    if (this != &o) {
        reset();
        h_ = std::exchange(o.h_, kInvalid);
        broken_ = o.broken_;
        in_ = std::move(o.in_);
        out_ = std::move(o.out_);
        sent_ = std::exchange(o.sent_, 0);
    }
    return *this;
}

void Link::reset() {
    close(h_);
    h_ = kInvalid;
    broken_ = false;
    in_.clear();
    out_.clear();
    sent_ = 0;
}

void Link::send(uint8_t type, const std::vector<uint8_t>& payload) {
    put_u32(out_, static_cast<uint32_t>(payload.size() + 1));
    out_.push_back(type);
    out_.insert(out_.end(), payload.begin(), payload.end());
}

void Link::send_line(const std::string& line) {
    out_.insert(out_.end(), line.begin(), line.end());
    out_.push_back('\n');
}

bool Link::flush() {
    if (!open()) return false;
    while (sent_ < out_.size()) {
        const int n = send_some(h_, out_.data() + sent_, out_.size() - sent_);
        if (n < 0) {
            broken_ = true;
            return false;
        }
        if (n == 0) break;
        sent_ += static_cast<size_t>(n);
    }
    if (sent_ == out_.size()) {
        out_.clear();
        sent_ = 0;
        if (out_.capacity() > (1u << 20)) out_.shrink_to_fit();  // after a large message
    } else if (sent_ > 65536 && sent_ > out_.size() / 2) {
        out_.erase(out_.begin(), out_.begin() + static_cast<std::ptrdiff_t>(sent_));
        sent_ = 0;
    }
    return true;
}

bool Link::pump(size_t max_read) {
    if (!flush()) return false;
    uint8_t buf[16384];
    for (size_t read = 0; read < max_read;) {
        const int n = recv_some(h_, buf, std::min(sizeof buf, max_read - read));
        if (n < 0) {
            broken_ = true;
            return false;
        }
        if (n == 0) break;
        in_.insert(in_.end(), buf, buf + n);
        read += static_cast<size_t>(n);
    }
    return true;
}

bool Link::next_message(uint8_t& type, std::vector<uint8_t>& payload) {
    if (in_.size() < 5) return false;
    const uint32_t size = in_[0] | (in_[1] << 8) | (in_[2] << 16) | (static_cast<uint32_t>(in_[3]) << 24);
    if (size == 0 || size > (64u << 20)) {  // garbage: drop the connection
        broken_ = true;
        return false;
    }
    if (in_.size() < 4 + size) return false;
    type = in_[4];
    payload.assign(in_.begin() + 5, in_.begin() + 4 + size);
    in_.erase(in_.begin(), in_.begin() + 4 + size);
    return true;
}

bool Link::next_line(std::string& line) {
    for (size_t i = 0; i < in_.size(); ++i) {
        if (in_[i] != '\n') continue;
        line.assign(in_.begin(), in_.begin() + i);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        in_.erase(in_.begin(), in_.begin() + i + 1);
        return true;
    }
    return false;
}

}  // namespace fx::sock
