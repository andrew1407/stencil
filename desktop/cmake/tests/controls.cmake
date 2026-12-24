# The control and icon motion: scroll reveal, the display name, the face and control swaps,
# the double-click reset and the per-icon hover play.

# Scroll-reveal curve (support/scrollReveal.hpp): how dim a row is at a given spot in its scroller.
stencil_headless_test(stencil_scrollreveal_headless
  SOURCES tests/support/motion/scrollReveal.headless.cpp
  LIBS Qt6::Widgets)

# The genie warp (support/genie/genieWarp.hpp): the Sliding mode's window funnel into its icon.
stencil_headless_test(stencil_geniewarp_headless
  SOURCES tests/support/motion/genieWarp.headless.cpp
  LIBS Qt6::Core)

# Neon's frame (support/genie/neonPaint.hpp): beams, the traced frame and the lit picture of a Sliding flight.
stencil_headless_test(stencil_genieneon_headless
  SOURCES tests/support/motion/genieNeon.headless.cpp
    src/support/genie/neonPaint.cpp
  LIBS Qt6::Gui)

# The genie's band painting (support/genie/stripPaint.hpp): merged draws, the transposed sideways paint.
stencil_headless_test(stencil_geniestrippaint_headless
  SOURCES tests/support/motion/genieStripPaint.headless.cpp
    src/support/genie/stripPaint.cpp
  LIBS Qt6::Gui)

# The display-synced frame clock (support/vsync/): steps in lockstep and order, the ticker, Qt's
# animations driven off it, and every step gone once its owner is.
stencil_headless_test(stencil_framepulse_headless
  SOURCES tests/support/vsync/framePulse.headless.cpp
  LIBS Qt6::Widgets)

# Name display-shortening (support/displayName.hpp): the middle-ellipsis of dialogs and notices.
stencil_headless_test(stencil_displayname_headless
  SOURCES tests/support/displayName.headless.cpp
  LIBS Qt6::Core)

# The toggle face swap (support/faceSwap.hpp) behind Draw's Start/Stop and Line/Rect: the curve,
# plus the driver on a live QToolButton.
stencil_headless_test(stencil_faceswap_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/support/theme/faceSwap.headless.cpp ${STENCIL_FACESWAP_SOURCES}
    src/support/icon/iconSet.cpp       # the glyphs it turns
    ${STENCIL_MODALREVEAL_SOURCES}   # motionReduced()
    resources/app.qrc
  LIBS Qt6::Widgets Qt6::Svg)

# Form-control state swaps (support/controlSwap.hpp), driven on live widgets under the real app
# stylesheet, which draws the indicator.
stencil_headless_test(stencil_controlswap_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_CONTROLREVEAL_SOURCES}
    ${STENCIL_CONTROLSWAP_SOURCES}
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/support/control/swap/controlSwap.headless.cpp tests/support/control/swap/controlSwapCheck.headless.cpp
    tests/support/control/swap/controlSwapValue.headless.cpp tests/support/control/swap/controlSwapReduced.headless.cpp
    tests/support/control/swap/menuCheckSwap.headless.cpp tests/support/control/swap/checkNeon.headless.cpp
    tests/support/control/swap/checkHold.headless.cpp
    ${STENCIL_THEME_SOURCES} src/support/icon/iconSet.cpp
    ${STENCIL_FACESWAP_SOURCES} src/support/menu/menuReveal.cpp src/support/menu/popupSlide.cpp
    ${STENCIL_MODALREVEAL_SOURCES}
    resources/app.qrc
  LIBS Qt6::Widgets Qt6::Svg
  INCLUDE_TESTS)

# The row shimmer's band (support/motion/ShimmerOverlay.hpp shimmerSweepSpan).
stencil_headless_test(stencil_shimmersweep_headless
  SOURCES tests/support/motion/shimmerSweep.headless.cpp
  LIBS Qt6::Widgets)

# The hover sweep on every selector kind (support/motion/ShimmerOverlay.hpp), driven by hover-in.
stencil_headless_test(stencil_selectorshimmer_headless
  SOURCES tests/support/motion/selectorShimmer.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# Double-click reset (support/control/dblReset.hpp).
stencil_headless_test(stencil_dblreset_headless
  SOURCES tests/support/control/dblReset.headless.cpp src/support/control/dblReset.cpp
  LIBS Qt6::Widgets)

# Per-icon hover motion (support/icon/iconMotion.hpp): the table against the glyph canon, the semantic
# pins, and the driver on a live button.
stencil_headless_test(stencil_iconmotion_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_ICONMOTION_SOURCES}
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/support/icon/iconMotion.headless.cpp tests/support/icon/iconMotionCanon.headless.cpp
    tests/support/icon/iconMotionGlyphs.headless.cpp tests/support/icon/iconMotionDriver.headless.cpp
    src/support/icon/iconSet.cpp ${STENCIL_MODALREVEAL_SOURCES}
    ${STENCIL_FACESWAP_SOURCES} resources/app.qrc
  LIBS Qt6::Widgets Qt6::Svg
  INCLUDE_TESTS)

# The tab strip's hover (support/control/UnderlineTabBar): the cursor and tip per tab, greyed or live, acted on as
# the pointer crosses a tab and as a tab under it changes.
stencil_headless_test(stencil_underlinetabbar_headless
  SOURCES tests/support/control/underlineTabBar.headless.cpp
  LIBS stencil_gui_objs Qt6::Test)

# Transition's grow of a bar (support/control/reveal/modeGhost.hpp playGrowGhost, browser selectionBarMotion.js barGrow):
# from its bottom edge, centred, landing once; on the minimal platform, where Transition plays.
stencil_headless_test(stencil_growghost_headless
  SOURCES tests/support/control/growGhost.headless.cpp
  LIBS stencil_gui_objs Qt6::Test)
