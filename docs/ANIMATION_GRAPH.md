# Animation graph curve foundation

`include/animation/graph.hpp` provides a C++17 scalar curve model for graph-editor operations.

- Constant, linear, and cubic-Bezier interpolation.
- Incoming and outgoing tangent handles stored as offsets from each key.
- Finite-value, key-order, tangent-direction, and Bezier-handle validation.
- Cubic-Bezier sampling by bounded bisection on the time component.
- Automatic tangent generation.
- Transactional key/interpolation edits and curve time/value scaling and translation.

The browser workbench now includes a scalar value-curve panel. Selecting a timeline key exposes its interpolation mode; dragging a graph key edits component 0 on the same in-memory clip used by timeline playback and JSON export. The browser graph currently exposes the interchange contract's constant/linear/smooth modes; cubic-Bezier tangent editing remains native-only until the interchange schema is versioned to serialize handles. The existing interchange schema currently stores only step/linear/smooth interpolation and does not serialize Bezier tangent handles. A versioned schema extension and browser graph UI are still required before curves can round-trip through the complete workbench.

## Validation

Target: `ue_test_animation_graph`

```sh
cmake -S . -B build -DUE_WERROR=ON
cmake --build build --target ue_test_animation_graph --parallel 2
ctest --test-dir build -R ue_test_animation_graph --output-on-failure
```

Execution status for this change: NOT RUN in the repository connector environment.
