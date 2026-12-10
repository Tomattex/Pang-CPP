#include "engine/process.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <stdexcept>

#include "engine/graphics.hpp"
#include "engine/msvcrt_sort.hpp"
#include "engine/render.hpp"
#include "engine/runtime.hpp"

namespace fx {

namespace {

// instance_visible(): running or sleeping, with a graphic that exists.
bool visible(const Process& p) {
    return (p.status() == Status::Running || p.status() == Status::Sleeping) && map(p.file, p.graph);
}

// The draw list only follows the original's processes (see Process::extra).
void list_dirty(const Process& p) {
    if (!p.extra) render::object_list_dirty();
}
void list_unsorted(const Process& p) {
    if (!p.extra) render::object_list_unsorted();
}

}  // namespace

Scheduler& scheduler() {
    static Scheduler s;
    return s;
}

// --- Process ---------------------------------------------------------------------

void Process::let_me_alone() {
    scheduler().kill_all_except(this);
    status_ = Status::Running;
}

// --- Scheduler -------------------------------------------------------------------

void Scheduler::register_process(std::unique_ptr<Process> p, TypeId type) {
    p->id_ = next_id_;
    next_id_ += 2;
    p->type_ = type;
    p->index_ = all_.size();
    if (current_) {
        p->father = current_->id();
        p->bigbro = current_->son;
        if (Process* brother = find_instance(current_->son)) brother->smallbro = p->id();
        current_->son = p->id();
    }
    by_id_[p->id_] = p.get();
    all_.push_back(std::move(p));
}

void Scheduler::start(Process* p) {
    Process* const caller = current_;
    current_ = p;
    const bool was_visible = visible(*p);
    p->started_ = true;
    p->task_ = p->run();  // runs until the first FRAME
    current_ = caller;
    after_step(p, was_visible);
}

void Scheduler::resume(Process* p) {
    Process* const caller = current_;
    current_ = p;
    const bool was_visible = visible(*p);
    p->task_.resume();
    current_ = caller;
    after_step(p, was_visible);
}

// The end of Fénix's instance_go(), including what the step means for the
// draw list (see render::object_list_dirty()).
void Scheduler::after_step(Process* p, bool was_visible) {
    bool killed = false;
    if (p->task_.done()) {
        if (auto e = p->task_.exception()) {
            try {
                std::rethrow_exception(e);
            } catch (const ProcessKilled&) {
                killed = true;  // destroyed with the others at the end of the frame
            }
        }
        if (!killed) {
            end_process(p);  // reached END or RETURN: destroyed right away
            if (was_visible) list_dirty(*p);
            return;
        }
    }
    if (p->status_ != Status::Killed && p->first_run_) {
        p->first_run_ = false;
        list_dirty(*p);
    } else if (was_visible != visible(*p)) {
        list_dirty(*p);
    } else if (p->z != p->prev_z_) {
        p->prev_z_ = p->z;
        list_unsorted(*p);
    }
}

// instance_destroy().
void Scheduler::end_process(Process* p) {
    if (p->ended_) return;
    if (p->graph != 0) list_dirty(*p);
    if (p->box.x0 != -2) render::mark_process(*p);
    p->ended_ = true;
    by_id_.erase(p->id_);
    for (auto& q : all_)
        if (!q->ended_ && q->father == p->id_) q->father = p->father;
    if (Process* dad = find_instance(p->father); dad && dad->son == p->id_) dad->son = p->bigbro;
    // The brothers close the gap (instance_destroy()).
    if (Process* big = find_instance(p->bigbro)) big->smallbro = p->smallbro;
    if (Process* small = find_instance(p->smallbro)) small->bigbro = p->bigbro;
}

void Scheduler::check_current_alive() {
    if (current_ && (current_->status_ == Status::Killed || exit_requested())) throw ProcessKilled{};
}

void Scheduler::run_frame() {
    std::vector<Process*> pass;
    for (;;) {
        // Every running process that still owes part of this frame takes part
        // in the pass. The list is sorted by priority with msvcrt's qsort.
        pass.clear();
        for (auto& p : all_) {
            if (p->ended_ || p->status_ != Status::Running || p->frame_percent_ >= 100) continue;
            p->type_scan_ = 0;
            pass.push_back(p.get());
        }
        if (pass.empty() || exit_requested()) break;
        msvcrt_qsort(pass, [](const Process* a, const Process* b) { return b->priority - a->priority; });
        for (Process* p : pass) {
            if (exit_requested()) break;
            if (p->ended_ || p->status_ != Status::Running) continue;
            if (!p->started_) start(p);
            else if (p->task_.done()) end_process(p);  // woken up after its body finished
            else resume(p);
        }
    }

    for (auto& p : all_)
        if (p->status_ == Status::Killed) end_process(p.get());
    sweep();
    for (auto& p : all_)
        if (p->status_ == Status::Running) p->frame_percent_ -= 100;
}

void Scheduler::sweep() {
    if (std::none_of(all_.begin(), all_.end(), [](const auto& p) { return p->ended_; })) return;
    std::erase_if(all_, [](const std::unique_ptr<Process>& p) { return p->ended_; });
    for (size_t i = 0; i < all_.size(); ++i) all_[i]->index_ = i;
}

Process* Scheduler::find_instance(int id) const {
    auto it = by_id_.find(id);
    return it != by_id_.end() ? it->second : nullptr;
}

Process* Scheduler::find(int id) const {
    Process* p = find_instance(id);
    return p && p->alive() ? p : nullptr;
}

bool Scheduler::empty() const {
    return std::none_of(all_.begin(), all_.end(), [](const auto& p) { return !p->ended_; });
}

bool Scheduler::any_of_type(TypeId t) const {
    return std::any_of(all_.begin(), all_.end(), [t](const auto& p) { return p->type_ == t && p->alive(); });
}

void Scheduler::apply_signal(Process* p, int sig) {
    list_dirty(*p);
    if (visible(*p)) render::mark_process(*p);
    switch (sig % 100) {
        case s_kill: p->status_ = Status::Killed; break;
        case s_wakeup: p->status_ = Status::Running; break;
        case s_sleep: p->status_ = Status::Sleeping; break;
        case s_freeze: p->status_ = Status::Frozen; break;
        default: throw std::runtime_error("signal(): tipo de senal no valido");
    }
    if (visible(*p)) {
        render::update_process_box(*p);
        render::mark_process(*p);
    }
}

void Scheduler::signal_tree(Process* p, int sig) {
    apply_signal(p, sig);
    if (sig < 100) return;
    for (size_t i = 0; i < all_.size(); ++i) {  // children may be appended meanwhile
        Process* q = all_[i].get();
        if (!q->ended_ && q->father == p->id_ && q != p) signal_tree(q, sig);
    }
}

void Scheduler::signal(int id, int sig) {
    if (Process* target = find_instance(id)) signal_tree(target, sig);
}

void Scheduler::signal_type(TypeId t, int sig) {
    for (size_t i = 0; i < all_.size(); ++i) {
        Process* p = all_[i].get();
        if (!p->ended_ && p->type_ == t) signal_tree(p, sig);
    }
}

void Scheduler::kill_all_except(Process* keep) {
    for (auto& p : all_)
        if (p.get() != keep && !p->ended_) p->status_ = Status::Killed;
}

void Scheduler::reset() {
    std::vector<std::unique_ptr<Process>> doomed = std::move(all_);
    all_.clear();
    by_id_.clear();
    current_ = nullptr;
    next_id_ = 65537;
    doomed.clear();  // destroys the coroutines too, with the scheduler already empty
}

// --- Fénix API -------------------------------------------------------------------

Process* find(int id) { return scheduler().find(id); }
bool exists(int id) { return scheduler().find(id) != nullptr; }

void signal(int id, int sig) {
    scheduler().signal(id, sig);
    scheduler().check_current_alive();
}

}  // namespace fx
