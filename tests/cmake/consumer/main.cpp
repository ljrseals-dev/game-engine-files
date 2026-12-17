#include <ue/ue.hpp>

int main() {
  // Compile-time package-consumer smoke test. The installed include path and
  // exported UnrealisticEngine::ue target must be sufficient for this build.
  ue::World world;
  (void)world;
  return 0;
}
