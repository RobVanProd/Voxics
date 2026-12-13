#pragma once

#include "game.hpp"

struct SDL_Window;

namespace voxics::millgame {
// Optional desktop consumer of the same immutable material snapshot.
// Only the SDL thread issues GL commands. No simulation dependency on GL.
class GlScene {
public:
    static void configure();
    GlScene(SDL_Window*,int width,int height,bool verify);
    ~GlScene();
    Timings draw(const Frame&,const Controls&,std::span<Color> scratch,
                 const std::function<void()>& beforePaint,bool finish);
    void read(std::span<Color> output);
    void show();
private:
    struct Impl;
    std::unique_ptr<Impl> scene_;
};
} // namespace voxics::millgame
