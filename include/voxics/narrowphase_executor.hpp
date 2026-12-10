#pragma once

#include <atomic>
#include <condition_variable>
#include <cfenv>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

namespace voxics {
class CollisionShape;
namespace lab {struct StaticSplitExperiment;}

// Execution policy only: no body, contact, cache or replay state is owned here.
// Worlds may share this object through shared_ptr when a World is copied. Whole
// dispatches are serialized, so those copies cannot overwrite each other's job.
// N means N TOTAL execution threads: the caller plus N-1 background workers.
class DeterministicPairExecutor {
public:
    explicit DeterministicPairExecutor(unsigned total_threads = 1);
    ~DeterministicPairExecutor();

    DeterministicPairExecutor(const DeterministicPairExecutor&) = delete;
    DeterministicPairExecutor& operator=(const DeterministicPairExecutor&) = delete;
    DeterministicPairExecutor(DeterministicPairExecutor&&) = delete;
    DeterministicPairExecutor& operator=(DeterministicPairExecutor&&) = delete;

    unsigned threadCount() const noexcept { return total_threads_; }
    unsigned backgroundThreadCount() const noexcept {
        return static_cast<unsigned>(workers_.size());
    }

    // Requires an object callable as function(size_t). Each index is executed
    // once and may write only its own output or independently synchronized data.
    // The callable and its referenced inputs must outlive this synchronous call.
    // Parallel dispatch drains all tasks before rethrowing the lowest failing
    // index. The direct serial path stops at its first failure. This executor
    // is not reentrant:
    // tasks must not call parallelFor/memoryBytes or destroy this executor.
    template<class Function>
    void parallelFor(std::size_t count, Function&& function) {
        using Task = std::remove_reference_t<Function>;
        static_assert(std::is_object_v<Task>, "pass a callable object or function pointer");
        // Preserve Task's const qualification. This erased pointer is never
        // used to modify a const callable; the trampoline casts it back to Task.
        void* context = const_cast<void*>(
            static_cast<const void*>(std::addressof(function)));
        const auto invoke = [](void* opaque, std::size_t index) {
            (*static_cast<Task*>(opaque))(index);
        };
        dispatch(count, context, invoke);
    }

    // Includes this object and explicitly owned vector capacities. Excludes
    // OS thread stacks/handles, allocator/control-block overhead and caller-
    // owned pair slots/scratch. Call outside a task; it waits for any dispatch.
    std::size_t memoryBytes() const;
    std::size_t failureSlotCapacity() const;

private:
    friend class CollisionShape;
    friend struct lab::StaticSplitExperiment;

    // Only the two immutable field dispatches use this. Keep the established
    // stock dynamics thread environment and executor public API unchanged.
    template<class Function>
    void parallelFieldJobs(std::size_t count,Function&& run) {
        std::fenv_t caller_env{};
        if(std::fegetenv(&caller_env)!=0)throw std::runtime_error("cannot capture field build floating environment");
        const auto caller=std::this_thread::get_id();
        parallelFor(count,[&](std::size_t i) {
            if(std::this_thread::get_id()==caller) {
                run(i);
                return;
            }
            struct RestoreEnvironment {
                std::fenv_t saved;
                ~RestoreEnvironment(){std::fesetenv(&saved);}
            };
            std::fenv_t prior{};
            if(std::fegetenv(&prior)!=0)throw std::runtime_error("cannot capture worker floating environment");
            const RestoreEnvironment restore{prior};
            if(std::fesetenv(&caller_env)!=0)throw std::runtime_error("cannot use caller field build floating environment");
            run(i);
        });
    }

    using Invoke = void (*)(void*, std::size_t);

    void dispatch(std::size_t count, void* context, Invoke invoke);
    void runTasks(std::size_t count, void* context, Invoke invoke) noexcept;
    void workerLoop() noexcept;
    void stopWorkers() noexcept;

    const unsigned total_threads_;
    // The outer mutex protects job lifetime across separate submitting Worlds.
    // The inner mutex publishes work and accounts for completion.
    mutable std::mutex dispatch_mutex_;
    std::mutex state_mutex_;
    std::condition_variable work_available_;
    std::condition_variable work_finished_;
    bool stopping_{};
    std::uint64_t generation_{};
    std::size_t pending_workers_{};
    std::size_t count_{};
    void* context_{};
    Invoke invoke_{};
    std::atomic<std::size_t> next_index_{};
    std::vector<std::exception_ptr> failures_;
    std::vector<std::jthread> workers_;
};

} // namespace voxics
