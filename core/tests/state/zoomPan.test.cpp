#include "zoomPan.hpp"
#include "doctest.h"

using namespace stencil::core;

TEST_CASE("clampScale matches zoom/pan.js limits [0.05, 32]") {
  CHECK(clampScale(0.0) == doctest::Approx(0.05));
  CHECK(clampScale(100.0) == doctest::Approx(32.0));
  CHECK(clampScale(10.0) == doctest::Approx(10.0));   // below the new ceiling: passes through
  CHECK(clampScale(1.0) == doctest::Approx(1.0));
}

TEST_CASE("zoomStepAt is the step up to 100% and proportional above it") {
  CHECK(zoomStepAt(0.5, 0.25) == doctest::Approx(0.25));
  CHECK(zoomStepAt(1.0, 0.25) == doctest::Approx(0.25));
  CHECK(zoomStepAt(9.4, 0.25) == doctest::Approx(2.35));    // ×1.25 at 940%, as at 100%
  CHECK(zoomStepAt(4.0, -ZOOM_HOLD_STEP) == doctest::Approx(-0.2));
  CHECK(zoomStepAt(2.0, 1.0) == doctest::Approx(2.0));
}

TEST_CASE("a − / + click is a modest factor, which a held press passes within its first second") {
  CHECK(ZOOM_CLICK_FACTOR > 1.0);
  CHECK(ZOOM_CLICK_FACTOR < 1.25);   // below the old ×1.25 press step (user report)
  CHECK(ZOOM_HOLD_RATE > ZOOM_CLICK_FACTOR);
  CHECK(ZOOM_CLICK_FACTOR_BIG > ZOOM_CLICK_FACTOR);
  CHECK(ZOOM_HOLD_RATE_BIG > ZOOM_CLICK_FACTOR_BIG);   // a big hold also passes its tap within a second
}

TEST_CASE("anchoredZoom keeps the focal pixel under the cursor fixed") {
  // Cursor at viewport (100, 50), scrolled to (200, 100), zoom 1 -> 2.
  // The image pixel under the cursor is contentX/oldScale = (100+200)/1 = 300.
  const auto z = anchoredZoom(200, 100, 100, 50, 1.0, 2.0);
  CHECK(z.scale == doctest::Approx(2.0));
  // After zoom the same pixel must still sit under the cursor:
  //   (scrollLeft' + cursorX) / newScale == imgX
  const double imgXBefore = (100 + 200) / 1.0;
  const double imgXAfter = (z.scrollLeft + 100) / z.scale;
  CHECK(imgXAfter == doctest::Approx(imgXBefore));
  const double imgYBefore = (50 + 100) / 1.0;
  const double imgYAfter = (z.scrollTop + 50) / z.scale;
  CHECK(imgYAfter == doctest::Approx(imgYBefore));
}

TEST_CASE("rectZoom fills + centers the swept rect (capped at 32x)") {
  // Rect 100x100 at (50,50); viewport 400x400 -> scale min(4,4,32)=4.
  const auto r = rectZoom(50, 50, 100, 100, 400, 400);
  CHECK(r.scale == doctest::Approx(4.0));
  // scrollLeft = max(0, 50*4 - (400 - 100*4)/2) = max(0, 200 - 0) = 200.
  CHECK(r.scrollLeft == doctest::Approx(200.0));
  CHECK(r.scrollTop == doctest::Approx(200.0));

  // Tiny rect (would be 40x) is capped at the 32x ceiling.
  const auto capped = rectZoom(0, 0, 10, 10, 400, 400);
  CHECK(capped.scale == doctest::Approx(32.0));
}
