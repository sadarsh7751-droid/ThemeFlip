// These assertions are the test cases. Run them in Release builds too.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include "ThemeDecision.h"
#include <iostream>
using namespace themeflip;
int main() {
    assert(Identify({true,true}) == Mode::Light);
    assert(Identify({false,false}) == Mode::Dark);
    assert(Identify({true,false}) == Mode::Mixed);
    assert(Identify({false,true}) == Mode::Mixed);
    assert(NextMode({true,true}) == Mode::Dark);
    assert(NextMode({false,false}) == Mode::Light);
    assert(NextMode({true,false}) == Mode::Dark);
    assert(NextMode({false,true}) == Mode::Light);
    assert(Identify(ForMode(Mode::Dark)) == Mode::Dark);
    assert(Identify(ForMode(Mode::Light)) == Mode::Light);
    std::cout << "Theme decision tests: 10 passed\n";
}
