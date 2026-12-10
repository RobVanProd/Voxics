#include "voxics/narrowphase_executor.hpp"

#include <stdexcept>

namespace voxics {

DeterministicPairExecutor::DeterministicPairExecutor(unsigned total_threads)
    : total_threads_(total_threads) {
    if (total_threads_ == 0 || total_threads_ > 64)
        throw std::invalid_argument("narrowphase thread count must be in [1,64]");
    try {
        workers_.reserve(total_threads_ - 1);
        for (unsigned i = 1; i < total_threads_; ++i)
            workers_.emplace_back([this] { workerLoop(); });
    } catch (...) {
        // A partially constructed pool must release workers waiting for work.
        // Preserve the allocation/thread-start exception; do not silently fall
        // back to a smaller thread count than the requested configuration.
        stopWorkers();
        throw;
    }
}

DeterministicPairExecutor::~DeterministicPairExecutor() {
    // Normal lifetime is held by the submitting World/shared_ptr through a
    // dispatch. This lock also keeps shutdown outside an active dispatch.
    std::lock_guard dispatch_lock(dispatch_mutex_);
    stopWorkers();
}

void DeterministicPairExecutor::stopWorkers() noexcept {
    {
        std::lock_guard state_lock(state_mutex_);
        stopping_ = true;
    }
    work_available_.notify_all();
    for (auto& worker : workers_)
        if (worker.joinable()) worker.join();
}

void DeterministicPairExecutor::workerLoop() noexcept {
    std::uint64_t observed_generation = 0;
    for (;;) {
        std::unique_lock state_lock(state_mutex_);
        work_available_.wait(state_lock, [&] {
            return stopping_ || generation_ != observed_generation;
        });
        if (stopping_) return;
        observed_generation = generation_;
        const std::size_t count = count_;
        void* const context = context_;
        const Invoke invoke = invoke_;
        state_lock.unlock();

        runTasks(count, context, invoke);

        state_lock.lock();
        --pending_workers_;
        if (pending_workers_ == 0) work_finished_.notify_one();
    }
}

void DeterministicPairExecutor::runTasks(
    std::size_t count, void* context, Invoke invoke) noexcept {
    for (;;) {
        // Atomic work selection affects scheduling only. The selected index
        // owns an already-sized result/exception slot, never an append order.
        const std::size_t index = next_index_.fetch_add(1, std::memory_order_relaxed);
        if (index >= count) return;
        try {
            invoke(context, index);
        } catch (...) {
            failures_[index] = std::current_exception();
        }
    }
}

void DeterministicPairExecutor::dispatch(
    std::size_t count, void* context, Invoke invoke) {
    std::lock_guard dispatch_lock(dispatch_mutex_);
    if (count == 0) return;
    if (total_threads_ == 1 || count == 1) {
        for (std::size_t index = 0; index < count; ++index) invoke(context, index);
        return;
    }

    // Allocation happens before work publication. Failure leaves the executor
    // idle, and the next call can use it normally.
    failures_.assign(count, std::exception_ptr{});
    next_index_.store(0, std::memory_order_relaxed);
    {
        std::lock_guard state_lock(state_mutex_);
        count_ = count;
        context_ = context;
        invoke_ = invoke;
        pending_workers_ = workers_.size();
        ++generation_;
    }
    work_available_.notify_all();

    // The submitting thread is an equal participant, included in threadCount().
    runTasks(count, context, invoke);
    {
        std::unique_lock state_lock(state_mutex_);
        work_finished_.wait(state_lock, [&] { return pending_workers_ == 0; });
        count_ = 0;
        context_ = nullptr;
        invoke_ = nullptr;
    }

    // Drain first, then pick the same earliest failing input as a serial scan.
    // Release all retained exception payloads before returning or rethrowing.
    std::exception_ptr first_failure;
    for (auto& failure : failures_) {
        if (!first_failure && failure) first_failure = failure;
        failure = nullptr;
    }
    if (first_failure) std::rethrow_exception(first_failure);
}

std::size_t DeterministicPairExecutor::memoryBytes() const {
    std::lock_guard dispatch_lock(dispatch_mutex_);
    return sizeof(*this) + workers_.capacity() * sizeof(std::jthread)
        + failures_.capacity() * sizeof(std::exception_ptr);
}

std::size_t DeterministicPairExecutor::failureSlotCapacity() const {
    std::lock_guard dispatch_lock(dispatch_mutex_);
    return failures_.capacity();
}

} // namespace voxics
