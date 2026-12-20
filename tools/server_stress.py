# Load test for pixpang-server (src/tools/server.cpp): simulated clients doing
# everything a client can do (rooms, games, spectators, ranking scores and their replays),
# plus misbehaving ones, while the server's memory and open handles are sampled. Runs on the same machine as the server: every
# simulated client uses its own 127.x.y.z address, so the per-address limits
# are exercised too.
#
#   python tools/server_stress.py <port> <seconds> <workers> [--pid N] [--report out.csv]
#
# Exits with 1 if a check failed or the server ended with more handles open
# than it started with.
import argparse
import os
import random
import socket
import struct
import sys
import threading
import time
from collections import Counter

ap = argparse.ArgumentParser()
ap.add_argument("port", type=int)
ap.add_argument("seconds", type=float)
ap.add_argument("workers", type=int)
ap.add_argument("--pid", type=int, help="the server's process, to sample its memory and handles")
ap.add_argument("--report", help="CSV with the samples")
args = ap.parse_args()
PORT, SECONDS, WORKERS = args.port, args.seconds, args.workers

lock = threading.Lock()
stats = Counter()
failures = []


def note(key, n=1):
    with lock:
        stats[key] += n


def fail(what):
    with lock:
        failures.append(what)
        stats["FAIL"] += 1


class Line:
    def __init__(self, src, timeout=15):
        self.s = socket.socket()
        self.s.settimeout(timeout)
        self.s.bind((src, 0))
        self.s.connect(("127.0.0.1", PORT))
        self.buf = b""

    def send(self, data):
        self.s.sendall(data if isinstance(data, bytes) else data.encode())

    def line(self):
        while b"\n" not in self.buf:
            d = self.s.recv(65536)
            if not d:
                raise EOFError
            self.buf += d
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode("utf-8", "replace")

    def closed_within(self, seconds):
        self.s.settimeout(seconds)
        try:
            while True:
                d = self.s.recv(65536)
                if not d:
                    return True
        except (socket.timeout, TimeoutError):
            return False
        except OSError:
            return True

    def close(self, abrupt=False):
        if abrupt:  # RST instead of a goodbye
            self.s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, b"\x01\x00\x00\x00\x00\x00\x00\x00")
        self.s.close()


def stream(seed, n):
    return random.Random(seed).randbytes(n)


# Players: a few keys and nicknames shared by every worker, so they meet:
# nicknames taken by another key, players renamed, scores replaced.
KEYS = ["stresskey%02d%s" % (i, "x" * 12) for i in range(20)]
NICKS = ["Jugador%d" % i for i in range(30)] + ["Pepe \u00f1%d" % i for i in range(5)]
COUNTRIES = ["AR", "ES", "mx", "", "ZZZ", "1"]


def identity():
    """The fields a game adds after its nickname: key and country (or none, as older games)."""
    if random.random() < 0.3:
        return ""
    return "\t" + random.choice(KEYS) + "\t" + random.choice(COUNTRIES)


def host_room(src, nick="h"):
    h = Line(src)
    h.send(f"PXSERVER 1 HOST\t{nick}\t2\t5{identity()}\n")
    room = h.line()
    if not room.startswith("ROOM "):
        raise RuntimeError("host got " + room)
    return h, room[5:]


def do_list(src):
    c = Line(src)
    c.send("PXSERVER 1 LIST\n")
    lines = []
    while True:
        try:
            lines.append(c.line())
        except EOFError:
            break
    c.close()
    if not lines or lines[-1] != "END":
        fail("list did not end with END: %r" % lines[-3:])
    note("list")
    return [l.split("\t") for l in lines if l.startswith("GAME\t")]


def do_host_vanish(src):
    h, code = host_room(src)
    time.sleep(random.uniform(0, 2))
    h.close(abrupt=random.random() < 0.5)
    note("host_vanish")


def pair(src_a, src_b, nick_a, nick_b):
    h, code = host_room(src_a, nick_a)
    if random.random() < 0.3:
        if not any(g[1] == code for g in do_list(src_b)):
            fail("room %s missing from the list" % code)
    j = Line(src_b)
    j.send(f"PXSERVER 1 JOIN\t{code}\t{nick_b}{identity()}\n")
    pj, ph = j.line(), h.line()
    if pj != "PEER\t" + nick_a or ph != "PEER\t" + nick_b:
        raise RuntimeError(f"bad PEER lines {pj!r} {ph!r}")
    return h, j


