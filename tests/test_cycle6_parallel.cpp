#include "voxics/world.hpp"
#include "voxics/narrowphase_executor.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace voxics {
struct Cycle6ParallelTestAccess {
    static void validate(BodyId a,BodyId b,const ContactManifold& manifold,
                         const NarrowphaseStats& stats) {
        World::validateDiscoveredPair({a,b},manifold,stats);
    }
};
} // namespace voxics

using namespace voxics;
namespace {
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

void executorContracts() {
    for(unsigned threads:{1U,2U,4U}) {
        DeterministicPairExecutor executor(threads);
        require(executor.threadCount()==threads && executor.backgroundThreadCount()==threads-1,
                "executor did not honor caller-inclusive thread count");
        std::array<std::atomic<unsigned>,64> visits{};
        const auto work=[&](std::size_t index) {
            require(index<visits.size(),"executor dispatched an out-of-range index");
            visits[index].fetch_add(1,std::memory_order_relaxed);
            if(index%7==0)std::this_thread::yield();
        };
        executor.parallelFor(0,work);
        for(const auto& count:visits)require(count.load()==0,"empty dispatch ran a task");
        executor.parallelFor(visits.size(),work);
        for(const auto& count:visits)require(count.load()==1,"indexed task did not run exactly once");
        executor.parallelFor(1,work);
        require(visits[0].load()==2,"single task did not use the direct path");

        // Force the later exception to occur first in the parallel execution.
        // The earlier failure comes from the SAME validator used by World,
        // covering invalid statistics rather than just a synthetic task throw.
        std::array<std::atomic<unsigned>,8> reached{};
        std::mutex ready_mutex;
        std::condition_variable ready_cv;
        bool later_failed=false;
        std::string message;
        try {
            executor.parallelFor(reached.size(),[&](std::size_t index) {
                reached[index].fetch_add(1,std::memory_order_relaxed);
                if(index==0) {
                    if(threads>1) {
                        std::unique_lock lock(ready_mutex);
                        require(ready_cv.wait_for(lock,std::chrono::seconds(5),[&]{return later_failed;}),
                                "parallel exception fixture did not make progress");
                    }
                    NarrowphaseStats invalid;
                    invalid.invalid_gradients=1;
                    invalid.first_invalid_status=SdfStatus::DegenerateGradient;
                    invalid.first_invalid_feature=7;
                    Cycle6ParallelTestAccess::validate(2,3,{},invalid);
                }
                if(index==3) {
                    {
                        std::lock_guard lock(ready_mutex);
                        later_failed=true;
                    }
                    ready_cv.notify_one();
                    throw std::runtime_error("later query exception");
                }
            });
        } catch(const std::runtime_error& error) {message=error.what();}
        require(message.starts_with("NARROWPHASE_QUERY_FAILURE: pair=2,3"),
                "completion order hid the earliest invalid-stat pair");
        if(threads==1) {
            require(reached[0].load()==1,"serial error did not run its first task");
            for(std::size_t i=1;i<reached.size();++i)
                require(reached[i].load()==0,"serial error failed to stop at its first pair");
        } else {
            for(const auto& count:reached)
                require(count.load()==1,"parallel failure returned before all tasks drained");
        }
        for(auto& count:visits)count.store(0);
        executor.parallelFor(visits.size(),work);
        for(const auto& count:visits)require(count.load()==1,"executor was not reusable after an exception");
        require(executor.memoryBytes()>=sizeof(DeterministicPairExecutor),
                "executor capacity accounting omits its object");
        if(threads>1)require(executor.failureSlotCapacity()>=visits.size(),
                            "executor failure-slot capacity was not reported");
    }
    for(unsigned invalid:{0U,65U}) {
        bool rejected=false;
        try{DeterministicPairExecutor executor(invalid);}catch(const std::invalid_argument&){rejected=true;}
        require(rejected,"executor accepted an unsupported thread count");
        WorldConfig config;config.narrowphase_threads=invalid;rejected=false;
        try{World world(config);}catch(const std::invalid_argument&){rejected=true;}
        require(rejected,"World accepted an unsupported thread count");
    }

    ContactManifold invalid;
    invalid.count=9;
    bool rejected=false;
    try{Cycle6ParallelTestAccess::validate(1,2,invalid,{});}
    catch(const std::runtime_error& error){rejected=std::string(error.what())=="MANIFOLD_CONTACT_BUDGET_EXCEEDED";}
    require(rejected,"pair validator failed to reject an over-cap manifold");
    invalid.count=1;
    invalid.contacts[0].normal={std::numeric_limits<double>::quiet_NaN(),0,0};
    rejected=false;
    try{Cycle6ParallelTestAccess::validate(1,2,invalid,{});}
    catch(const std::runtime_error& error){rejected=std::string(error.what())=="INVALID_CONTACT_GEOMETRY";}
    require(rejected,"pair validator failed to reject nonfinite contact geometry");
    std::cout<<"cycle6_parallel executor_indexing=true canonical_errors=true reuse_after_error=true\n";
}

void sharedExecutorContracts() {
    auto executor=std::make_shared<DeterministicPairExecutor>(4);
    std::array<std::array<std::atomic<unsigned>,64>,2> values{};
    std::array<std::exception_ptr,2> failures{};
    std::barrier start(3);
    std::array<std::jthread,2> clients;
    for(std::size_t client=0;client<clients.size();++client)
        clients[client]=std::jthread([&,client,shared=executor] {
            start.arrive_and_wait();
            try {
                shared->parallelFor(values[client].size(),[&](std::size_t index) {
                    values[client][index].fetch_add(static_cast<unsigned>(client+1),std::memory_order_relaxed);
                    std::this_thread::yield();
                });
            } catch(...){failures[client]=std::current_exception();}
        });
    start.arrive_and_wait();
    for(auto& client:clients)client.join();
    for(const auto& failure:failures)if(failure)std::rethrow_exception(failure);
    for(std::size_t client=0;client<values.size();++client)
        for(const auto& value:values[client])
            require(value.load()==client+1,"shared executor mixed or lost independent dispatches");
    std::cout<<"cycle6_parallel shared_dispatch=true\n";
}

BrickMap chunk(unsigned edge=3,bool irregular=true) {
    const int n=static_cast<int>(edge);
    BrickMap map({n,n,n},.1);
    for(int z=0;z<n;++z)for(int y=0;y<n;++y)for(int x=0;x<n;++x)
        if(!irregular || x!=n-1 || y!=n-1 || z!=n-1)map.setVoxel(x,y,z,1);
    return map;
}

World smallWorld(unsigned threads) {
    WorldConfig config;config.narrowphase_threads=threads;config.friction=.7;
    World world(config);world.addStaticPlane();
    for(unsigned column=0;column<2;++column)for(unsigned level=0;level<2;++level)
        world.addBody(chunk(),{{1.2*column,.04+.4*level,0},axisAngle({0,1,0},.05*level)});
    return world;
}

void architecture(const StepMetrics& metrics,const WorldConfig& config) {
    require(metrics.narrowphase_threads==config.narrowphase_threads,"reported thread count differs from policy");
    require(metrics.geometry_refreshes==config.substeps,"parallelism added a discovery pass");
    require(!metrics.position_sdf_queries && !metrics.final_sdf_queries && !metrics.candidate_refresh_passes,
            "parallelism added in-solver or final geometry work");
    require(metrics.narrowphase_pair_calls==metrics.narrowphase_sdf_pair_calls+metrics.narrowphase_plane_pair_calls,
            "per-pair dispatch counters do not partition the work");
    require(metrics.manifold_history_workspace_peak_bytes<=metrics.narrowphase_history_workspace_bound_bytes,
            "concurrent history bound is smaller than an observed pair workspace");
    require(metrics.narrowphase_executor_bytes<=metrics.memory_bytes
            &&metrics.narrowphase_task_slot_peak_bytes<=metrics.memory_bytes
            &&metrics.narrowphase_history_workspace_bound_bytes<=metrics.memory_bytes,
            "named parallel capacities exceed total accounting");
    if(config.narrowphase_threads==1)
        require(!metrics.narrowphase_executor_bytes&&!metrics.narrowphase_task_slot_peak_bytes,
                "direct serial path allocated an executor or indexed output vector");
}

void sameCounters(const StepMetrics& a,const StepMetrics& b) {
    constexpr std::array members{
        &StepMetrics::narrowphase_pair_calls,&StepMetrics::narrowphase_sdf_pair_calls,
        &StepMetrics::narrowphase_plane_pair_calls,&StepMetrics::sdf_queries,
        &StepMetrics::scalar_field_probes,&StepMetrics::full_field_probes,
        &StepMetrics::raw_contacts,&StepMetrics::contacts,&StepMetrics::warm_hits,
        &StepMetrics::total_contact_rows,&StepMetrics::contact_wake_events,
        &StepMetrics::sleeping_bodies,&StepMetrics::manifold_history_replacements
    };
    for(const auto member:members)require(a.*member==b.*member,"thread count changed physical/query counters");
}

void worldCopyResetAndEvents() {
    World serial=smallWorld(1),parallel=smallWorld(4);
    require(serial.stateHash()==parallel.stateHash(),"thread policy entered the physical hash");
    std::uint64_t warmed=0;
    for(unsigned tick=0;tick<40;++tick) {
        const auto a=serial.step(),b=parallel.step();
        architecture(a,serial.config());architecture(b,parallel.config());sameCounters(a,b);
        require(serial.stateHash()==parallel.stateHash(),"four-thread trajectory differs before warm snapshot");
        warmed+=b.warm_hits;
    }
    require(warmed>0,"parallel snapshot fixture never built a warm contact history");
    const BodyId edited=2;
    for(World* world:{&serial,&parallel}) {
        world->scheduleImpulse(world->tick()+2,edited,{.03,0,0},world->body(edited).position);
        world->scheduleCut(world->tick()+4,edited,{0,2,2});
        world->captureBaseline();
    }
    World copied=parallel; // Shares only the serialized execution handle.
    const auto initial=parallel.stateHash();
    require(serial.stateHash()==initial&&copied.stateHash()==initial,"warm World copy changed physical state");
    std::vector<std::uint64_t> hashes;
    for(unsigned tick=0;tick<80;++tick) {
        const auto a=serial.step();
        StepMetrics b,c;
        if(tick<8) {
            // Separate copied Worlds may step concurrently; they share only
            // this execution pool, whose whole-dispatch lock protects jobs.
            std::array<std::exception_ptr,2> failures;
            {
                std::jthread first([&] {try{b=parallel.step();}catch(...){failures[0]=std::current_exception();}});
                std::jthread second([&] {try{c=copied.step();}catch(...){failures[1]=std::current_exception();}});
            }
            for(const auto& failure:failures)if(failure)std::rethrow_exception(failure);
        } else {
            b=parallel.step();c=copied.step();
        }
        architecture(a,serial.config());architecture(b,parallel.config());architecture(c,copied.config());
        sameCounters(a,b);sameCounters(b,c);
        require(serial.stateHash()==parallel.stateHash()&&parallel.stateHash()==copied.stateHash(),
                "threaded World copy/event trajectory differs");
        hashes.push_back(parallel.stateHash());
    }
    require(!parallel.body(edited).map.occupied({0,2,2}),"queued voxel edit never executed");
    parallel.resetBaseline();copied.resetBaseline();
    require(parallel.stateHash()==initial&&copied.stateHash()==initial,"threaded reset lost warm state or events");
    require(parallel.body(edited).map.occupied({0,2,2}),"threaded reset did not restore edited occupancy");
    for(const auto expected:hashes) {
        architecture(parallel.step(),parallel.config());architecture(copied.step(),copied.config());
        require(parallel.stateHash()==expected&&copied.stateHash()==expected,"threaded reset replay differs");
    }
    std::cout<<"cycle6_parallel world_1vs4=120/120 warm_copy=true queued_cut=true replay=80/80\n";
}

void emptyAndSleepingSupport() {
    WorldConfig one,four;four.narrowphase_threads=4;
    World empty_serial(one),empty_parallel(four);
    require(empty_serial.stateHash()==empty_parallel.stateHash(),"empty World hash includes worker count");
    for(unsigned tick=0;tick<3;++tick) {
        const auto a=empty_serial.step(),b=empty_parallel.step();
        architecture(a,one);architecture(b,four);
        require(!b.narrowphase_pair_calls&&!b.narrowphase_task_slot_peak_bytes,
                "empty World dispatched pair work");
        require(empty_serial.stateHash()==empty_parallel.stateHash(),"empty threaded World diverged");
    }

    World world(four);world.addStaticPlane();
    const auto lower=world.addBody(chunk(4,false),{{0,0,0},{}});
    const auto separate=world.addBody(chunk(4,false),{{4,0,0},{}});
    for(unsigned tick=0;tick<300&&(!world.body(lower).sleeping||!world.body(separate).sleeping);++tick)
        architecture(world.step(),world.config());
    require(world.body(lower).sleeping&&world.body(separate).sleeping,
            "parallel support fixture failed to reach its existing sleep condition");
    const Body supported=world.body(lower),unrelated=world.body(separate);
    double top=-std::numeric_limits<double>::infinity();
    for(const auto voxel:supported.map.solidVoxels())for(unsigned corner=0;corner<8;++corner)
        top=std::max(top,supported.gridTransform().apply({(voxel.x+(corner&1U))*.1,
            (voxel.y+((corner>>1U)&1U))*.1,(voxel.z+((corner>>2U)&1U))*.1}).y);
    const auto grid=supported.gridTransform();
    const double margin=world.config().contact_margin_voxels*.1;
    const auto incoming=world.addBody(chunk(4,false),{{grid.position.x,top+.5*margin,grid.position.z},{}},
                                      false,{0,-1,0});
    const auto metrics=world.step();architecture(metrics,world.config());
    require(metrics.contact_wake_events==1&&!world.body(lower).sleeping&&!world.body(incoming).sleeping,
            "parallel discovery failed to wake the impacted sleeping support");
    require(metrics.analytic_pairs==world.config().substeps && metrics.analytic_contacts>=world.config().substeps,
            "parallel sleep pruning lost the earlier floor support pair");
    require(world.body(separate).sleeping&&world.body(separate).position==unrelated.position
            &&world.body(separate).orientation.w==unrelated.orientation.w
            &&world.body(separate).orientation.x==unrelated.orientation.x
            &&world.body(separate).orientation.y==unrelated.orientation.y
            &&world.body(separate).orientation.z==unrelated.orientation.z,
            "parallel wake closure moved an unrelated sleeping island");
    std::cout<<"cycle6_parallel empty_world=true incoming_sleeping_support=true\n";
}
} // namespace

int main() {
    try {
        executorContracts();sharedExecutorContracts();worldCopyResetAndEvents();emptyAndSleepingSupport();
        std::cout<<"PASS cycle6_parallel\n";
    } catch(const std::exception& error) {
        std::cerr<<"FAIL cycle6_parallel: "<<error.what()<<'\n';return 1;
    }
}
