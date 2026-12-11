#pragma once
#include <coroutine>
#include <cstdint>
#include <exception>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fx {

class Process;

// --- Coroutine plumbing --------------------------------------------------------
// Every Fénix process becomes a C++20 coroutine. `Frame;` is `co_await frame();`.
// Coroutines start eagerly, which matches Fénix: calling a process runs it until
// its first FRAME before the caller gets the new id back.

class Task {
public:
    struct promise_type {
        Task get_return_object() noexcept { return Task{Handle::from_promise(*this)}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept { exception = std::current_exception(); }
        std::exception_ptr exception;
    };
    using Handle = std::coroutine_handle<promise_type>;

    Task() = default;
    explicit Task(Handle h) : h_(h) {}
    Task(Task&& o) noexcept : h_(std::exchange(o.h_, {})) {}
    Task& operator=(Task&& o) noexcept {
        if (this != &o) {
            reset();
            h_ = std::exchange(o.h_, {});
        }
        return *this;
    }
    ~Task() { reset(); }

    bool done() const { return !h_ || h_.done(); }
    void resume() { h_.resume(); }
    std::exception_ptr exception() const { return h_ ? h_.promise().exception : nullptr; }

private:
    void reset() {
        if (h_) h_.destroy();
        h_ = {};
    }
    Handle h_;
};

struct FrameAwaiter {
    bool await_ready() const noexcept { return false; }
    void await_suspend(std::coroutine_handle<>) const noexcept {}
    void await_resume() const noexcept {}
};

// Thrown through a process body to stop it at the end of the statement that
// killed it (Fénix checks the process status after every statement).
struct ProcessKilled {};

// --- Types ---------------------------------------------------------------------

using TypeId = const void*;

template <class T>
TypeId type_of() {
    static const char tag = 0;
    return &tag;
}

enum Signal {
    s_kill = 0,
    s_wakeup = 1,
    s_sleep = 2,
    s_freeze = 3,
    s_kill_tree = 100,
    s_wakeup_tree = 101,
    s_sleep_tree = 102,
    s_freeze_tree = 103,
};

// Values of Fénix's STATUS local.
enum class Status { Killed = 1, Running = 2, Sleeping = 3, Frozen = 4 };

// --- Process ---------------------------------------------------------------------

class Process {
public:
    virtual ~Process() = default;

    // Fénix predefined locals.
    int x = 0, y = 0, z = 0;
    int graph = 0, file = 0;
    int angle = 0;  // thousandths of a degree, counter-clockwise
    int size = 100, size_x = 100, size_y = 100;
    int flags = 0, alpha = 255;
    int region = 0, ctype = 0, resolution = 0;
    int priority = 0;
    int father = 0;  // creator's id (re-pointed to the grandfather if the creator ends)
    int son = 0;     // last process created by this one
    int bigbro = 0;  // process created by the same father just before this one
    int smallbro = 0;  // and just after

    // Fénix's reserved locals for the screen's dirty zones (see render.cpp):
    // the box the graphic covered when last looked at (BOX_X0...), and what it
    // was drawn with then (_saved_).
    struct Box {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    } box;
    struct Saved {
        int x = 0, y = 0, graph = 0, angle = 0, alpha = 0, size = 0, size_x = 0, size_y = 0, flags = 0, file = 0;
    } saved;
    // Something the port adds to the original's screens (the menu's Online
    // button): drawn in its place, but kept out of the original's draw list
    // and dirty zones, so everything else is drawn exactly as the original did.
    bool extra = false;

    int id() const { return id_; }
    TypeId type() const { return type_; }
    Status status() const { return status_; }
    // exists(): not destroyed and not killed.
    bool alive() const { return !ended_ && status_ != Status::Killed; }
    bool ended() const { return ended_; }  // destroyed

protected:
    virtual Task run() = 0;

    // FRAME / FRAME(percent)
    FrameAwaiter frame(int percent = 100) {
        frame_percent_ += percent;
        return {};
    }

    // collision(TYPE T): id of the next running/frozen instance of T touching
    // this one, 0 when there are no more. Repeated calls between two FRAMEs
    // continue the same scan (shared with get_id()).
    template <class T>
    int collision() {
        return scan_type(type_of<T>(), true);
    }
    // collision(id): 1 if both graphics overlap, 0 otherwise.
    int collision(int other);

