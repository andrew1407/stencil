# The canvas suites: crop, paint, strokes, pointer tunings, history and turns, with the small
# header-only checks of the tooltip, theme and window eases registered among them.

# The crop integration (CanvasWidget + cropGeometry); kept out of the Qt-free stencil_tests.
stencil_headless_test(stencil_crop_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/dialogs/crop/cropCanvas.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# Modal-popover placement (support/popover.hpp): the clamp behind the anchored compact dialogs.
stencil_headless_test(stencil_popover_headless
  SOURCES tests/support/tip/popover.headless.cpp
  LIBS Qt6::Core)

# The theme wipe's easing (support/ThemeSwapOverlay.hpp), held to the AREA it sweeps as the
# browser's motion.test.js holds its half.
stencil_headless_test(stencil_themeswapease_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_THEMESWAP_SOURCES}
    tests/support/theme/themeSwapEase.headless.cpp tests/support/theme/themeSwapEaseDust.headless.cpp
  LIBS Qt6::Widgets)

# The shared window-height ease (support/easeWindowHeight.hpp) the Assistant settings form rides.
stencil_headless_test(stencil_easewindowheight_headless
  SOURCES tests/support/easeWindowHeight.headless.cpp src/support/modal/hoverResync.cpp
  LIBS Qt6::Widgets)

# Rich control tooltips (support/tipContent.cpp), carrying the browser tip/content.js cases.
stencil_headless_test(stencil_tipcontent_headless
  SOURCES tests/support/tip/tipContent.headless.cpp tests/support/tip/tipContentParse.headless.cpp
    tests/support/tip/tipContentRender.headless.cpp tests/support/tip/tipContentCompose.headless.cpp
    ${STENCIL_TIPCONTENT_SOURCES} ${STENCIL_THEME_SOURCES} src/support/vice/text.cpp
    resources/app.qrc
  LIBS Qt6::Widgets)

# CSS colours with alpha (support/cssColor.hpp): resolved through core::parseColor, so the screen
# and the export path read a colour the same way.
stencil_headless_test(stencil_csscolor_headless
  SOURCES tests/support/theme/cssColor.headless.cpp
  LIBS stencil_core Qt6::Gui)

# The quarter-turn and crop over core's imageOps (model/imageTurn) against Qt's rotate-then-copy.
stencil_headless_test(stencil_imageturn_headless
  SOURCES tests/model/imageTurn.headless.cpp src/model/imageTurn.cpp
  LIBS stencil_core Qt6::Gui)

