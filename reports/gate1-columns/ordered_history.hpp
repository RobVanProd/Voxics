#pragma once
// Read-only during discovery. Stable full-key ordering is the original
// cache contract. The world-facing std::map need not change its type.
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>
namespace voxics::fixed_sweeps {
template<class Key,class Value> class OrderedHistory {
    using Slots=std::vector<std::pair<Key,Value>>;
    Slots values;
public:
    using mapped_type=Value;
    OrderedHistory()=default;
    template<class Input>
    explicit OrderedHistory(const Input& input):values(input.begin(),input.end()) {}

    auto begin()const {return values.cbegin();}
    auto end()const {return values.cend();}
    auto rbegin()const {return values.crbegin();}
    auto lower_bound(const Key& k)const {
        return std::lower_bound(begin(),end(),k,
            [](const auto& slot,const Key& key){return slot.first<key;});
    }
    bool empty()const {return values.empty();}
    auto size()const {return values.size();}
    void reserve(std::size_t n) {values.reserve(n);}
    void clear(){values.clear();}
    // Only append to the tail. Unlike map::emplace_hint an unsorted input
    // is never legal here. Discovery validates and sorts the fresh rows.
    void emplace_hint(typename Slots::const_iterator position,const Key& k,const Value& v) {
        if(position!=values.cend() || (!values.empty() && values.back().first>k))
            throw std::runtime_error("UNORDERED_CONTACT_HISTORY");
        if(!values.empty() && values.back().first==k)
            throw std::runtime_error("DUPLICATE_CONTACT_CACHE_FEATURE");
        values.emplace_back(k,v);
    }
};

template<class Cache,class Rows,class Survivor,class Observe>
void advance(Cache& current,const Rows& rows,Survivor retain,Observe observe) {
    Cache next;
    if constexpr(requires {next.reserve(current.size()+rows.size());})
        next.reserve(current.size()+rows.size());
    const auto emit=[&](const auto& k,const auto& v) {
        if(!next.empty() && next.rbegin()->first==k)
            throw std::runtime_error("DUPLICATE_CONTACT_CACHE_FEATURE");
        next.emplace_hint(next.end(),k,v);
    };
    auto old=current.begin();
    const auto carry=[&] {
        const auto& [key,value]=*old++;
        if(retain(key))emit(key,value);
    };
    for(const auto& c:rows) {
        if(c.contact.separation<=c.margin) {
            while(old!=current.end() && old->first<=c.key)carry();
            emit(c.key,typename Cache::mapped_type{c.contact.normal,c.tangent,c.normal_impulse,
                                                   c.contact.local_a,c.contact.local_b});
        }
        observe(c);
    }
    while(old!=current.end())carry();
    current=std::move(next);
}
} // namespace voxics::fixed_sweeps