def transfer(a, b, n_ab, n_ba, slow_reader=False):
    seed = random.randrange(1 << 30)
    data_ab, data_ba = stream(seed, n_ab), stream(seed + 1, n_ba)
    got = {}

    def reader(sock, n, key, pre):
        slow = slow_reader and key == "b"
        buf = bytearray(pre)
        sock.s.settimeout(60)
        if slow:
            time.sleep(5)
        while len(buf) < n:
            d = sock.s.recv(4096 if slow else min(65536, n - len(buf)))
            if not d:
                break
            buf += d
            if slow:
                time.sleep(0.001)
        got[key] = bytes(buf)

    rb = threading.Thread(target=reader, args=(b, n_ab, "b", b.buf))
    ra = threading.Thread(target=reader, args=(a, n_ba, "a", a.buf))
    rb.start(), ra.start()

    def writer(sock, data):
        for i in range(0, len(data), 16384):
            sock.s.sendall(data[i:i + 16384])
            if random.random() < 0.05:
                time.sleep(0.01)

    wa = threading.Thread(target=writer, args=(a, data_ab))
    wa.start()
    writer(b, data_ba)
    wa.join(), rb.join(), ra.join()
    if got.get("b") != data_ab or got.get("a") != data_ba:
        fail("relayed bytes differ (%d/%d, %d/%d)" % (len(got.get("b", b"")), n_ab, len(got.get("a", b"")), n_ba))


def do_pair(srcs):
    h, j = pair(srcs[0], srcs[1], "Ana%d" % random.randrange(99), "Bob ñ")
    transfer(h, j, random.randint(1, 2_000_000), random.randint(1, 300_000))
    first, second = (h, j) if random.random() < 0.5 else (j, h)
    goodbye = random.random() < 0.5
    if goodbye:
        first.send(b"bye")
    first.close(abrupt=not goodbye and random.random() < 0.5)
    if goodbye:  # what one sends right before leaving still reaches the other
        try:
            second.s.settimeout(5)
            got = second.buf
            while len(got) < 3:
                d = second.s.recv(16)
                if not d:
                    break
                got += d
            second.buf = b""
            if got != b"bye":
                fail("last bytes before leaving lost (%r)" % got)
        except OSError as e:
            fail("last bytes before leaving lost (%s)" % type(e).__name__)
    if not second.closed_within(5):
        fail("partner not closed after the other left")
    second.close()
    note("pair")


def do_slow_reader(srcs):
    h, j = pair(srcs[0], srcs[1], "fast", "slow")
    transfer(h, j, 8_000_000, 1000, slow_reader=True)
    h.close(), j.close()
    note("slow_reader")


def do_garbage(src):
    c = Line(src)
    c.send(random.randbytes(2000).replace(b"\n", b"x"))
    if not c.closed_within(5):
        fail("garbage not dropped")
    c.close()
    note("garbage")


def do_idle(src):
    c = Line(src)
    if random.random() < 0.5:
        c.send("PXSERVER 1 LI")  # half a line
    if not c.closed_within(14):
        fail("idle connection not dropped")
    c.close()
    note("idle")


def do_join_bad(src):
    c = Line(src)
    c.send("PXSERVER 1 JOIN\tIOIO\tx\n")  # I and O are never in a code
    line = c.line()
    if not line.startswith("ERROR"):
        fail("join to no room got " + line)
    c.close()
    note("join_bad")


def do_waiting_host(src):
    h, code = host_room(src, "wait")
    for _ in range(random.randint(1, 4)):
        time.sleep(1)
        h.send("PING\n")
    h.close()
    note("waiting_host")


def do_too_many(src):
    # More connections than one address may have: the extra ones are closed at once.
    socks = []
    for _ in range(22):  # the server takes 16 from one address
        try:
            socks.append(Line(src, timeout=3))
        except OSError:
            pass
    dropped = 0
    for c in socks:
        try:
            c.send("PXSERVER 1 LIST\n")
            c.line()
        except (EOFError, OSError):
            dropped += 1
    for c in socks:
        c.close()
    if dropped < 4:
        fail("per-address limit not applied (%d dropped)" % dropped)
    note("too_many")


# --- Spectators ------------------------------------------------------------------------------

def live_game(src, nick="vivo"):
    h = Line(src)
    h.send(f"PXSERVER 1 LIVE\t{nick}\totro\t1\t0\n")
    room = h.line()
    if not room.startswith("ROOM "):
        raise RuntimeError("live host got " + room)
    return h, room[5:]


