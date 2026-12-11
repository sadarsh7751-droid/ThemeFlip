#pragma once
#include <algorithm>
#include <cmath>

namespace panel {
struct SkyPose {
    float night; // 0 = daylight, 1 = night
    float sun;   // Horizontal offsets from each body's resting position.
    float moon;
    static SkyPose Rest(bool dark) {
        return dark ? SkyPose{1, 1, 0} : SkyPose{0, 0, -1};
    }
};

struct SkyTransition {
    SkyPose from{}, to{};
    double start = 0, duration = 650;
    void Begin(SkyPose visible, bool dark, double now) {
        from = visible;
        // An entirely hidden body can enter from the opposite horizon. Visible
        // objects always start exactly where the last frame left them.
        if (dark && from.night == 0)
            from.moon = 1;
        if (!dark && from.night == 1)
            from.sun = -1;
        to = SkyPose::Rest(dark);
        start = now;
        duration = 650.0 * std::clamp(std::abs(to.night - from.night), 0.20f, 1.0f);
    }
    SkyPose At(double now) const {
        const float t = static_cast<float>(std::clamp((now - start) / duration, 0.0, 1.0));
        const float ease = t * t * (3 - 2 * t);
        const auto mix = [ease](float a, float b) { return a + (b - a) * ease; };
        return {mix(from.night, to.night), mix(from.sun, to.sun), mix(from.moon, to.moon)};
    }
};
} // namespace panel
