#pragma once

#include "player.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

namespace voxics::game {
// Contact-driven granular audio. This generator shares no random state
// with the world. One 60 Hz tick is 800 mono frames at 48 kHz.
struct Mixer {
    double rumble{},chip{},crack{},low{},mid{},phase{},last{};
    unsigned seed{417};
    void render(Sounds events,std::span<float> dst) {
        rumble=std::min(1.,rumble+events.impact*.57+events.crush*.44);
        chip=std::min(1.,chip+events.shards*.4+events.impact*.21);
        crack=std::min(1.,crack+events.crush+.16*events.shards);
        for(auto& sample:dst) {
            seed=seed*1664525u+1013904223u;
            double noise=double(seed>>8)/8388608.-1;
            low+=(noise-low)*.016;
            mid+=(noise-mid)*.106;
            double air=noise-last;
            last=noise;
            phase+=.006+.004*rumble;
            sample=float(.7*std::tanh((2.7*low+.16*std::sin(phase))*rumble+
                                        (mid*.58+air*.092)*chip+noise*.27*crack));
            rumble*=.999887;
            chip*=.99972;
            crack*=.9989;
        }
    }
};
} // namespace voxics::game
