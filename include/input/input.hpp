#pragma once
// Input system: event injection (for headless tests and scripted playback) applied once per simulation step.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "input/input_state.hpp"

namespace ue::input {

struct InputEvent {
    enum class Type : std::uint8_t { KeyDown, KeyUp, MouseMove, MouseDown, MouseUp, Wheel, ReleaseAll } type = Type::KeyDown;
    Key key = Key::A;
    MouseButton button = MouseButton::Left;
    float x = 0, y = 0;  // MouseMove position, or Wheel delta in x

    static InputEvent KeyDown(Key k) { InputEvent e; e.type = Type::KeyDown; e.key = k; return e; }
    static InputEvent KeyUp(Key k) { InputEvent e; e.type = Type::KeyUp; e.key = k; return e; }
    static InputEvent MouseMove(float x, float y) { InputEvent e; e.type = Type::MouseMove; e.x = x; e.y = y; return e; }
    static InputEvent MouseDown(MouseButton b) { InputEvent e; e.type = Type::MouseDown; e.button = b; return e; }
    static InputEvent MouseUp(MouseButton b) { InputEvent e; e.type = Type::MouseUp; e.button = b; return e; }
    static InputEvent Wheel(float d) { InputEvent e; e.type = Type::Wheel; e.x = d; return e; }
    static InputEvent ReleaseAll() { InputEvent e; e.type = Type::ReleaseAll; return e; }
};

// Usage per simulation step:  system.BeginStep();  ...components read state...  (repeat)
// BeginStep() clears the previous step's pressed/released edges, then applies, in injection order:
//   1. events queued with Inject() since the last step, then
//   2. events scripted for exactly this step with InjectAt(step, ...).
// A platform host calls Inject() from its event pump; a test or recording calls InjectAt().
class InputSystem {
public:
    // Returns false (event discarded) when the event carries an invalid key/button or a non-finite value.
    bool Inject(const InputEvent& e) {
        if (!Valid(e)) return false;
        queue_.push_back(e);
        return true;
    }
    bool InjectAt(std::uint64_t step, const InputEvent& e) {
        if (!Valid(e)) return false;
        scripted_.push_back({step, seq_++, e});
        return true;
    }

    void BeginStep() {
        keyboard_.EndStep();
        mouse_.EndStep();
        for (auto& e : queue_) Apply(e);
        queue_.clear();
        std::vector<Scripted> due;
        for (auto it = scripted_.begin(); it != scripted_.end();) {
            if (it->step <= step_) { due.push_back(*it); it = scripted_.erase(it); } else ++it;
        }
        std::stable_sort(due.begin(), due.end(), [](const Scripted& a, const Scripted& b) { return a.step != b.step ? a.step < b.step : a.seq < b.seq; });
        for (auto& s : due) Apply(s.ev);
        ++step_;
    }

    const KeyboardState& Keyboard() const { return keyboard_; }
    const MouseState& Mouse() const { return mouse_; }
    std::uint64_t Step() const { return step_; }  // number of BeginStep() calls so far
    size_t PendingScripted() const { return scripted_.size(); }
    void Reset() { keyboard_ = KeyboardState{}; mouse_ = MouseState{}; queue_.clear(); scripted_.clear(); step_ = 0; seq_ = 0; }

private:
    struct Scripted { std::uint64_t step, seq; InputEvent ev; };
    static bool Valid(const InputEvent& e) {
        using T = InputEvent::Type;
        switch (e.type) {
            case T::KeyDown: case T::KeyUp: return (unsigned)e.key < (unsigned)kKeyCount;
            case T::MouseDown: case T::MouseUp: return (unsigned)e.button < (unsigned)kMouseButtonCount;
            case T::MouseMove: return std::isfinite(e.x) && std::isfinite(e.y);
            case T::Wheel: return std::isfinite(e.x);
            case T::ReleaseAll: return true;
        }
        return false;
    }
    void Apply(const InputEvent& e) {
        using T = InputEvent::Type;
        switch (e.type) {
            case T::KeyDown: keyboard_.SetKey(e.key, true); break;
            case T::KeyUp: keyboard_.SetKey(e.key, false); break;
            case T::MouseMove: mouse_.Move(e.x, e.y); break;
            case T::MouseDown: mouse_.SetButton(e.button, true); break;
            case T::MouseUp: mouse_.SetButton(e.button, false); break;
            case T::Wheel: mouse_.Scroll(e.x); break;
            case T::ReleaseAll: keyboard_.ReleaseAll(); mouse_.ReleaseAll(); break;
        }
    }
    KeyboardState keyboard_;
    MouseState mouse_;
    std::vector<InputEvent> queue_;
    std::vector<Scripted> scripted_;
    std::uint64_t step_ = 0, seq_ = 0;
};

}  // namespace ue::input
