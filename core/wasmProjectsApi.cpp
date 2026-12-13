// WebAssembly ABI for the pure project rules of core/state/ProjectsStore.cpp (the
// registry itself is not a twin of the browser's localStorage store). Epoch ms cross
// as doubles — exact past 2^53, no BigInt. Pinned by browser/tests/wasm-parity-projects.

#include "ProjectsStore.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

using namespace stencil::core;

namespace {

  // The stored stamp the record's number reads as (ProjectsStore::expiryStamp), as every adapter reads it.
  ProjectMeta withExpiry(double expiresAt) {
    ProjectMeta m;
    m.expiresAt = ProjectsStore::expiryStamp(expiresAt);
    return m;
  }

  // A clock reading as whole ms: a double past the range (or NaN) has no long long, so it is clamped.
  long long clockMs(double ms) {
    if (std::isnan(ms)) return 0;
    const double cap = static_cast<double>(ProjectsStore::MAX_STAMP);
    return static_cast<long long>(std::clamp(ms, -cap, cap));
  }

  const ProjectsStore& rules() {
    static const ProjectsStore store;
    return store;
  }

}

extern "C" {

  double stencil_projects_periodMs(const char* period) {
    return static_cast<double>(ProjectsStore::periodMs(period ? period : ""));
  }

  double stencil_projects_addPeriod(double from, const char* period) {
    return static_cast<double>(
        ProjectsStore::addPeriod(clockMs(from), period ? period : ""));
  }

  // hasActiveId is 0 for the JS null active id.
  int stencil_projects_shouldPersist(int hasActiveId, int temporary) {
    std::optional<std::string> activeId;
    if (hasActiveId != 0) activeId = std::string();
    return ProjectsStore::shouldPersist(activeId, temporary != 0) ? 1 : 0;
  }

  int stencil_projects_isExpired(double expiresAt, double now) {
    return rules().isExpired(withExpiry(expiresAt), clockMs(now)) ? 1 : 0;
  }

  int stencil_projects_isExpiringSoon(double expiresAt, double now) {
    return rules().isExpiringSoon(withExpiry(expiresAt), clockMs(now)) ? 1 : 0;
  }

}
