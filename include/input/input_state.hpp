#pragma once
// Device state with per-step transitions (pressed / released) for keyboard and mouse. No platform code.
#include <array>
#include <cstdint>
#include <string>

namespace ue::input {

enum class Key : std::uint8_t {
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    Space, Enter, Escape, Tab, Left, Right, Up, Down, LShift, LCtrl, Delete,
    Count
};
constexpr int kKeyCount = (int)Key::Count;

enum class MouseButton : std::uint8_t { Left, Middle, Right, Count };
constexpr int kMouseButtonCount = (int)MouseButton::Count;

inline const char* ToString(Key k) {
    static const char* const names[kKeyCount] = {
        "A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z",
        "0","1","2","3","4","5","6","7","8","9","Space","Enter","Escape","Tab","Left","Right","Up","Down","LShift","LCtrl","Delete"};
    return (unsigned)k < (unsigned)kKeyCount ? names[(int)k] : "?";
}
inline bool ParseKey(const std::string& s, Key& out) {
    for (int i = 0; i < kKeyCount; ++i) if (s == ToString((Key)i)) { out = (Key)i; return true; }
    return false;
}
inline const char* ToString(MouseButton b) {
    switch (b) { case MouseButton::Left: return "MouseLeft"; case MouseButton::Middle: return "MouseMiddle"; case MouseButton::Right: return "MouseRight"; default: return "?"; }
}
inline bool ParseMouseButton(const std::string& s, MouseButton& out) {
    for (int i = 0; i < kMouseButtonCount; ++i) if (s == ToString((MouseButton)i)) { out = (MouseButton)i; return true; }
    return false;
}

struct ButtonState {
    bool down = false, pressed = false, released = false;
    // Transitions are edge-triggered: repeated Set(true) while already down does nothing.
    void Set(bool d) {
        if (d == down) return;
        down = d;
        if (d) pressed = true; else released = true;
    }
    void EndStep() { pressed = released = false; }
};

class KeyboardState {
public:
    bool SetKey(Key k, bool down) { if (!Valid(k)) return false; keys_[(size_t)k].Set(down); return true; }
    bool Down(Key k) const { return Valid(k) && keys_[(size_t)k].down; }
    bool Pressed(Key k) const { return Valid(k) && keys_[(size_t)k].pressed; }
    bool Released(Key k) const { return Valid(k) && keys_[(size_t)k].released; }
    void EndStep() { for (auto& b : keys_) b.EndStep(); }
    void ReleaseAll() { for (auto& b : keys_) b.Set(false); }
private:
    static bool Valid(Key k) { return (unsigned)k < (unsigned)kKeyCount; }
    std::array<ButtonState, kKeyCount> keys_{};
};

class MouseState {
public:
    float x = 0, y = 0;    // position in window pixels
    float dx = 0, dy = 0;  // movement accumulated during the current step
    float wheel = 0;       // wheel delta accumulated during the current step
    void Move(float nx, float ny) { dx += nx - x; dy += ny - y; x = nx; y = ny; }
    void Scroll(float d) { wheel += d; }
    bool SetButton(MouseButton b, bool down) { if (!Valid(b)) return false; buttons_[(size_t)b].Set(down); return true; }
    bool Down(MouseButton b) const { return Valid(b) && buttons_[(size_t)b].down; }
    bool Pressed(MouseButton b) const { return Valid(b) && buttons_[(size_t)b].pressed; }
    bool Released(MouseButton b) const { return Valid(b) && buttons_[(size_t)b].released; }
    void EndStep() { for (auto& b : buttons_) b.EndStep(); dx = dy = wheel = 0; }
    void ReleaseAll() { for (auto& b : buttons_) b.Set(false); }
private:
    static bool Valid(MouseButton b) { return (unsigned)b < (unsigned)kMouseButtonCount; }
    std::array<ButtonState, kMouseButtonCount> buttons_{};
};

}  // namespace ue::input