def do_spectate(srcs):
    # The host lists its game; a spectator asks to watch; the host opens a feed for it,
    # and what the feed sends reaches the spectator.
    h, code = live_game(srcs[0])
    if random.random() < 0.3:
        if not any(g[0] == "PLAYING" and g[1] == code for g in (l.split("\t") for l in list_lines(srcs[1]))):
            fail("live game %s missing from the list" % code)
    v = Line(srcs[1])
    v.send(f"PXSERVER 1 WATCH\t{code}\tmiron\n")
    viewer = h.line().split("\t")
    if viewer[0] != "VIEWER" or len(viewer) < 3 or viewer[2] != "miron":
        fail("live host got %r" % viewer)
        return h.close(), v.close()
    if random.random() < 0.15:  # the host never opens the feed: the spectator is let go
        if not v.closed_within(25):
            fail("spectator without a feed not closed")
        h.close(), v.close()
        return note("spectate_nofeed")
    f = Line(srcs[0])
    f.send(f"PXSERVER 1 FEED\t{viewer[1]}\n")
    if f.line() != "PEER\tmiron" or v.line() != "PEER\tvivo":
        fail("bad PEER lines for a feed")
    data = random.randbytes(random.randint(1, 500_000))
    f.send(data)
    got = bytearray(v.buf)
    v.s.settimeout(30)
    while len(got) < len(data):
        d = v.s.recv(65536)
        if not d:
            break
        got += d
    if bytes(got) != data:
        fail("feed bytes differ (%d/%d)" % (len(got), len(data)))
    for c in random.sample([f, v, h], 3):
        c.close(abrupt=random.random() < 0.3)
    note("spectate")


def do_spectate_gone(srcs):
    # The game ends while a spectator waits for its feed: it gets ERROR room.
    h, code = live_game(srcs[0])
    v = Line(srcs[1])
    v.send(f"PXSERVER 1 WATCH\t{code}\tx\n")
    h.line()
    h.close(abrupt=random.random() < 0.5)
    try:
        got = v.line()
        if not got.startswith("ERROR"):
            fail("spectator of a gone game got " + got)
    except EOFError:
        pass
    v.close()
    note("spectate_gone")


def do_watch_bad(src):
    c = Line(src)
    c.send(random.choice(("PXSERVER 1 WATCH\tIOIO\tx\n", "PXSERVER 1 FEED\tNOPENOPE\n")))
    if not c.line().startswith("ERROR"):
        fail("watch or feed of nothing not refused")
    c.close()
    note("watch_bad")


def list_lines(src):
    c = Line(src)
    c.send("PXSERVER 1 LIST\n")
    lines = read_all_lines(c)
    c.close()
    return lines


# --- Ranking ---------------------------------------------------------------------------------

def pstr(text):
    b = text.encode()
    return struct.pack("<I", len(b)) + b


def replay_bytes(nick, mode, points, player, body):
    """A replay as engine/replay.cpp writes it: header, then (here) random bytes."""
    pts = (points, 0) if player == 0 else (0, points)
    head = struct.pack("<IH", 0x50525850, 1) + pstr("stress") + struct.pack("<qiii", 0, mode, 3, 3)
    head += pstr(nick if player == 0 else "otro") + pstr(nick if player == 1 else "otro")
    head += struct.pack("<iii", pts[0], pts[1], 90)
    return head + random.randbytes(body)


def read_all_lines(c):
    lines = []
    while True:
        try:
            lines.append(c.line())
        except EOFError:
            return lines


