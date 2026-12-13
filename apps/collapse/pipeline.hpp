#pragma once

#include "player.hpp"

#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>

namespace voxics::game {

// Exactly one in-flight command. The main thread draws the immutable front
// snapshot while the simulation thread fills the back snapshot. Each finish
// is a barrier; no frame can consume a partly written transform or particle.
class Pipeline {
public:
    explicit Pipeline(Player& player):player_(player) {
        front().capture(player.simulation(),{});
        worker_=std::thread([this] { run(); });
    }
    ~Pipeline() {
        {
            std::lock_guard lock(mutex_);
            stop_=true;
        }
        ready_.notify_one();
        worker_.join();
    }
    Snapshot& front() { return snapshots_[current_]; }
    void reset(bool replay=false) {
        if(replay) player_.replay(); else player_.reset();
        front().capture(player_.simulation(),{});
    }
    void loadPlan(std::string_view source) {
        player_.loadPlan(source);
        front().capture(player_.simulation(),{});
    }
    void begin(int steps,int edit) {
        {
            std::lock_guard lock(mutex_);
            if(active_) throw std::logic_error("simulation step already queued");
            steps_=steps;
            edit_=edit;
            active_=true;
        }
        ready_.notify_one();
    }
    StepReport finish() {
        std::unique_lock lock(mutex_);
        done_.wait(lock,[this]{return !active_;});
        if(error_) std::rethrow_exception(error_);
        current_=1-current_;
        return report_;
    }

private:
    void run() {
        std::unique_lock lock(mutex_);
        for(;;) {
            ready_.wait(lock,[this]{return active_ || stop_;});
            if(stop_) return;
            lock.unlock();
            try { report_=player_.advance(steps_,edit_,snapshots_[1-current_]); }
            catch(...) { error_=std::current_exception(); }
            lock.lock();
            active_=false;
            done_.notify_one();
        }
    }
    Player& player_;
    Snapshot snapshots_[2];
    int current_{},steps_{},edit_{};
    std::mutex mutex_;
    std::condition_variable ready_,done_;
    bool active_{},stop_{};
    StepReport report_;
    std::exception_ptr error_;
    std::thread worker_;
};
} // namespace voxics::game