    // get_id(TYPE T): successive calls return every instance of T, then 0.
    template <class T>
    int get_id() {
        return scan_type(type_of<T>(), false);
    }
    // The same two with a type known only at run time (spawn_as()).
    int collision(TypeId t) { return scan_type(t, true); }
    int get_id(TypeId t) { return scan_type(t, false); }
    // BennuGD's collision_box(): the same, with the boxes meeting as enough.
    int collision_box(TypeId t) { return scan_type(t, true, true); }
    int collision_box(int other);

    void let_me_alone();

private:
    friend class Scheduler;

    int scan_type(TypeId t, bool collide, bool box_only = false);

    int id_ = 0;
    TypeId type_ = nullptr;
    Status status_ = Status::Running;
    bool started_ = false;
    bool ended_ = false;  // destroyed; the object lingers until the end of the frame
    int frame_percent_ = 0;
    size_t index_ = 0;    // position in the scheduler's creation-ordered list
    int type_scan_ = 0;   // TYPE_SCAN reserved local
    bool first_run_ = true;  // for the draw list (instance_go())
    int prev_z_ = 0;         // PREV_Z reserved local
    Task task_;
};

// --- Scheduler -------------------------------------------------------------------

class Scheduler {
public:
    // Runs every process until all of them reached FRAME for this frame, then
    // destroys killed processes (Fénix does this right before drawing).
    void run_frame();

    // Creates a process and runs it until its first FRAME (a Fénix process call).
    template <class T, class... Args>
    int spawn(Args&&... args) {
        T* p = adopt<T>(std::forward<Args>(args)...);
        start(p);
        return p->id();
    }

    // Creates a process that first runs in the next pass (Fénix's main process).
    template <class T, class... Args>
    int create(Args&&... args) {
        return adopt<T>(std::forward<Args>(args)...)->id();
    }

    // The same two for a process whose Fénix type is only known at run time
    // (a bytecode interpreter's): `type` is what collision(), get_id(),
    // signal() and exists() compare.
    int spawn_as(std::unique_ptr<Process> p, TypeId type) {
        Process* raw = p.get();
        register_process(std::move(p), type);
        start(raw);
        return raw->id();
    }
    int create_as(std::unique_ptr<Process> p, TypeId type) {
        Process* raw = p.get();
        register_process(std::move(p), type);
        return raw->id();
    }

    Process* find(int id) const;           // live: not destroyed, not killed
    Process* find_instance(int id) const;  // any status, not destroyed
    Process* current() const { return current_; }
    bool empty() const;

    // Every not-destroyed instance, in creation order (may contain ended ones).
    const std::vector<std::unique_ptr<Process>>& instances() const { return all_; }
    bool any_of_type(TypeId t) const;

    void signal(int id, int sig);
    void signal_type(TypeId t, int sig);
    void kill_all_except(Process* keep);
    void kill_all() { kill_all_except(nullptr); }
    // Destroys every process at once and starts the ids over, as if the
    // program had just started. Not from inside a process.
    void reset();

    // After an engine call that may have killed the running process (or ended
    // the program): stop it.
    void check_current_alive();

private:
    template <class T, class... Args>
    T* adopt(Args&&... args) {
        auto obj = std::make_unique<T>(std::forward<Args>(args)...);
        T* raw = obj.get();
        register_process(std::move(obj), type_of<T>());
        return raw;
    }

    void register_process(std::unique_ptr<Process> p, TypeId type);
    void start(Process* p);
    void resume(Process* p);
    void after_step(Process* p, bool was_visible);
    void end_process(Process* p);
    void apply_signal(Process* p, int sig);
    void signal_tree(Process* p, int sig);
    void sweep();

    std::vector<std::unique_ptr<Process>> all_;  // creation order
    std::unordered_map<int, Process*> by_id_;
    Process* current_ = nullptr;
    int next_id_ = 65537;
};

Scheduler& scheduler();

// --- Fénix API -------------------------------------------------------------------

template <class T, class... Args>
int spawn(Args&&... args) {
    const int id = scheduler().spawn<T>(std::forward<Args>(args)...);
    scheduler().check_current_alive();
    return id;
}

Process* find(int id);
bool exists(int id);
template <class T>
bool exists() {
    return scheduler().any_of_type(type_of<T>());
}

void signal(int id, int sig);
template <class T>
void signal(int sig) {
    scheduler().signal_type(type_of<T>(), sig);
    scheduler().check_current_alive();
}

}  // namespace fx
