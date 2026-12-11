#ifdef NDEBUG
#undef NDEBUG
#endif
#include "SkyTransition.h"
#include <cassert>

int main() {
    for (bool dark : {false, true}) {
        panel::SkyTransition flight;
        flight.Begin(panel::SkyPose::Rest(!dark), dark, 100);
        assert(flight.duration == 650);
        const auto middle = flight.At(425);
        assert(middle.night == .5f);
        assert(dark ? middle.sun > 0 && middle.moon > 0 : middle.sun < 0 && middle.moon < 0);
        const auto end = flight.At(900);
        assert(end.night == (dark ? 1.0f : 0.0f));
        assert(dark ? end.moon == 0 : end.sun == 0);
        for (int n = 0; n < 20; ++n) {
            const double now = flight.start + flight.duration * .27;
            const auto prior = flight.At(now);
            flight.Begin(prior, flight.to.night == 0, now);
            const auto next = flight.At(now);
            assert(next.night == prior.night && next.sun == prior.sun && next.moon == prior.moon);
        }
    }
}
