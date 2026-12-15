#pragma once
#include "render.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace voxics::millgame {
struct Action {
    std::uint64_t tick;
    Edit edit;
};
using Tape=std::vector<Action>;

Tape demonstration();
Tape parseTape(std::string_view text);
std::string writeTape(const Tape& tape);

struct Step {
    Metrics metrics;
    double physics{},snapshot{};
    int steps{},misses{};
    std::optional<Action> last;
};
class Player {
public:
    explicit Player(const Site&,unsigned workers=1,bool prepareReleases=true,bool brittleGlass=false);
    void reset(Tape plan={});
    void replay();
    const Tape& actions() const {return tape_;}
    const World& simulation() const {return world_;}
    int played() const {return int(cursor_);}
    bool pending() const {return cursor_<tape_.size();}
    Step advance(int steps,std::optional<Edit>,Frame& out,std::function<void()> onPublication={},
                 std::function<void()> onChips={},std::function<void()> onSurfaces={});
private:
    World world_;
    Tape tape_;
    size_t cursor_{};
};

enum class Tool {None,Smaller,Larger,Pause,Slow,Replay,Reset,Demo,Help};
struct Controls {
    Camera camera{};
    double radius=1.6;
    double fps{};
    bool visible=true,paused{},slow{},help{},muted{},demo{};
    int edits{},misses{},planned{};
    Tool hover{};
    Hit hit{};
    std::string notice;
    void scale(int direction);
    void orbit(double dx,double dy);
    void pan(double dx,double dy,int h);
    void zoom(double amount);
    void home();
    void aim(const Frame&,double x,double y,int w,int h);
};
Tool toolAt(int x,int y,int w,int h);
void overlay(std::span<Color>,int w,int h,const Frame&,const Controls&,bool transparent=false);
} // namespace voxics::millgame
