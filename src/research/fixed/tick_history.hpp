#pragma once
// Transient substep history. The persistent World and its snapshots still own
// maps. Only the fixed-work build stores ordered slots inside a physics tick.
#include <algorithm>
#include <cstddef>
#include <map>
#include <set>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace voxics::fixed_work {

template<class Key,class Value>
class OrderedSlots {
    using Slot=std::pair<Key,Value>;
    std::vector<Slot> data_;
public:
    OrderedSlots()=default;
    explicit OrderedSlots(const std::map<Key,Value>& input):data_(input.begin(),input.end()) {}

    void reserve(std::size_t n){data_.reserve(n);}
    std::size_t bytes()const{return data_.capacity()*sizeof(Slot);}
    std::size_t size()const{return data_.size();}
    auto begin()const{return data_.cbegin();}
    auto end()const{return data_.cend();}
    auto lower_bound(const Key& k)const {
        return std::lower_bound(begin(),end(),k,
            [](const auto& slot,const Key& key){return slot.first<key;});
    }
    void append(const Key& k,const Value& v) {
        if(!data_.empty()) {
            if(data_.back().first==k)throw std::runtime_error("DUPLICATE_CONTACT_CACHE_FEATURE");
            if(data_.back().first>k)throw std::runtime_error("UNORDERED_CONTACT_HISTORY");
        }
        data_.emplace_back(k,v);
    }
};

template<bool flat,class Key,class Value,class CachedContact,class Link>
class TickHistory {
    using Cache=std::conditional_t<flat,OrderedSlots<Key,Value>,std::map<Key,Value>>;
    using It=decltype(std::declval<const Cache&>().begin());
    Cache solved_;
    std::conditional_t<flat,std::vector<Link>,std::set<Link>> queried_;
    std::size_t peak_{};

    // Interval into the immutable, sorted old cohort. It covers all revisions
    // for one pair. Valid only through the end of this discovery's hydration.
    struct Interval {
        It first,last;
        struct Ref { const Key& key; const Value& impulse; };
        std::size_t size()const{return static_cast<std::size_t>(last-first);}
        Ref operator[](std::size_t index)const {
            const auto& slot=first[static_cast<std::ptrdiff_t>(index)];
            return {slot.first,slot.second};
        }
    };

    class Index {
        const Cache& solved_;
        std::span<const Link> pairs_;
        std::vector<Interval> spans_;
        const Interval& at(std::size_t index,const Key& lower)const {
            if(index>=spans_.size() || !(pairs_[index]==Link{lower.a,lower.b}))
                throw std::runtime_error("MISMATCHED_CONTACT_PAIR_INDEX");
            return spans_[index];
        }
    public:
        Index(const Cache& old,std::span<const Link> pairs):solved_(old),pairs_(pairs) {
            if constexpr(flat) {
                spans_.reserve(pairs.size());
                auto cursor=old.begin();
                for(std::size_t i=0;i<pairs.size();++i) {
                    const auto& link=pairs[i];
                    if(i && !(pairs[i-1]<link))throw std::runtime_error("UNORDERED_CONTACT_PAIRS");
                    while(cursor!=old.end() && Link{cursor->first.a,cursor->first.b}<link)++cursor;
                    const auto begin=cursor;
                    while(cursor!=old.end() && Link{cursor->first.a,cursor->first.b}==link)++cursor;
                    spans_.push_back({begin,cursor});
                }
            }
        }

        std::size_t bytes()const{return spans_.capacity()*sizeof(Interval);}
        // The discovery loop still stops at the first key outside the pair.
        It first(std::size_t index,const Key& lower)const {
            if constexpr(flat)return at(index,lower).first;
            else return solved_.lower_bound(lower);
        }
        auto previous(std::size_t index,const Key& lower)const {
            if constexpr(flat)return at(index,lower);
            else {
                std::vector<CachedContact> old;
                for(auto it=solved_.lower_bound(lower);it!=solved_.end()
                    && it->first.a==lower.a && it->first.b==lower.b;++it)
                    old.push_back({it->first,it->second});
                return old;
            }
        }
    };
public:
    explicit TickHistory(const std::map<Key,Value>& cache):solved_(cache) {}
    const Cache& solved()const{return solved_;}
    std::size_t peakBytes()const{return peak_;}

    // Every scheduled pair is merged once in sorted order, even if no
    // contact survives. No query set, span or old slot is mutated by a worker.
    void prepare(std::vector<Link>&&)=delete;
    auto prepare(const std::vector<Link>& pairs) {
        queried_.clear();
        Index index(solved_,pairs);
        if constexpr(flat) {
            // The previous vector's allocation can coexist with the current
            // scheduled queries until finish() takes ownership of that buffer.
            peak_=std::max(peak_,solved_.bytes()+index.bytes()
                           +(queried_.capacity()+pairs.capacity())*sizeof(Link));
        }
        return index;
    }
    void mark(const Link& link) {
        if constexpr(!flat)queried_.insert(link);
    }
    void finish(std::vector<Link>&& pairs) {
        if constexpr(flat)queried_=std::move(pairs);
    }
    bool queried(const Link& link)const {
        if constexpr(flat)return std::binary_search(queried_.begin(),queried_.end(),link);
        else return queried_.contains(link);
    }

    template<class Rows,class Retain,class Observe>
    void advance(const Rows& rows,Retain retain,Observe observe) {
        Cache next;
        const auto impulse=[](const auto& c) {
            return Value{c.contact.normal,c.tangent,c.normal_impulse,c.contact.local_a,c.contact.local_b};
        };
        if constexpr(flat) {
            // Merge two runs, never re-sort the survivor cohort. For equal
            // keys test carry first so duplicates fail before observing the row.
            next.reserve(solved_.size()+rows.size());
            auto old=solved_.begin();
            const auto carry=[&] {
                const auto& [key,value]=*old++;
                if(retain(key))next.append(key,value);
            };
            for(const auto& c:rows) {
                if(c.contact.separation<=c.margin) {
                    while(old!=solved_.end() && old->first<=c.key)carry();
                    next.append(c.key,impulse(c));
                }
                observe(c);
            }
            while(old!=solved_.end())carry();
            peak_=std::max(peak_,solved_.bytes()+next.bytes()+queried_.capacity()*sizeof(Link));
        } else {
            for(const auto& [key,value]:solved_)if(retain(key))next.emplace(key,value);
            for(const auto& c:rows) {
                if(c.contact.separation<=c.margin && !next.emplace(c.key,impulse(c)).second)
                    throw std::runtime_error("DUPLICATE_CONTACT_CACHE_FEATURE");
                observe(c);
            }
        }
        solved_=std::move(next);
    }
};
} // namespace voxics::fixed_work
