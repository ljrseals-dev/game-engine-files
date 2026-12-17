# Animation graph curve foundation

`include/animation/graph.hpp` provides a C++17 scalar curve model for graph-editor operations.

- Constant, linear, and cubic-Bezier interpolation.
- Incoming and outgoing tangent handles stored as offsets from each key.
- Finite-value, key-order, tangent-direction, and Bezier-handle validation.
- Cubic-Bezier sampling by bounded bisection on the time component.
- Automatic tangent generation.
- Transactional key/interpolation edits and curve time/value scaling and translation.

This is a native curve-data foundation, not a claim that the browser graph editor or timeline is fully integrated. The existing interchange schema currently stores only step/linear/smooth interpolation and does not serialize Bezier tangent handles. A versioned schema extension and browser graph UI are still required before curves can round-trip through the complete workbench.

## Validation

Target: `ue_test_animation_graph`

```sh
cmake -S . -B build -DUE_WERROR=ON
cmake --build build --target ue_test_animation_graph --parallel 2
ctest --test-dir build -R ue_test_animation_graph --output-on-failure
```

Execution status for this change: NOT RUN in the repository connector environment.
