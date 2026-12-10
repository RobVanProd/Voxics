// Observation only: fresh geometry at saved outer-tick poses of frozen Attempt 2.
// No World, integration, response impulse, or alternative manifold selection.
// Comparisons span a complete outer tick, not the actual substep cache interval.
#include "voxics/collision.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
constexpr double margin=.005;
struct Pose {Vec3 position{};Quat orientation{};};
struct Point {double x{},y{};std::size_t index{};};
struct Observation {std::vector<Contact> raw,selected;};

int bucket(Vec3 n) {
    constexpr double c=.57735026918962576451;
    constexpr std::array<Vec3,14> dirs{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},
        {0,0,1},{0,0,-1},{c,c,c},{c,c,-c},{c,-c,c},{c,-c,-c},
        {-c,c,c},{-c,c,-c},{-c,-c,c},{-c,-c,-c}}};
    int best=0;double score=dot(n,dirs[0]);
    for(int i=1;i<14;++i)if(dot(n,dirs[static_cast<std::size_t>(i)])>score) {
        best=i;score=dot(n,dirs[static_cast<std::size_t>(i)]);
    }
    return best;
}
unsigned category(const Contact& c) {return c.separation<0?0U:c.separation<=margin?1U:2U;}
double cross2(Point a,Point b,Point c) {return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);}
std::vector<Point> hull(std::vector<Point> p) {
    std::sort(p.begin(),p.end(),[](Point a,Point b){return a.x!=b.x?a.x<b.x:a.y<b.y;});
    p.erase(std::unique(p.begin(),p.end(),[](Point a,Point b){return a.x==b.x&&a.y==b.y;}),p.end());
    if(p.size()<3)return p;
    std::vector<Point> h;
    // This observation-only 1e-14 m^2 tolerance removes machine-scale collinear
    // hull vertices. It never changes source candidates, depths, or selection.
    for(const auto a:p) {
        while(h.size()>=2&&cross2(h[h.size()-2],h.back(),a)<=1e-14)h.pop_back();
        h.push_back(a);
    }
    const auto lower=h.size()+1;
    for(std::size_t i=p.size()-1;i-->0;) {
        const auto a=p[i];
        while(h.size()>=lower&&cross2(h[h.size()-2],h.back(),a)<=1e-14)h.pop_back();
        h.push_back(a);
    }
    h.pop_back();return h;
}
double area(const std::vector<Point>& p) {
    double a=0;
    for(std::size_t i=0;i<p.size();++i) {
        const auto j=(i+1)%p.size();a+=p[i].x*p[j].y-p[j].x*p[i].y;
    }
    return std::abs(a)*.5;
}
double edgeDistance(Point p,const std::vector<Point>& h) {
    if(h.empty())return 0;
    double d=std::numeric_limits<double>::infinity();
    for(std::size_t i=0;i<h.size();++i) {
        Point a=h[i],b=h[(i+1)%h.size()];
        const double dx=b.x-a.x,dy=b.y-a.y,den=dx*dx+dy*dy;
        const double t=den>0?std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/den,0.,1.):0;
        d=std::min(d,std::hypot(p.x-a.x-t*dx,p.y-a.y-t*dy));
    }
    return d;
}
void vec(std::ostream& o,Vec3 v){o<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
void contact(std::ostream& o,const Contact& c) {
    o<<"{\"id\":"<<c.feature_id<<",\"optimized\":"<<((c.feature_id>>62)&1)
      <<",\"bucket\":"<<bucket(c.normal)<<",\"separation\":"<<c.separation<<",\"a\":";
    vec(o,c.local_a);o<<",\"b\":";vec(o,c.local_b);o<<",\"normal\":";vec(o,c.normal);o<<'}';
}
struct Nearest {int index=-1;double distance=std::numeric_limits<double>::infinity();double cosine{};};
Nearest nearest(const Contact& c,const std::vector<Contact>& rows,bool same_id=false) {
    Nearest n;
    for(std::size_t i=0;i<rows.size();++i) {
        const auto& r=rows[i];const double cosine=dot(c.normal,r.normal);
        if(c.kind!=r.kind||cosine<=.98||(same_id&&c.feature_id!=r.feature_id))continue;
        const double d=std::sqrt(std::max(lengthSquared(c.local_a-r.local_a),lengthSquared(c.local_b-r.local_b)));
        if(d<n.distance){n={static_cast<int>(i),d,cosine};}
    }
    return n;
}
void nearestJson(std::ostream& o,Nearest n,const std::vector<Contact>& rows) {
    if(n.index<0){o<<"null";return;}
    o<<"{\"distance\":"<<n.distance<<",\"cosine\":"<<n.cosine<<",\"row\":";
    contact(o,rows[static_cast<std::size_t>(n.index)]);o<<'}';
}
std::map<unsigned,std::array<Pose,7>> readPoses(const char* path) {
    std::ifstream in(path);if(!in)throw std::runtime_error("cannot read body poses");
    std::string line;std::getline(in,line);std::map<unsigned,std::array<Pose,7>> result;
    while(std::getline(in,line)) {
        std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);
        unsigned tick=0,id=0;Pose p;row>>tick>>id>>p.position.x>>p.position.y>>p.position.z
          >>p.orientation.w>>p.orientation.x>>p.orientation.y>>p.orientation.z;
        if(!row||id<1||id>6)throw std::runtime_error("malformed pose row");
        result[tick][id]=p;
    }
    return result;
}
}
int main(int argc,char** argv) {
    try {
        if(argc!=2)throw std::runtime_error("usage: observer BODY_CSV > OUTPUT_JSONL");
        const auto poses=readPoses(argv[1]);
        BrickMap map({5,5,5},.1);
        for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)map.setVoxel(x,y,z,1);
        const Vec3 center=map.massProperties().center;
        const CollisionShape shape(map);std::array<Observation,6> previous;
        std::cout<<std::setprecision(17);
        for(unsigned tick=59;tick<=170;++tick)for(unsigned a=1;a<6;++a) {
            const auto pa=poses.at(tick)[a],pb=poses.at(tick)[a+1];
            const Transform ta{pa.position-rotate(pa.orientation,center),pa.orientation};
            const Transform tb{pb.position-rotate(pb.orientation,center),pb.orientation};
            Observation now;NarrowphaseStats stats;
            const auto m=collide({&shape,ta},{&shape,tb},margin,stats,margin,&now.raw);
            now.selected.assign(m.contacts.begin(),m.contacts.begin()+m.count);
            if(stats.invalid_gradients||stats.saturated_queries||stats.outside_band_queries||stats.projection_failures)
                throw std::runtime_error("invalid static geometry");
            std::cout<<"{\"tick\":"<<tick<<",\"a\":"<<a<<",\"b\":"<<a+1<<",\"raw_count\":"<<now.raw.size()
                <<",\"duplicate_count\":"<<stats.duplicate_contacts<<",\"selected\":[";
            for(std::size_t i=0;i<now.selected.size();++i){if(i)std::cout<<',';contact(std::cout,now.selected[i]);}
            std::cout<<"],\"groups\":[";bool first=true;
            for(int k=0;k<14;++k) {
                std::vector<std::size_t> indices;unsigned best_category=3;
                for(std::size_t i=0;i<now.raw.size();++i)if(bucket(now.raw[i].normal)==k) {
                    best_category=std::min(best_category,category(now.raw[i]));indices.push_back(i);
                }
                if(indices.empty())continue;
                std::size_t deepest=indices.front();
                for(const auto i:indices)if(now.raw[i].separation<now.raw[deepest].separation
                    ||(now.raw[i].separation==now.raw[deepest].separation&&now.raw[i].feature_id<now.raw[deepest].feature_id))deepest=i;
                const Vec3 n=now.raw[deepest].normal,axis=std::abs(n.x)<.7?Vec3{1,0,0}:Vec3{0,1,0};
                const Vec3 u=normalized(cross(n,axis)),v=cross(n,u);
                const auto project=[&](const Contact& c,std::size_t index) {
                    const Vec3 p=ta.apply(c.local_a);return Point{dot(p,u),dot(p,v),index};
                };
                std::vector<Point> eligible,kept;
                for(const auto i:indices)if(category(now.raw[i])==best_category)eligible.push_back(project(now.raw[i],i));
                bool preserved=false;
                for(std::size_t i=0;i<now.selected.size();++i)if(bucket(now.selected[i].normal)==k) {
                    kept.push_back(project(now.selected[i],i));
                    if(now.selected[i].separation==now.raw[deepest].separation)preserved=true;
                }
                const auto raw_hull=hull(eligible),kept_hull=hull(kept);const Point dp=project(now.raw[deepest],deepest);
                if(!first)std::cout<<',';first=false;
                std::cout<<"{\"bucket\":"<<k<<",\"eligible_class\":"<<best_category<<",\"raw_group_count\":"<<indices.size()
                    <<",\"eligible_count\":"<<eligible.size()<<",\"selected_count\":"<<kept.size()
                    <<",\"deepest_preserved\":"<<preserved<<",\"deepest\":";contact(std::cout,now.raw[deepest]);
                std::cout<<",\"deepest_plane\":["<<dp.x<<','<<dp.y<<"],\"deepest_hull_edge_distance\":"<<edgeDistance(dp,raw_hull)
                    <<",\"raw_hull_area\":"<<area(raw_hull)<<",\"selected_hull_area\":"<<area(kept_hull)<<",\"raw_hull\":[";
                for(std::size_t i=0;i<raw_hull.size();++i) {
                    if(i)std::cout<<',';const auto p=raw_hull[i];
                    std::cout<<"{\"plane\":["<<p.x<<','<<p.y<<"],\"row\":";contact(std::cout,now.raw[p.index]);std::cout<<'}';
                }
                std::cout<<"]}";
            }
            std::cout<<"],\"previous_selected_matches\":[";
            for(std::size_t i=0;i<previous[a].selected.size();++i) {
                if(i)std::cout<<',';const auto& old=previous[a].selected[i];
                std::cout<<"{\"old\":";contact(std::cout,old);std::cout<<",\"raw\":";
                nearestJson(std::cout,nearest(old,now.raw),now.raw);std::cout<<",\"selected\":";
                nearestJson(std::cout,nearest(old,now.selected),now.selected);std::cout<<",\"same_id_raw\":";
                nearestJson(std::cout,nearest(old,now.raw,true),now.raw);std::cout<<'}';
            }
            std::cout<<"],\"current_selected_matches\":[";
            for(std::size_t i=0;i<now.selected.size();++i) {
                if(i)std::cout<<',';const auto& c=now.selected[i];
                std::cout<<"{\"current\":";contact(std::cout,c);std::cout<<",\"previous\":";
                nearestJson(std::cout,nearest(c,previous[a].selected),previous[a].selected);std::cout<<'}';
            }
            std::cout<<"]}\n";previous[a]=std::move(now);
        }
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
