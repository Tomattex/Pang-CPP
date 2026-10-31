#include "engine/socket.hpp"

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

Handle listen_tcp(uint16_t port) {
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
    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || ::listen(s, 4) != 0) {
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
    : h_(std::exchange(o.h_, kInvalid)), broken_(o.broken_), in_(std::move(o.in_)), out_(std::move(o.out_)) {}

Link& Link::operator=(Link&& o) noexcept {
    if (this != &o) {
        reset();
        h_ = std::exchange(o.h_, kInvalid);
        broken_ = o.broken_;
        in_ = std::move(o.in_);
        out_ = std::move(o.out_);
    }
    return *this;
}

void Link::reset() {
    close(h_);
    h_ = kInvalid;
    broken_ = false;
    in_.clear();
    out_.clear();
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
    while (!out_.empty()) {
        const int n = send_some(h_, out_.data(), out_.size());
        if (n < 0) {
            broken_ = true;
            return false;
        }
        if (n == 0) break;
        out_.erase(out_.begin(), out_.begin() + n);
    }
    return true;
}

bool Link::pump() {
    if (!flush()) return false;
    uint8_t buf[16384];
    for (;;) {
        const int n = recv_some(h_, buf, sizeof buf);
        if (n < 0) {
            broken_ = true;
            return false;
        }
        if (n == 0) break;
        in_.insert(in_.end(), buf, buf + n);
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
