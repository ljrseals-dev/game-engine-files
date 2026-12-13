#pragma once
// Engine lifecycle states and the legal transitions between them.
namespace ue::runtime {

enum class EngineState { Uninitialized, Initializing, Running, Paused, Stopping, Stopped, Error };

inline const char* ToString(EngineState s) {
    switch (s) {
        case EngineState::Uninitialized: return "Uninitialized";
        case EngineState::Initializing: return "Initializing";
        case EngineState::Running: return "Running";
        case EngineState::Paused: return "Paused";
        case EngineState::Stopping: return "Stopping";
        case EngineState::Stopped: return "Stopped";
        case EngineState::Error: return "Error";
    }
    return "?";
}

// Uninitialized -> Initializing            Initialize()  (stays Initializing until Start())
// Initializing  -> Running                 Start()
// Running <-> Paused                       Pause() / Resume()
// Initializing | Running | Paused | Error -> Stopping -> Stopped    Shutdown()
// Stopped -> Initializing                  Initialize() again (engines are restartable)
// any live state -> Error                  a hook failed or threw
inline bool CanTransition(EngineState from, EngineState to) {
    using S = EngineState;
    switch (from) {
        case S::Uninitialized: return to == S::Initializing || to == S::Error;
        case S::Initializing: return to == S::Running || to == S::Stopping || to == S::Error;
        case S::Running: return to == S::Paused || to == S::Stopping || to == S::Error;
        case S::Paused: return to == S::Running || to == S::Stopping || to == S::Error;
        case S::Stopping: return to == S::Stopped || to == S::Error;
        case S::Stopped: return to == S::Initializing;
        case S::Error: return to == S::Stopping;
    }
    return false;
}

}  // namespace ue::runtime
