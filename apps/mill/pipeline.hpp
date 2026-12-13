#pragma once

#include "game.hpp"

#include <chrono>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>

namespace voxics::millgame {
// The renderer can prepare an immutable snapshot before the hierarchy
// finishes. published() is the display barrier. Integration continues
// in the world, never in that frame. finish() joins it before the next request.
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
        surfaces_=false;
        published_=false;
        error_=nullptr;
        count_=count;
        input_=edit;
        start_.notify_one();
    }
    std::span<const Chip> fragments() {
        std::unique_lock lock(mutex_);
        if(!early_ || !request_) throw std::logic_error("no material publication requested");
        end_.wait(lock,[this]{return chips_ || surfaces_ || !pending_;});
        if(!pending_ && error_) std::rethrow_exception(error_);
        if(surfaces_ || !chips_) return {};
        return buffer_[1-index_].chips;
    }
    bool building() {
        std::lock_guard lock(mutex_);
        return pending_ && !surfaces_;
    }
    bool awaitingIndex() {
        std::lock_guard lock(mutex_);
        return pending_ && !published_;
    }
    const Frame& surfaces() {
        std::unique_lock lock(mutex_);
        if(!early_ || !request_) throw std::logic_error("no surface snapshot requested");
        end_.wait(lock,[this]{return surfaces_ || !pending_;});
        if(!pending_ && error_) std::rethrow_exception(error_);
        return buffer_[1-index_];
    }
    const Frame& published() {
        std::unique_lock lock(mutex_);
        if(!early_ || !request_) throw std::logic_error("no material publication requested");
        end_.wait(lock,[this]{return published_ || !pending_;});
        if(!pending_ && error_) std::rethrow_exception(error_);
        return buffer_[1-index_];
    }
    Step finish(std::chrono::steady_clock::time_point* committed=nullptr) {
        std::unique_lock lock(mutex_);
        if(!request_) throw std::logic_error("no tick requested");
        end_.wait(lock,[this]{return !pending_;});
        request_=false;
        if(error_) std::rethrow_exception(error_);
        if(committed) *committed=commit_;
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
                std::function<void()> ready,chips,surfaces;
                if(early_) {
                    ready=[this] {
                        std::lock_guard lock(mutex_);
                        commit_=std::chrono::steady_clock::now();
                        surfaces_=true;
                        published_=true;
                        end_.notify_one();
                    };
                    surfaces=[this] {
                        std::lock_guard lock(mutex_);
                        surfaces_=true;
                        end_.notify_one();
                    };
                    chips=[this] {
                        std::lock_guard lock(mutex_);
                        chips_=true;
                        end_.notify_one();
                    };
                }
                last_=player_.advance(count_,input_,buffer_[1-index_],std::move(ready),
                                      std::move(chips),std::move(surfaces));
            } catch(...) {error=std::current_exception();}
            lock.lock();
            // A direct frame is first available after integration and capture.
            if(!early_) commit_=std::chrono::steady_clock::now();
            error_=error;
            pending_=false;
            end_.notify_one();
        }
    }
    Player& player_;
    Frame buffer_[2];
    int index_{},count_{};
    std::optional<Edit> input_;
    std::chrono::steady_clock::time_point commit_{};
    Step last_{};
    bool stop_{},pending_{},request_{},early_{},chips_{},surfaces_{},published_{};
    std::exception_ptr error_;
    std::mutex mutex_;
    std::condition_variable start_,end_;
    std::thread thread_;
};
} // namespace voxics::millgame
