// Input: transitions, injection, scripted playback, action maps, invalid input.
#include <limits>
#include "test_util.hpp"
#include "input/action_map.hpp"
#include "input/input.hpp"
using namespace ue::input;

int main() {
    // Button transitions are edge-triggered and last exactly one step
    {
        InputSystem in;
        in.Inject(InputEvent::KeyDown(Key::Space)); in.Inject(InputEvent::KeyDown(Key::Space));  // repeat: no second edge
        in.BeginStep();
        CHECK(in.Keyboard().Down(Key::Space) && in.Keyboard().Pressed(Key::Space) && !in.Keyboard().Released(Key::Space));
        in.BeginStep();
        CHECK(in.Keyboard().Down(Key::Space) && !in.Keyboard().Pressed(Key::Space));
        in.Inject(InputEvent::KeyUp(Key::Space)); in.BeginStep();
        CHECK(!in.Keyboard().Down(Key::Space) && in.Keyboard().Released(Key::Space));
        in.BeginStep(); CHECK(!in.Keyboard().Released(Key::Space));
        // press and release inside one step: both edges visible, key ends up
        in.Inject(InputEvent::KeyDown(Key::W)); in.Inject(InputEvent::KeyUp(Key::W)); in.BeginStep();
        CHECK(in.Keyboard().Pressed(Key::W) && in.Keyboard().Released(Key::W) && !in.Keyboard().Down(Key::W));
        CHECK(in.Step() == 5);
    }
    // Mouse: position, delta accumulation, buttons, wheel; deltas reset each step
    {
        InputSystem in;
        in.Inject(InputEvent::MouseMove(10, 20)); in.Inject(InputEvent::MouseMove(15, 18)); in.Inject(InputEvent::Wheel(2)); in.Inject(InputEvent::Wheel(1));
        in.Inject(InputEvent::MouseDown(MouseButton::Left)); in.BeginStep();
        CHECK(in.Mouse().x == 15 && in.Mouse().y == 18 && in.Mouse().dx == 15 && in.Mouse().dy == 18 && in.Mouse().wheel == 3);
        CHECK(in.Mouse().Pressed(MouseButton::Left) && in.Mouse().Down(MouseButton::Left) && !in.Mouse().Down(MouseButton::Right));
        in.BeginStep();
        CHECK(in.Mouse().dx == 0 && in.Mouse().wheel == 0 && in.Mouse().x == 15 && !in.Mouse().Pressed(MouseButton::Left) && in.Mouse().Down(MouseButton::Left));
        in.Inject(InputEvent::MouseUp(MouseButton::Left)); in.BeginStep(); CHECK(in.Mouse().Released(MouseButton::Left));
    }
    // Invalid events are rejected, never corrupt state
    {
        InputSystem in; InputEvent bad = InputEvent::KeyDown(Key::A); bad.key = (Key)200;
        CHECK(!in.Inject(bad) && !in.InjectAt(0, bad));
        InputEvent badm = InputEvent::MouseDown(MouseButton::Left); badm.button = (MouseButton)9; CHECK(!in.Inject(badm));
        CHECK(!in.Inject(InputEvent::MouseMove(std::numeric_limits<float>::quiet_NaN(), 0)) && !in.Inject(InputEvent::Wheel(std::numeric_limits<float>::infinity())));
        in.BeginStep(); CHECK(in.Mouse().x == 0);
        KeyboardState k; CHECK(!k.SetKey((Key)99, true) && !k.Down((Key)99) && !k.Pressed((Key)99) && !k.Released((Key)99));
        MouseState m; CHECK(!m.SetButton((MouseButton)7, true) && !m.Down((MouseButton)7));
        CHECK(std::string(ToString((Key)250)) == "?");
    }
    // Scripted injection: deterministic, step-exact, ordered
    {
        InputSystem in;
        in.InjectAt(2, InputEvent::KeyDown(Key::D)); in.InjectAt(4, InputEvent::KeyUp(Key::D)); in.InjectAt(2, InputEvent::KeyUp(Key::D));
        CHECK(in.PendingScripted() == 3);
        in.BeginStep(); CHECK(!in.Keyboard().Down(Key::D));  // step 0
        in.BeginStep(); CHECK(!in.Keyboard().Down(Key::D));  // step 1
        in.BeginStep(); CHECK(in.Keyboard().Pressed(Key::D) && in.Keyboard().Released(Key::D) && !in.Keyboard().Down(Key::D));  // step 2: down then up (injection order)
        in.BeginStep(); in.BeginStep(); CHECK(in.PendingScripted() == 0 && !in.Keyboard().Down(Key::D));
        in.Reset(); CHECK(in.Step() == 0 && !in.Keyboard().Down(Key::D));
        InputSystem late; late.InjectAt(0, InputEvent::KeyDown(Key::Q)); late.BeginStep(); late.BeginStep();
        CHECK(late.Keyboard().Down(Key::Q));
        InputSystem past; past.BeginStep(); past.BeginStep(); past.InjectAt(0, InputEvent::KeyDown(Key::Z)); past.BeginStep();
        CHECK(past.Keyboard().Down(Key::Z));  // events scheduled in the past run at the next step
        InputSystem rel; rel.Inject(InputEvent::KeyDown(Key::A)); rel.Inject(InputEvent::MouseDown(MouseButton::Right)); rel.BeginStep();
        rel.Inject(InputEvent::ReleaseAll()); rel.BeginStep(); CHECK(!rel.Keyboard().Down(Key::A) && rel.Keyboard().Released(Key::A) && !rel.Mouse().Down(MouseButton::Right));
    }
    // Same script -> same state sequence
    {
        auto trace = [] {
            InputSystem in; std::vector<int> t;
            in.InjectAt(1, InputEvent::KeyDown(Key::Left)); in.InjectAt(3, InputEvent::KeyDown(Key::Right)); in.InjectAt(5, InputEvent::KeyUp(Key::Left));
            ActionMap m; m.BindAxis("x", Key::Left, Key::Right);
            for (int i = 0; i < 8; ++i) { in.BeginStep(); t.push_back((int)m.Axis(in, "x")); }
            return t;
        };
        CHECK(trace() == trace() && (trace() == std::vector<int>{0, -1, -1, 0, 0, 1, 1, 1}));
    }
    // Action map: bindings, edges, axes, parsing, errors
    {
        ActionMap m;
        CHECK(m.BindKey("jump", Key::Space).ok() && m.BindKey("jump", Key::W).ok() && m.BindMouse("jump", MouseButton::Left).ok());
        CHECK(m.BindAxis("move", Key::A, Key::D).ok());
        CHECK(!m.BindKey("", Key::A).ok() && !m.BindKey("move", Key::A).ok() && !m.BindAxis("jump", Key::A, Key::D).ok() && !m.BindAxis("move", Key::A, Key::D).ok() && !m.BindKey("x", (Key)99).ok() && !m.BindMouse("x", (MouseButton)9).ok());
        CHECK(m.HasAction("jump") && m.HasAxis("move") && !m.HasAction("move") && !m.HasAxis("jump"));
        InputSystem in;
        in.Inject(InputEvent::KeyDown(Key::W)); in.BeginStep();
        CHECK(m.Down(in, "jump") && m.Pressed(in, "jump") && !m.Released(in, "jump") && !m.Down(in, "nothing") && m.Axis(in, "nothing") == 0);
        in.BeginStep(); CHECK(m.Down(in, "jump") && !m.Pressed(in, "jump"));
        in.Inject(InputEvent::KeyUp(Key::W)); in.Inject(InputEvent::MouseDown(MouseButton::Left)); in.BeginStep();
        CHECK(m.Down(in, "jump") && m.Pressed(in, "jump") && m.Released(in, "jump"));  // mouse pressed while key released
        in.Inject(InputEvent::KeyDown(Key::A)); in.Inject(InputEvent::KeyDown(Key::D)); in.BeginStep(); CHECK(m.Axis(in, "move") == 0);
        in.Inject(InputEvent::KeyUp(Key::A)); in.BeginStep(); CHECK(m.Axis(in, "move") == 1);

        auto p = ActionMap::Parse("# keys\naction jump Space W MouseLeft\naxis move_x Left Right  # axis\n");
        CHECK(p.ok() && p.value().HasAction("jump") && p.value().HasAxis("move_x"));
        InputSystem i2; i2.Inject(InputEvent::KeyDown(Key::Right)); i2.BeginStep(); CHECK(p.value().Axis(i2, "move_x") == 1);
        auto e1 = ActionMap::Parse("action jump Banana"); CHECK(!e1.ok() && e1.status().error().line == 1);
        auto e2 = ActionMap::Parse("\n\naxis a Left"); CHECK(!e2.ok() && e2.status().error().line == 3);
        auto e3 = ActionMap::Parse("action jump Space\naxis jump Left Right"); CHECK(!e3.ok() && e3.status().error().line == 2);
        CHECK(!ActionMap::Parse("fly x").ok() && !ActionMap::Parse("action onlyname").ok());
        Key k; MouseButton b; CHECK(ParseKey("Space", k) && k == Key::Space && !ParseKey("space", k) && ParseMouseButton("MouseRight", b) && b == MouseButton::Right);
        bool roundtrip = true; for (int i = 0; i < kKeyCount; ++i) { Key kk; roundtrip = roundtrip && ParseKey(ToString((Key)i), kk) && (int)kk == i; }
        CHECK(roundtrip);
    }
    return tu::Finish("input");
}
