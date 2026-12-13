#include "doctest.h"
#include "ProjectsStore.hpp"

#include <cmath>
#include <limits>

using namespace stencil::core;

// The stored-stamp read every adapter goes through. Mirrors browser/tests/core/project/store/projectsStore-expiry.test.js.

namespace {
  ProjectMeta stamped(double raw) {
    ProjectMeta m;
    m.id = "p";
    m.expiresAt = ProjectsStore::expiryStamp(raw);
    return m;
  }
}  // namespace

TEST_CASE("a negative, tiny or non-finite expiresAt is expired; a later one is clamped to MAX_STAMP") {
  ProjectsStore s;
  const double inf = std::numeric_limits<double>::infinity();
  for (double bad : {-1.0, -1e15, 0.5, std::numeric_limits<double>::denorm_min(), std::nan(""), inf, -inf}) {
    CAPTURE(bad);
    CHECK(ProjectsStore::expiryStamp(bad) == -1);
    CHECK(s.isExpired(stamped(bad), 0));
    CHECK_FALSE(s.isExpiringSoon(stamped(bad), 0));
  }
  CHECK(ProjectsStore::expiryStamp(0) == 0);
  CHECK_FALSE(s.isExpired(stamped(0), ProjectsStore::MAX_STAMP));
  CHECK(ProjectsStore::expiryStamp(1) == 1);
  CHECK(ProjectsStore::expiryStamp(1e300) == ProjectsStore::MAX_STAMP);
  CHECK(ProjectsStore::expiryStamp(1234.9) == 1234);
  CHECK_FALSE(s.isExpired(stamped(1e300), 1700000000000LL));
}

TEST_CASE("an expired stamp is swept whatever the clock reads, even one before 1970") {
  ProjectsStore s;
  ProjectMeta keep = stamped(0);
  keep.id = "k";
  s.load({stamped(-3), keep});
  CHECK(s.isExpired(stamped(-3), -5));
  CHECK(s.sweepExpired(-5) == std::vector<std::string>{"p"});
  CHECK(s.list().size() == 1);
}