# A partial canvas repaint (exposed-rect culling, premultiplied blits) against a full one.
stencil_headless_test(stencil_partialpaint_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/paint/partialPaint.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The logo drag's clean view (CanvasScene::setCleanPreview): the live paint alone, never a render.
stencil_headless_test(stencil_cleanpreview_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/paint/cleanPreview.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The idle card after an arrival that was owed and never played: at rest, never left out of sight.
stencil_headless_test(stencil_idlecardarrival_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/idleCardArrival.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# A large picture's filter rebuilt on the pool (canvas/paint/CanvasFilter.cpp); a small one inline.
stencil_headless_test(stencil_asyncfilter_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/paint/asyncFilter.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The dash table in px at every line width (canvas/draw/strokeDash.hpp over constants.json).
stencil_headless_test(stencil_strokedash_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/draw/strokeDash.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The hit radii, hold-to-draw and wheel-commit tunings (canvas/input/pointerTuning.hpp over constants.json).
stencil_headless_test(stencil_pointertuning_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/input/pointerTuning.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# Every pointer gesture's move and release, through the canvas/input/gestureRoutes table.
stencil_headless_test(stencil_gestureroutes_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/input/gestureRoutes.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The focus and hover rings, the selection glows and the compare divider (canvas/scene/markMetrics.hpp
# over constants.json).
stencil_headless_test(stencil_markmetrics_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/scene/markMetrics.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# A scene's render copy on a pool thread, the co-edit result's render (CanvasScene::renderCopy).
stencil_headless_test(stencil_scenerendercopy_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/scene/sceneRenderCopy.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The theme wipe's clocks and geometry (support/dust/ThemeSwapOverlay over motion.json's SWAP_* keys).
stencil_headless_test(stencil_themeswapclocks_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_THEMESWAP_SOURCES}
    tests/support/theme/themeSwapClocks.headless.cpp resources/app.qrc
  LIBS Qt6::Widgets)

# The coordinate panel's fold clocks (app/chrome/PanelSlide.hpp over motion.json's PANEL_* keys).
stencil_headless_test(stencil_panelfoldclocks_headless
  SOURCES tests/app/chrome/panelFoldClocks.headless.cpp resources/app.qrc
  LIBS Qt6::Core)

# The image rotate's quarter turn (canvas/overlay/quarterTurn.hpp over motion.json's ROTATE_MS).
stencil_headless_test(stencil_quarterturn_headless
  SOURCES tests/canvas/quarterTurn.headless.cpp resources/app.qrc
  LIBS Qt6::Core)

# Neon's incognito beam (canvas/overlay/incognitoBeam.hpp over motion.json's BEAM_* keys).
stencil_headless_test(stencil_incognitobeam_headless
  SOURCES tests/canvas/incognitoBeam.headless.cpp resources/app.qrc
  LIBS Qt6::Core)

# The chat dock's slide clocks (app/chrome/chatSlideClocks.hpp over motion.json's CHAT_SURFACE_* keys).
stencil_headless_test(stencil_chatslideclocks_headless
  SOURCES tests/app/chrome/chatSlideClocks.headless.cpp resources/app.qrc
    src/support/tune/motionTable.cpp
  LIBS Qt6::Core)

# Closing a shape and backing out of one (core lineChain), plus the Alt+Ctrl pull-out gesture.
stencil_headless_test(stencil_chainedit_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/draw/chainEdit.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# Breaking the drawing chain: ⌘/Ctrl+click and a double-click open an unconnected stroke.
stencil_headless_test(stencil_chainbreak_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/draw/chainBreak.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The canvas's undo steps as editor mementos (core EditorHistory); a load's crop starts the stack,
# and a committed filter pick is one step.
stencil_headless_test(stencil_canvashistory_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/canvasHistory.headless.cpp tests/canvas/canvasHistoryFilter.headless.cpp
    tests/canvas/canvasHistoryFit.headless.cpp
    ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# Model seam: the co-edit / .stencil line union over core lineMerge, and a join cut at the caps.
stencil_headless_test(stencil_lineunion_headless
  SOURCES tests/model/lineUnion.headless.cpp src/model/lineUnion.cpp
  LIBS stencil_core Qt6::Core)

# Model seam: the pointer's hit tests over what the scene draws (model/markHits.hpp over core hitTest).
stencil_headless_test(stencil_markhits_headless
  SOURCES tests/model/markHits.headless.cpp
  LIBS stencil_core Qt6::Core)

# Hidden points and lines out of reach of every pointer path, on a live offscreen canvas.
stencil_headless_test(stencil_hiddenmarks_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/input/hiddenMarks.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# Ctrl+Alt+wheel turns the selection about the cursor and stops at the image edge.
stencil_headless_test(stencil_turnaboutcursor_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/input/turnAboutCursor.headless.cpp ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# Stroke growth (canvas/draw/strokeGrowth.hpp): where a just-added vertex is at a given instant.
stencil_headless_test(stencil_strokegrowth_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/SurfaceCover.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/canvas/draw/strokeGrowth.headless.cpp tests/canvas/draw/strokeGrowthCanvas.headless.cpp
    tests/canvas/draw/strokeLooks.headless.cpp
    ${STENCIL_CANVAS_SOURCES} ${STENCIL_IDLECARD_SOURCES}
    ${STENCIL_THEME_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The image tilt (scene/sceneTurns.cpp): the turned picture, the edge stop, its undo step and wheel run, the wire form.
stencil_headless_test(stencil_imagetilt_headless
  SOURCES tests/canvas/imageTilt.headless.cpp
  LIBS stencil_gui_objs)