def do_score(src):
    player, mode = random.randint(0, 1), random.choice((1, 2, 3))
    points = random.randint(1, 1_000_000)
    data = replay_bytes("Pepe ñ%d" % random.randrange(99), mode, points, player, random.randint(100, 300_000))
    mismatch = random.random() < 0.1  # the header says other points than the line
    c = Line(src, timeout=30)
    c.send(f"PXSERVER 1 SCORE\t{player}\t{mode}\t{points + (1 if mismatch else 0)}\t{len(data)}\n")
    answer = c.line()
    if answer == "NO" or answer == "ERROR busy":
        note("score_no")
        return c.close()
    if answer != "SEND":
        fail("score got " + answer)
        return c.close()
    if random.random() < 0.1:  # leaves halfway through
        c.send(data[: len(data) // 2])
        c.close(abrupt=random.random() < 0.5)
        return note("score_vanish")
    for i in range(0, len(data), 65536):
        c.send(data[i:i + 65536])
    result = c.line()
    if mismatch:
        if not result.startswith("ERROR"):
            fail("mismatched score got " + result)
    elif not (result.startswith("RANK ") or result == "NO"):
        fail("score upload got " + result)
    c.close()
    note("score")


def do_score_keyed(src):
    """A score as games with a key send it: one player is in the ranking once."""
    player, mode = random.randint(0, 1), random.choice((1, 2, 3))
    points = random.randint(1, 1_000_000)
    nick, key = random.choice(NICKS), random.choice(KEYS)
    data = replay_bytes(nick, mode, points, player, random.randint(100, 100_000))
    c = Line(src, timeout=30)
    c.send(f"PXSERVER 1 SCORE\t{player}\t{mode}\t{points}\t{len(data)}\t{nick}\t{key}\t"
           f"{random.choice(COUNTRIES)}\t{random.randint(0, 80)}\t{random.randint(0, 5000)}\n")
    answer = c.line()
    if answer in ("NO", "ERROR busy"):
        note("score_keyed_no")
        return c.close()
    if answer != "SEND":
        fail("keyed score got " + answer)
        return c.close()
    for i in range(0, len(data), 65536):
        c.send(data[i:i + 65536])
    result = c.line()
    if not (result.startswith("RANK ") or result == "NO"):
        fail("keyed score upload got " + result)
    c.close()
    note("score_keyed")


def do_nick(src):
    c = Line(src)
    c.send(f"PXSERVER 1 NICK\t{random.choice(NICKS)}\t{random.choice(KEYS)}\t{random.choice(COUNTRIES)}\n")
    got = c.line()
    c.close()
    if got not in ("OK", "TAKEN"):
        return fail("nick got " + got)
    note("nick_" + got.lower())


def do_profile(src):
    c = Line(src)
    c.send(f"PXSERVER 1 PROFILE\t{random.choice(NICKS + ['nadie'])}\n")
    lines = read_all_lines(c)
    c.close()
    if lines == ["ERROR player"]:
        return note("profile_none")
    if not lines or lines[-1] != "END" or not lines[0].startswith("PLAYER\t") or len(lines[0].split("\t")) != 8:
        return fail("bad profile %r" % lines[:3])
    for l in lines[1:-1]:
        f = l.split("\t")
        if f[0] == "LOGROS" and len(f) == 2 and f[1].isdigit():
            continue
        if f[0] != "BEST" or len(f) != 7 or f[1] not in ("1", "2", "3"):
            return fail("bad profile line %r" % l)
    note("profile")


def do_score_bad(src):
    c = Line(src)
    line = random.choice(("PXSERVER 1 SCORE\t0\t0\t10\t100\n", "PXSERVER 1 SCORE\t2\t1\t10\t100\n",
                          "PXSERVER 1 SCORE\t0\t1\t10\t999999999\n", "PXSERVER 1 SCORE\t0\t1\t-5\t100\n",
                          "PXSERVER 1 REPLAY\tNOPE\n", "PXSERVER 1 SCORE\t0\n"))
    c.send(line)
    try:
        got = c.line()
        if not got.startswith("ERROR"):
            fail("bad ranking request %r got %s" % (line, got))
    except EOFError:
        pass  # a line the server does not take is closed
    c.close()
    note("score_bad")


def do_ranking(src):
    mode = random.choice((1, 2, 3))
    c = Line(src)
    c.send(f"PXSERVER 1 RANKING\t{mode}\n")
    lines = read_all_lines(c)
    c.close()
    if not lines or lines[-1] != "END":
        return fail("ranking did not end with END: %r" % lines[-3:])
    scores = [l.split("\t") for l in lines[:-1]]
    if len(scores) > 10 or any(len(f) != 9 or f[0] != "SCORE" for f in scores):
        return fail("bad ranking lines %r" % lines[:3])
    nicks = [f[2].lower() for f in scores]
    if len(set(nicks)) != len(nicks):  # each player (or nickname) once
        fail("a nickname twice in the ranking %r" % nicks)
    points = [int(f[3]) for f in scores]
    if points != sorted(points, reverse=True):
        fail("ranking out of order %r" % points)
    note("ranking")
    if scores and random.random() < 0.5:
        do_download(src, random.choice(scores)[1])


def do_download(src, score_id):
    c = Line(src, timeout=30)
    c.send(f"PXSERVER 1 REPLAY\t{score_id}\n")
    head = c.line()
    if head.startswith("ERROR"):  # pushed out of the top meanwhile, or the server is busy
        note("download_gone")
        return c.close()
    f = head.split("\t")
    if f[0] != "DATA":
        fail("replay got " + head)
        return c.close()
    size, buf = int(f[1]), bytearray(c.buf)
    while len(buf) < size:
        d = c.s.recv(65536)
        if not d:
            break
        buf += d
    c.close()
    if len(buf) != size or buf[:4] != b"PXRP":
        return fail("replay download %d/%d bytes" % (len(buf), size))
    note("download")


SCENARIOS = [(do_list, 1), (do_host_vanish, 1), (do_pair, 2), (do_slow_reader, 2), (do_garbage, 1), (do_idle, 1),
             (do_join_bad, 1), (do_waiting_host, 1), (do_too_many, 1), (do_score, 1), (do_score_bad, 1),
             (do_ranking, 1), (do_spectate, 2), (do_spectate_gone, 2), (do_watch_bad, 1), (do_score_keyed, 1),
             (do_nick, 1), (do_profile, 1)]
WEIGHTS = [6, 4, 6, 1, 2, 1, 2, 2, 1, 4, 1, 3, 4, 1, 1, 4, 2, 2]


def worker(n):
    deadline = time.time() + SECONDS
    base = 1 + n * 3
    while time.time() < deadline:
        fn, k = random.choices(SCENARIOS, WEIGHTS)[0]
        srcs = ["127.%d.%d.%d" % (10 + (base + i) // 60000, ((base + i) // 250) % 240, (base + i) % 250 + 1) for i in range(3)]
        try:
            fn(srcs if k == 2 else srcs[2])
        except Exception as e:  # a connection the server refused counts too, but is reported
            note("exception:" + type(e).__name__)


# --- The server's memory (KB) and open handles -------------------------------------------------

if sys.platform == "win32":
    import ctypes
    import ctypes.wintypes as wt

    class PMC(ctypes.Structure):
        _fields_ = [("cb", wt.DWORD), ("PageFaultCount", wt.DWORD), ("PeakWorkingSetSize", ctypes.c_size_t),
                    ("WorkingSetSize", ctypes.c_size_t), ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPagedPoolUsage", ctypes.c_size_t), ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaNonPagedPoolUsage", ctypes.c_size_t), ("PagefileUsage", ctypes.c_size_t),
                    ("PeakPagefileUsage", ctypes.c_size_t), ("PrivateUsage", ctypes.c_size_t)]

    def open_process(pid):
        return ctypes.windll.kernel32.OpenProcess(0x1000 | 0x0400, False, pid)

    def sample(h):  # private bytes, handles
        pmc = PMC()
        pmc.cb = ctypes.sizeof(PMC)
        ctypes.windll.psapi.GetProcessMemoryInfo(h, ctypes.byref(pmc), pmc.cb)
        handles = wt.DWORD()
        ctypes.windll.kernel32.GetProcessHandleCount(h, ctypes.byref(handles))
        return pmc.PrivateUsage // 1024, handles.value
else:
    def open_process(pid):
        return pid

    def sample(pid):  # resident memory, open descriptors
        rss = 0
        with open(f"/proc/{pid}/status") as f:
            for line in f:
                if line.startswith("VmRSS:"):
                    rss = int(line.split()[1])
        return rss, len(os.listdir(f"/proc/{pid}/fd"))


proc = open_process(args.pid) if args.pid else None
rows = [("t", "memory_kb", "handles", "phase")]
t0 = time.time()
if proc:
    rows.append((0,) + sample(proc) + ("before",))
threads = [threading.Thread(target=worker, args=(i,), daemon=True) for i in range(WORKERS)]
for t in threads:
    t.start()
while any(t.is_alive() for t in threads):
    time.sleep(5)
    if proc:
        rows.append((round(time.time() - t0),) + sample(proc) + ("load",))
    if time.time() - t0 > SECONDS + 120:
        break
if proc:
    for _ in range(6):  # quiet: every timeout has run out
        time.sleep(5)
        rows.append((round(time.time() - t0),) + sample(proc) + ("after",))
if args.report:
    with open(args.report, "w") as f:
        for r in rows:
            f.write(",".join(map(str, r)) + "\n")

print("scenarios:", dict(sorted(stats.items())))
print("failures:", len(failures))
for x in failures[:15]:
    print("  ", x)
bad = bool(failures)
if proc:
    mem = rows[1:]
    print("memory KB  before %s  peak %s  after %s" % (mem[0][1], max(r[1] for r in mem), mem[-1][1]))
    print("handles    before %s  peak %s  after %s" % (mem[0][2], max(r[2] for r in mem), mem[-1][2]))
    if mem[-1][2] > mem[0][2]:
        print("handles left open")
        bad = True
sys.exit(1 if bad else 0)
