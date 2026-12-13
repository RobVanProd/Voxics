#pragma once

#include "game.hpp"

#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>

namespace voxics::millgame {
// The back frame is private to a single advancing world. The front frame
// holds its own references to immutable mesh generations. A cut can free a
// body on the same tick as the last presentation of its pre-cut surface.
class Pipeline {
public:
    explicit Pipeline(Player& player):player_(player) {
        sync();
        thread_=std::thread([this]{work();});
    }
    ~Pipeline() {
        {
            std::lock_guard lock(mutex_);
            stop_=true;
        }
        start_.notify_one();
        thread_.join();
    }
    void sync() {player_.simulation().capture(buffer_[index_]);}
    const Frame& frame() const {return buffer_[index_];}
    void begin(int count,std::optional<Edit> edit) {
        std::lock_guard lock(mutex_);
        if(pending_) throw std::logic_error("tick in flight");
        pending_=true;
        count_=count;
        input_=edit;
        start_.notify_one();
    }
    Step finish() {
        std::unique_lock lock(mutex_);
        end_.wait(lock,[this]{return !pending_;});
        if(error_) std::rethrow_exception(error_);
        index_=1-index_;
        return last_;
    }
private:
    void work() {
        std::unique_lock lock(mutex_);
        for(;;) {
            start_.wait(lock,[this]{return pending_ || stop_;});
            if(stop_) return;
            lock.unlock();
            try {last_=player_.advance(count_,input_,buffer_[1-index_]);}
            catch(...) {error_=std::current_exception();}
            lock.lock();
            pending_=false;
            end_.notify_one();
        }
    }
    Player& player_;
    Frame buffer_[2];
    int index_{},count_{};
    std::optional<Edit> input_;
    Step last_{};
    bool stop_{},pending_{};
    std::exception_ptr error_;
    std::mutex mutex_;
    std::condition_variable start_,end_;
    std::thread thread_;
};
} // namespace voxics::millgame
