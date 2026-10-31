#pragma once
// Minimal non-blocking TCP sockets (Winsock or BSD), shared by online play and
// the relay server. Nothing here knows about the game.
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace fx::sock {

#ifdef _WIN32
using Handle = uintptr_t;
#else
using Handle = int;
#endif
inline constexpr Handle kInvalid = static_cast<Handle>(-1);

bool startup();
void close(Handle h);

// Listening socket on every interface; kInvalid on error (see last_error()).
Handle listen_tcp(uint16_t port);
// A pending connection, or kInvalid if there is none yet.
Handle accept_tcp(Handle listener, std::string* peer = nullptr);
// Starts connecting to host:port; finish with connect_state().
Handle connect_tcp(const std::string& host, uint16_t port);
// 1 connected, 0 still connecting, -1 failed.
int connect_state(Handle h);

// Send/receive what the socket takes or has right now: bytes moved, 0 if it
// would block, -1 when the connection is closed or broken.
int send_some(Handle h, const uint8_t* data, size_t size);
int recv_some(Handle h, uint8_t* data, size_t size);
// Waits until one of `handles` has data or `ms` pass.
void wait_readable(const std::vector<Handle>& handles, int ms);

// IPv4 addresses of this machine's network interfaces (no loopback; on
// Windows only those with a gateway, when there are any).
std::vector<std::string> local_addresses();
std::string last_error();

// A connection carrying length-prefixed messages: [u32 size][u8 type][payload].
// Before switching to messages it can also read text lines (the relay
// server's greeting).
class Link {
public:
    Link() = default;
    explicit Link(Handle h) : h_(h) {}
    ~Link();
    Link(Link&& o) noexcept;
    Link& operator=(Link&& o) noexcept;
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    bool open() const { return h_ != kInvalid && !broken_; }
    Handle handle() const { return h_; }
    void reset();

    void send(uint8_t type, const std::vector<uint8_t>& payload);
    void send_line(const std::string& line);  // adds '\n'
    // Moves queued bytes both ways. Returns false once the connection is gone.
    bool pump();
    // Only sends what is queued.
    bool flush();
    bool next_message(uint8_t& type, std::vector<uint8_t>& payload);
    bool next_line(std::string& line);
    bool has_pending_output() const { return !out_.empty(); }
    size_t buffered() const { return in_.size(); }  // received, not read yet
    // Raw bytes, for the relay server, which forwards without looking.
    std::vector<uint8_t> take_input() { return std::exchange(in_, {}); }
    void send_raw(const std::vector<uint8_t>& bytes) { out_.insert(out_.end(), bytes.begin(), bytes.end()); }

private:
    Handle h_ = kInvalid;
    bool broken_ = false;
    std::vector<uint8_t> in_, out_;
};

}  // namespace fx::sock
