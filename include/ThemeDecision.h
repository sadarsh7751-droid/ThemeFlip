#pragma once

namespace themeflip {

enum class Mode { Light, Dark, Mixed };

struct Snapshot {
    bool appsLight = true;     // Windows apps default to light if the value is absent.
    bool systemLight = false;  // Windows system default can be dark if the value is absent.
};

inline Mode Identify(Snapshot state) noexcept {
    if (state.appsLight != state.systemLight) return Mode::Mixed;
    return state.appsLight ? Mode::Light : Mode::Dark;
}

// In mixed mode, follow the current apps preference as the user's cue.
// One click always sets BOTH preferences to a consistent light or dark mode.
inline Mode NextMode(Snapshot state) noexcept {
    return state.appsLight ? Mode::Dark : Mode::Light;
}

inline Snapshot ForMode(Mode mode) noexcept {
    return mode == Mode::Dark ? Snapshot{false, false} : Snapshot{true, true};
}

}  // namespace themeflip
