#pragma once
#include "pair_tape.hpp"
#include <algorithm>
#include <map>
#include <utility>

namespace prp_rows {
using namespace prp_tape;
using KeyWords=std::array<Word,6>;
using State=std::array<Word,6>;
using Reaction=std::array<Word,5>;
using Header=std::array<Word,10>;
using Node=std::array<Word,8>;
using Matrix=std::array<Word,9>;
using Metrics=std::array<Word,13>;

// Same key order and row member types as the original discovery code.
// No pointer, mutable pose object or compiler representation is serialized.
struct Key {
    BodyId a{},b{};
    std::uint64_t revision_a{},revision_b{},feature{};
    ContactKind kind{};
    auto operator<=>(const Key&)const=default;
};
struct CacheValue {double normal_impulse{};};
struct Row {
    Key key;
    Contact contact;
    Vec3 tangent{};
    double normal_impulse{},restitution_target{},slop{},margin{},separation_offset{};
    bool matched{},disk{};
};
inline KeyWords encodeKey(const auto& k) {
    return {k.a,k.b,k.revision_a,k.revision_b,k.feature,static_cast<Word>(k.kind)};
}
inline Key decodeKey(KeyWords k,unsigned n) {
    demand(k[0]<k[1] && k[1]<n && k[5]<3,"invalid cache or constraint key");
    return {static_cast<BodyId>(k[0]),static_cast<BodyId>(k[1]),k[2],k[3],k[4],static_cast<ContactKind>(k[5])};
}
inline State velocities(const Body& b) {
    auto v=b.linear_velocity,w=b.angular_velocity;
    return {bits(v.x),bits(v.y),bits(v.z),bits(w.x),bits(w.y),bits(w.z)};
}
inline Matrix mat(const Mat3& m) {
    Matrix words;
    std::transform(m.a.begin(),m.a.end(),words.begin(),bits);
    return words;
}
inline Mat3 decodeMat(Matrix words) {
    Mat3 m;
    std::transform(words.begin(),words.end(),m.a.begin(),value);
    return m;
}
inline Reaction reaction(const auto& r) {
    return {bits(r.normal_impulse),bits(r.tangent.x),bits(r.tangent.y),bits(r.tangent.z),r.disk};
}
inline Metrics metrics(const ContactBlockMetrics& m) {
    return {m.impact_trials,m.impact_accepts,m.load_trials,m.load_accepts,m.capacity,m.invalid,
            m.exhausted,m.residual,m.seeded_rows,m.seeded_matches,m.linearizations,m.impact_stages,m.load_lines};
}
struct Tape {
    std::ofstream out;
    explicit Tape(const char* path) {
        demand(path,"missing velocity tape path");
        out.exceptions(std::ios::failbit|std::ios::badbit);
        out.open(path,std::ios::binary);
    }
    void start(Word tick,unsigned sub,const WorldConfig& cfg,double h,const auto& rows,
               const auto& bodies,const auto& inertia,const auto& cache) {
        demand(cfg.research_contact_blocks && cfg.research_load_horizon && !cfg.research_floor_support
               && cfg.gravity==Vec3{0,-9.81,0} && cfg.velocity_iterations==4 && h==1./240.
               && cfg.penetration_slop_m==.0015 && cfg.friction==.7,"unexpected velocity configuration");
        write(out,Header{tick,sub,rows.size(),bodies.size(),rows.empty()?0:cache.size(),
                         bits(h),bits(cfg.friction),cfg.velocity_iterations,bits(cfg.gravity.y),
                         bits(cfg.penetration_slop_m)});
        if(rows.empty())return;
        for(const auto& b:bodies) {
            write(out,Node{b.id,static_cast<Word>(b.kind),b.is_static,b.sleeping,bits(b.mass),
                           bits(b.inv_mass),bits(b.local_com.x),bits(b.local_com.y)});
            write(out,std::array<Word,1>{bits(b.local_com.z)});
            write(out,encode(Transform{b.position,b.orientation}));
            write(out,velocities(b));
            write(out,mat(b.inertia_local));write(out,mat(inertia[b.id]));
        }
        for(const auto& r:rows) {
            write(out,encodeKey(r.key));write(out,encode(r.contact));
            write(out,reaction(r));
            write(out,std::array<Word,5>{bits(r.restitution_target),bits(r.slop),bits(r.margin),
                                         bits(r.separation_offset),r.matched});
        }
        for(const auto& [k,v]:cache) {
            // arriving() only reads the key and whether this coefficient is positive.
            write(out,encodeKey(k));write(out,std::array<Word,1>{bits(v.normal_impulse)});
        }
    }
    void afterSeed(const auto& rows,const ContactBlockMetrics& m) {
        write(out,metrics(m));
        for(const auto& r:rows)write(out,reaction(r));
    }
    void finish(const auto& rows,const auto& bodies) {
        if(rows.empty())return;
        for(const auto& b:bodies)write(out,velocities(b));
        for(const auto& r:rows)write(out,reaction(r));
    }
};

struct Frame {
    unsigned tick,sub;
    WorldConfig cfg;
    double h;
    std::vector<Body> bodies;
    std::vector<Mat3> inertia;
    std::vector<Row> rows;
    std::map<Key,CacheValue> cache;
    std::vector<State> expected;
    std::vector<Reaction> seeded,solved;
    Metrics counters;
    explicit Frame(std::ifstream& in,unsigned index) {
        const auto rec=read<Header>(in);
        demand(rec[0]==index/4+1 && rec[1]==index%4 && rec[2]<4096 && rec[3]==217 && rec[4]<4096 &&
               value(rec[5])==1./240. && value(rec[6])==.7 && rec[7]==4 &&
               value(rec[8])==cfg.gravity.y && value(rec[9])==cfg.penetration_slop_m,"invalid frame header");
        tick=rec[0];sub=rec[1];h=value(rec[5]);cfg.friction=value(rec[6]);
        cfg.research_load_horizon=cfg.research_contact_blocks=true;
        if(!rec[2]) {
            demand(!rec[4],"untouched cache expected");counters=read<Metrics>(in);return;
        }
        const auto n=static_cast<unsigned>(rec[3]);
        bodies.resize(n);inertia.resize(n);
        for(unsigned i=0;i<n;++i) {
            auto& b=bodies[i];
            const auto info=read<Node>(in);
            demand(info[0]==i && info[1]<=1 && info[2]==(!i) && info[3]<=1,"invalid node");
            b.id=i;b.kind=static_cast<BodyKind>(info[1]);b.is_static=info[2];b.sleeping=info[3];
            b.mass=value(info[4]);b.inv_mass=value(info[5]);
            b.local_com={value(info[6]),value(info[7]),value(read<std::array<Word,1>>(in)[0])};
            const auto p=decode(read<Pose>(in));
            b.position=p.position;b.orientation=p.rotation;
            const auto state=read<State>(in);
            b.linear_velocity={value(state[0]),value(state[1]),value(state[2])};
            b.angular_velocity={value(state[3]),value(state[4]),value(state[5])};
            b.inertia_local=decodeMat(read<Matrix>(in));inertia[i]=decodeMat(read<Matrix>(in));
        }
        rows.resize(rec[2]);
        for(auto& r:rows) {
            r.key=decodeKey(read<KeyWords>(in),n);r.contact=decode(read<Witness>(in));
            const auto a=read<Reaction>(in);
            r.normal_impulse=value(a[0]);r.tangent={value(a[1]),value(a[2]),value(a[3])};r.disk=a[4];
            const auto d=read<std::array<Word,5>>(in);
            r.restitution_target=value(d[0]);r.slop=value(d[1]);r.margin=value(d[2]);
            r.separation_offset=value(d[3]);r.matched=d[4];
            demand(r.key.kind==r.contact.kind && r.key.feature==r.contact.feature_id,"stale feature");
        }
        for(std::size_t i=0;i<rec[4];++i) {
            const auto k=decodeKey(read<KeyWords>(in),n);
            const auto x=value(read<std::array<Word,1>>(in)[0]);
            demand(cache.emplace_hint(cache.end(),k,CacheValue{x})->first==k && cache.size()==i+1,
                   "duplicate cache key");
        }
        counters=read<Metrics>(in);
        for(std::size_t i=0;i<rows.size();++i)seeded.push_back(read<Reaction>(in));
        for(std::size_t i=0;i<n;++i)expected.push_back(read<State>(in));
        for(std::size_t i=0;i<rows.size();++i)solved.push_back(read<Reaction>(in));
    }
};
} // namespace prp_rows
