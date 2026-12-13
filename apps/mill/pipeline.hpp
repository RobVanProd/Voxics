#pragma once

#include "game.hpp"

#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>

namespace voxics::millgame {
// The renderer may take the new frame once ownership, skins and collision
// products have committed. Integration continues in the world, never in
// that frame. finish() joins it before the next request.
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
    void begin(int count,std::optional<Edit> edit,bool early=false) {
        std::lock_guard lock(mutex_);
        if(request_ || count<1) throw std::logic_error("invalid tick request");
        pending_=true;
        request_=true;
        early_=early;
        chips_=false;
        published_=false;
        error_=nullptr;
        count_=count;
        input_=edit;
        start_.notify_one();
    }
    std::span<const Chip> fragments() {
        std::unique_lock lock(mutex_);
        if(!early_ || !request_) throw std::logic_error("no material publication requested");
        end_.wait(lock,[this]{return chips_ || published_ || !pending_;});
        if(!pending_ && error_) std::rethrow_exception(error_);
        if(published_ || !chips_) return {};
        return buffer_[1-index_].chips;
    }
    bool building() {
        std::lock_guard lock(mutex_);
        return pending_ && !published_;
    }
    const Frame& published() {
        std::unique_lock lock(mutex_);
        if(!early_ || !request_) throw std::logic_error("no material publication requested");
        end_.wait(lock,[this]{return published_ || !pending_;});
        if(!pending_ && error_) std::rethrow_exception(error_);
        return buffer_[1-index_];
    }
    Step finish() {
        std::unique_lock lock(mutex_);
        if(!request_) throw std::logic_error("no tick requested");
        end_.wait(lock,[this]{return !pending_;});
        request_=false;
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
            std::exception_ptr error;
            try {
                std::function<void()> ready,chips;
                if(early_) {
                    ready=[this] {
                        std::lock_guard lock(mutex_);
                        published_=true;
                        end_.notify_one();
                    };
                    chips=[this] {
                        std::lock_guard lock(mutex_);
                        chips_=true;
                        end_.notify_one();
                    };
                }
                last_=player_.advance(count_,input_,buffer_[1-index_],std::move(ready),std::move(chips));
            } catch(...) {error=std::current_exception();}
            lock.lock();
            error_=error;
            pending_=false;
            end_.notify_one();
        }
    }
    Player& player_;
    Frame buffer_[2];
    int index_{},count_{};
    std::optional<Edit> input_;
    Step last_{};
    bool stop_{},pending_{},request_{},early_{},chips_{},published_{};
    std::exception_ptr error_;
    std::mutex mutex_;
    std::condition_variable start_,end_;
    std::thread thread_;
};
} // namespace voxics::millgame
