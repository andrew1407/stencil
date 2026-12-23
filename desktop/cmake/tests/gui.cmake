# The suites over the whole GUI: its one object library, the MainWindow areas read off disk,
# the docs capture, the menu and flyout suites, and the UI pins.

# The whole GUI, compiled ONCE for every target below. OBJECT (not STATIC) so app.qrc's resource
# initialiser links in; only the app bakes STENCIL_STATE_DIR, which a test must never pick up.
add_library(stencil_gui_objs OBJECT ${STENCIL_GUI_SOURCES})
target_include_directories(stencil_gui_objs PUBLIC ${STENCIL_GUI_DIRS})
target_link_libraries(stencil_gui_objs PUBLIC stencil_core Qt6::Widgets Qt6::Network
  Qt6::Multimedia Qt6::Svg ${STENCIL_SHARE_LIBS})

# One QtTest binary per area (the folder under tests/app/, else tests/): each file's ::MainWindowGuiTest, the name src/
# befriends, is renamed per file to link beside the rest; ctest runs each class alone, without the flights that resize it.
file(GLOB_RECURSE _mw_gui CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/tests/MainWindow.*.gui.cpp)
set(_mw_areas)
foreach(_src IN LISTS _mw_gui)
  file(RELATIVE_PATH _rel ${CMAKE_CURRENT_SOURCE_DIR}/tests ${_src})
  string(REGEX REPLACE "^app/" "" _rel ${_rel})
  set(_area app)
  if(_rel MATCHES "^([^/]+)/")
    set(_area ${CMAKE_MATCH_1})
  endif()
  get_filename_component(_name ${_src} NAME)
  string(REGEX REPLACE "^MainWindow\\.(.+)\\.gui\\.cpp$" "\\1" _x ${_name})
  string(SUBSTRING ${_x} 0 1 _head)
  string(SUBSTRING ${_x} 1 -1 _tail)
  string(TOUPPER ${_head} _head)
  set(_class ${_head}${_tail}GuiTest)
  set_source_files_properties(${_src} PROPERTIES COMPILE_DEFINITIONS "MainWindowGuiTest=${_class}")
  list(APPEND _mw_areas ${_area})
  list(APPEND _mw_${_area} ${_src})
  string(TOLOWER ${_x} _x_lc)
  add_test(NAME stencil_mainwindow_${_area}.${_x_lc}_gui COMMAND stencil_mainwindow_${_area}_gui ${_class})
  set_tests_properties(stencil_mainwindow_${_area}.${_x_lc}_gui PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;STENCIL_NO_ANIM=1" TIMEOUT ${STENCIL_TEST_TIMEOUT})
endforeach()
list(REMOVE_DUPLICATES _mw_areas)
foreach(_area IN LISTS _mw_areas)
  add_executable(stencil_mainwindow_${_area}_gui tests/MainWindowSuite.gui.cpp tests/testIsolation.cpp ${_mw_${_area}})
  target_include_directories(stencil_mainwindow_${_area}_gui PRIVATE ${STENCIL_GUI_DIRS})
  target_link_libraries(stencil_mainwindow_${_area}_gui PRIVATE stencil_gui_objs Qt6::Test)
endforeach()

stencil_headless_test(stencil_cropfit_headless
  SOURCES tests/dialogs/crop/cropPreviewFitBox.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets)

# The Crop Image window on small offscreen screens: it opens inside them, footer whole, and every
# resize re-fits the picture while the crop rect stays put.
stencil_headless_test(stencil_cropdialogfit_headless
  SOURCES tests/dialogs/crop/cropDialogFit.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets)

# The canvas readout on a second, shorter offscreen screen: it keeps to the screen under the pointer.
stencil_headless_test(stencil_tooltipscreen_headless
  SOURCES tests/canvas/tooltip/tooltipScreen.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets)

# The provider transport against a local socket: a cut reply is no answer, an oversized one is aborted.
stencil_headless_test(stencil_qtllmtransport_headless
  SOURCES tests/llm/client/qtLlmTransport.headless.cpp
  LIBS stencil_gui_objs Qt6::Network)

# The use-case screenshot capture behind usecases/docs/desktop/img: an opt-in binary ctest never
# runs, driven by usecases/capture-runner/desktop.mjs.
if(STENCIL_DOCS_CAPTURE)
  set(_docs ${CMAKE_CURRENT_SOURCE_DIR}/../usecases/capture-runner/desktop)
  add_executable(stencil_docs_capture ${_docs}/captureUseCases.cpp ${_docs}/captureStates.cpp
    ${_docs}/captureAssistant.cpp ${_docs}/captureDialogs.cpp ${_docs}/captureVideo.cpp
    ${_docs}/captureCopyScript.cpp ${_docs}/captureDrops.cpp ${_docs}/captureGestures.cpp
    ${_docs}/captureEditing.cpp ${_docs}/captureToolbar.cpp ${_docs}/skins/comparison.cpp ${_docs}/pairing/shots.cpp
    ${_docs}/pairing/guest.cpp ${_docs}/pairing/windows.cpp ${_docs}/pairing/connect.cpp
    ${_docs}/fullscreen/edges.cpp ${_docs}/drag/values.cpp ${_docs}/topMenu/clips.cpp
    ${_docs}/turn/line.cpp)
  target_include_directories(stencil_docs_capture PRIVATE ${STENCIL_GUI_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests ${_docs})
  target_compile_definitions(stencil_docs_capture PRIVATE
    "STENCIL_UI_PINS_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/pins\"")
  target_link_libraries(stencil_docs_capture PRIVATE stencil_gui_objs Qt6::Test)
endif()


# Hovering a context-menu row: the icon play and the keycap shake start once on arrival and stop
# on leaving, though QMenu::hovered re-fires; drives a real QMenu.
stencil_headless_test(stencil_menuhover_headless
  SOURCES tests/support/menu/menuHover.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# The app-wide pointer cursor (support/cursor/pointerCursor.cpp installPointerCursor) over real controls and a menu.
stencil_headless_test(stencil_pointercursor_headless
  SOURCES tests/support/cursor/pointerCursor.headless.cpp
  LIBS stencil_gui_objs Qt6::Test)

# The 'slide' entrance of a selector's list (support/menu/popupSlide.hpp): the first frame's maths, and
# Transition's shrink-away ghost.
stencil_headless_test(stencil_popupslide_headless
  SOURCES tests/support/menu/popupSlide.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# A row's own cloud and slide (support/dust/rowDust.hpp): an effect set on an arriving row while its
# gather waits is left alone.
stencil_headless_test(stencil_rowdust_headless
  SOURCES tests/support/dust/rowDust.headless.cpp
  LIBS stencil_gui_objs Qt6::Test)

# A menu's trigger rules (support/menu/menuReveal.hpp): the ⋯'s own press only closes it; a flyout leaves its ▸.
stencil_headless_test(stencil_menutrigger_headless
  SOURCES tests/support/menu/menuTrigger.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# A two-meaning menu row (support/share/menuDoubleClick.hpp): a click after the interval, a double inside it.
stencil_headless_test(stencil_menudoubleclick_headless
  SOURCES tests/support/share/menuDoubleClick.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# Dragging a toolbar control (support/drag/iconDrag): slop, drop, cancel and Escape on a live button.
stencil_headless_test(stencil_icondrag_headless
  SOURCES tests/support/drag/iconDrag.headless.cpp tests/support/drag/iconDragSources.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# The drag's end and the ghost's shining rim (support/drag/iconDrag, dragOverlays).
stencil_headless_test(stencil_icondragend_headless
  SOURCES tests/support/drag/iconDragEnd.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# The drag's look per motion mode (support/drag dragOverlays, dropGlow; dust/dragDust): ring, dust or neon, still
# without motion, and nothing left on the frame clock after a drop, Escape or a deleted source.
stencil_headless_test(stencil_draglook_headless
  SOURCES tests/support/drag/dragLook.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)
# The shards a particle-mode drag throws (dust/dragDust over logo/logoStageCloud): out of the outline, triangles,
# capped, a plume behind a moving ghost; and every kind of lit target wearing its mode's look.
stencil_headless_test(stencil_dragshards_headless
  SOURCES tests/support/drag/dragShards.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# Dragging a colour swatch onto another (support/drag/colorDrag): chips and a table's swatch cells.
stencil_headless_test(stencil_colordrag_headless
  SOURCES tests/support/drag/colorDrag.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# Press, drag, release on a selector (support/menu/SearchCombo dragPick) and Qt's own combo list.
stencil_headless_test(stencil_combodragpick_headless
  SOURCES tests/support/menu/comboDragPick.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS
  ENV STENCIL_NO_ANIM=1)

# What dragging a toolbar icon does (app/drag/toolbarDrags), on plain buttons over stand-in hooks.
stencil_headless_test(stencil_toolbardrags_headless
  SOURCES tests/app/drag/toolbarDrags.headless.cpp
  LIBS stencil_gui_objs Qt6::Test)

# The − / + press and hold (app/drag/zoomPress) on plain buttons over a stand-in view and clock.
stencil_headless_test(stencil_zoompress_headless
  SOURCES tests/app/drag/zoomPress.headless.cpp
  LIBS stencil_gui_objs Qt6::Test)

# The zoom keys (app/drag/zoomKeys) press and hold as the buttons do, on a plain window over a stepped clock.
stencil_headless_test(stencil_zoomkeys_headless
  SOURCES tests/app/drag/zoomKeys.headless.cpp
  LIBS stencil_gui_objs Qt6::Test)

# Which dock zone a dragged chat arms (app/meta/dockZoneRule.hpp) over common/fixtures/chat/dockZones.json.
stencil_headless_test(stencil_dockzonerule_headless
  SOURCES tests/app/drag/dockZoneRule.headless.cpp
  DEFS "STENCIL_CORPUS_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/../common/fixtures\""
  LIBS stencil_gui_objs Qt6::Test)

# No tip or tip dust through a control drag (support/drag/iconDrag over support/tip/AppTooltip).
stencil_headless_test(stencil_icondragtips_headless
  SOURCES tests/support/drag/iconDragTips.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# Alt+hover selector peeks (support/tip/altPeek, support/menu/comboAltPeek) over live combos.
stencil_headless_test(stencil_altpeek_headless
  SOURCES tests/support/menu/comboAltPeek.headless.cpp tests/support/tip/altPeek.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# The assistant flyout's boxes (llm/ChatMenuPanel) against the browser sheet they port: the chat
# panel at MENU scale, while the dock keeps its own, larger, chip.
stencil_headless_test(stencil_chatmenupanel_headless
  SOURCES tests/llm/panel/chatMenuPanel.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# Appearance pins: the app stylesheet hashed per theme x accent, plus the rendered states against
# tests/pins. Registered TWICE: QT_SCALE_FACTOR (dpr 2) is read once per process.
stencil_headless_test(stencil_uipins_headless
  SOURCES tests/uiPins.headless.cpp tests/uiPins.states.cpp tests/uiPins.pair.cpp
  DEFS "STENCIL_UI_PINS_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/pins\""
  LIBS stencil_gui_objs Qt6::Test
  ENV STENCIL_NO_ANIM=1)
add_test(NAME stencil_uipins_hidpi_headless COMMAND stencil_uipins_headless)
set_tests_properties(stencil_uipins_hidpi_headless PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;STENCIL_NO_ANIM=1;QT_SCALE_FACTOR=2")

# A long list or line in the selection panel: row widgets only for the rows shown, made as more scroll in.
stencil_headless_test(stencil_lineslazy_headless
  SOURCES tests/app/selection/linesLazyRows.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets)

# A selector's list scrolled under a still pointer: the row landing under it takes the hover and its slide.
stencil_headless_test(stencil_comboscrollhover_headless
  SOURCES tests/support/menu/comboScrollHover.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS
  ENV STENCIL_NO_ANIM=1)

# The aqua combo list's ✓ (support/aqua/AquaCheckDelegate.hpp): the current row's margin mark, the motion
# glyphs kept inside it, none on a swatch list, and no Qt indicator on a plain combo.
stencil_headless_test(stencil_aquacombocheck_headless
  SOURCES tests/support/aqua/AquaCheckDelegate.headless.cpp
  LIBS stencil_gui_objs Qt6::Test
  INCLUDE_TESTS)

# The retrowave skin against the browser's (support/retrowave/): the neon trio per accent and face, the picture's
# geometry and word, the icon tube and the overlay; and its light: the faces, the cached 9-slice and the lamps.
stencil_headless_test(stencil_retrowave_headless
  SOURCES tests/support/retrowave/retrowave.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)
stencil_headless_test(stencil_retrowavelight_headless
  SOURCES tests/support/retrowave/retrowaveLight.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)

# The vice skin against the browser's (support/vice/): the pink per accent, the table, word and map, the weapon-card
# art part for part, every glyph worn under the look and none blank, the overlay and its logoStage row.
stencil_headless_test(stencil_vice_headless
  SOURCES tests/support/vice/vice.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)
# Its ink: the camo's turbulence against the reference noise, the hard text shadows and their paint, the glyph's
# chosen, dead and bulb sheens, display-time lower case, the sheer popups and the tipped mark.
stencil_headless_test(stencil_viceink_headless
  SOURCES tests/support/vice/viceInk.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)

# Every skin's glyphs through their hover motion: each keeps its ink, turned in its own frame.
stencil_headless_test(stencil_skinned_motion_headless
  SOURCES tests/support/icon/skinnedMotion.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)
# The destiny skin against the browser's (support/destiny/): the table, burst, triangle and swirl value for value, every
# emblem's paths, the smoke tile, the mark, the glyphs worn under the look, the overlay and its logoStage row.
stencil_headless_test(stencil_destiny_headless
  SOURCES tests/support/destiny/destiny.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)
# The creed skin against the browser's (support/creed/): the sheet, sea, haze, bokeh, wave and the page's sea of light
# value for value, the crest, the sky's drift and cache, the glyph states, the overlay and its logoStage row, and the
# sea standing aside for other motion.
stencil_headless_test(stencil_creed_headless
  SOURCES tests/support/creed/creed.headless.cpp tests/support/creed/creedBeat.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)
# The playstencil skin against the browser's (support/playstencil/): the ribbons, sparkles and word value for value, the
# tile mark, the pale pick, the tokens, the sky's wave cache, the glyphs worn under the look, the overlay and its row.
stencil_headless_test(stencil_playstencil_headless
  SOURCES tests/support/playstencil/playstencil.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)
# The feelstencil skin against the browser's (support/feelstencil/): the tiles, word and orb value for value, the tile's
# ink, the tokens, the studio's breathing light, the lifted tile, the pictograms, the overlay and its logoStage row.
stencil_headless_test(stencil_feelstencil_headless
  SOURCES tests/support/feelstencil/feelstencil.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)
# The painted CSS of the two skins (support/cssShadow/, feelstencil/, playstencil/words): an exact box-shadow and a
# blurred text-shadow, the floor's ease-in-out, lower case, the tile's glyph ink, the lifted chosen key, the keyboard's
# outline and the studio's frame rate.
stencil_headless_test(stencil_feelstencilpaint_headless
  SOURCES tests/support/feelstencil/feelstencilPaint.headless.cpp tests/support/feelstencil/feelstencilTiles.cpp
          tests/support/feelstencil/skinFocus.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)

# A picture's Sliding arrival (support/genie/canvasSlide): one pour at a time, an effect the canvas wears kept.
stencil_headless_test(stencil_canvasslide_headless
  SOURCES tests/support/genie/canvasSlide.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets
  INCLUDE_TESTS)

# The late system-scheme answer's listeners: run on a notify, dropped with their window.
stencil_headless_test(stencil_systemscheme_headless
  SOURCES tests/support/theme/systemScheme.headless.cpp
  LIBS stencil_gui_objs Qt6::Widgets)
