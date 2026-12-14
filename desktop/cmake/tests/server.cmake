# The server-facing suites: stale credentials, the projects dialog's rows and batch bar, the
# co-edit primitives and the list walk.

# Stale sessions (net/serverClient + the Servers row): a refused credential is Expired, is not
# retried in a loop, keeps the saved connection, and the row offers Reconnect.
stencil_headless_test(stencil_serverauth_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp src/support/aqua/AquaCheckDelegate.cpp
    ${STENCIL_CONTROLREVEAL_SOURCES}
    ${STENCIL_FILTERFADE_SOURCES}
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/net/serverAuth.headless.cpp tests/net/serverAuthClassify.headless.cpp
    tests/net/serverAuthKind.headless.cpp tests/net/serverAuthRemint.headless.cpp
    tests/net/serverAuthInvite.headless.cpp tests/net/serverAuthAdmin.headless.cpp
    tests/net/serverAuthSessionOnly.headless.cpp tests/net/serverRevalidate.headless.cpp ${STENCIL_MODALCHROME_SOURCES}
    ${STENCIL_CONNECTDIALOG_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} src/net/connectionStore.cpp
    ${STENCIL_FILESTORE_SOURCES}
    src/io/deferredWrite.cpp
    src/support/pageSizeCombo.cpp src/support/colorSwatch.cpp src/support/sheets/pinnedSize.cpp src/support/icon/iconInline.cpp src/support/cursor/pointerCursor.cpp
    ${STENCIL_THEME_SOURCES}
    src/support/icon/iconSet.cpp ${STENCIL_MODALREVEAL_SOURCES}
    src/support/menu/menuReveal.cpp
    src/support/menu/popupSlide.cpp
    src/support/menu/SearchCombo.cpp src/support/menu/SearchComboPopup.cpp
    resources/app.qrc src/support/sheets/dialogSheets.cpp
  LIBS stencil_core Qt6::Widgets Qt6::Network Qt6::Svg)

# The Projects dialog's multi-select surface: the batch bar, select all, the filter fade and batch
# remove; a mock QTcpServer serves the /projects listing.
stencil_headless_test(stencil_projectsbatch_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/tune/motionTable.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp src/support/aqua/AquaCheckDelegate.cpp
    ${STENCIL_CONTROLREVEAL_SOURCES}
    ${STENCIL_FILTERFADE_SOURCES}
    ${STENCIL_APPTOOLTIP_SOURCES}
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/dialogs/projects/list/ProjectsBatchBar.headless.cpp tests/dialogs/projects/list/ProjectsBatchBarRows.headless.cpp
    tests/dialogs/projects/list/ProjectsBatchBarLeave.headless.cpp
    tests/dialogs/projects/list/ProjectsBatchBarBar.headless.cpp tests/dialogs/projects/list/ProjectsBatchBarRemove.headless.cpp
    tests/dialogs/projects/list/ProjectsBatchBarFilter.headless.cpp ${STENCIL_MODALCHROME_SOURCES}
    ${STENCIL_TIPCONTENT_SOURCES}
    ${STENCIL_PROJECTS_DIALOG_SOURCES}
    src/dialogs/meta/ExpirationDialog.cpp src/dialogs/meta/ExpirationDialogCalendar.cpp
    src/dialogs/meta/DescriptionDialog.cpp src/dialogs/meta/keywords/KeywordsDialog.cpp
    src/dialogs/meta/keywords/KeywordChips.cpp src/dialogs/meta/keywords/KeywordChipsMotion.cpp
    src/dialogs/meta/keywords/chipNeon.cpp src/dialogs/meta/keywords/chipNeonGlow.cpp src/support/retrowave/tokens.cpp src/support/retrowave/glow.cpp
    ${STENCIL_SERVERCLIENT_SOURCES} ${STENCIL_FETCHGUARD_SOURCES}
    ${STENCIL_FILESTORE_SOURCES} src/io/deferredWrite.cpp src/io/deepLink.cpp src/support/pageSizeCombo.cpp src/support/colorSwatch.cpp src/support/sheets/pinnedSize.cpp src/support/icon/iconInline.cpp src/support/cursor/pointerCursor.cpp
    ${STENCIL_THEME_SOURCES}
    src/support/icon/iconSet.cpp ${STENCIL_MODALREVEAL_SOURCES}
    src/support/menu/menuReveal.cpp
    src/support/menu/popupSlide.cpp
    src/support/menu/SearchCombo.cpp src/support/menu/SearchComboPopup.cpp
    src/support/drag/dragOverlays.cpp src/support/drag/dropGlow.cpp src/support/dust/dragDust.cpp
    src/support/logo/logoStageRules.cpp src/support/logo/logoStageConfig.cpp src/support/logo/logoStageCloud.cpp
    src/support/logo/logoStageMotion.cpp
    src/support/vice/inks.cpp src/support/vice/text.cpp
    src/support/drag/markGlow.cpp
    src/support/drag/targetCorner.cpp
    resources/app.qrc src/support/sheets/dialogSheets.cpp
  LIBS stencil_core Qt6::Widgets Qt6::Network Qt6::Svg)

# The projects list's sort modes and order, and the "Recently opened" store with its cap.
stencil_headless_test(stencil_projectsort_headless
  SOURCES tests/dialogs/projects/list/projectSort.headless.cpp
    ${STENCIL_FILESTORE_SOURCES} src/io/deferredWrite.cpp resources/app.qrc
  LIBS stencil_core Qt6::Widgets)

# The same dialog's composition + row-data pin: what it builds, and what refresh() writes per row.
stencil_headless_test(stencil_projectsdialogrows_headless
  SOURCES ${STENCIL_DUSTKIT_SOURCES}
    src/support/tune/motionTable.cpp
    src/support/genie/stripPaint.cpp
    src/support/genie/GenieGhost.cpp src/support/genie/neonPaint.cpp src/support/aqua/AquaCheckDelegate.cpp
    ${STENCIL_CONTROLREVEAL_SOURCES}
    ${STENCIL_FILTERFADE_SOURCES}
    ${STENCIL_APPTOOLTIP_SOURCES}
    ${STENCIL_DISINTEGRATE_SOURCES}
    tests/dialogs/projects/list/ProjectsDialogRows.headless.cpp ${STENCIL_MODALCHROME_SOURCES}
    ${STENCIL_TIPCONTENT_SOURCES}
    ${STENCIL_PROJECTS_DIALOG_SOURCES}
    src/dialogs/meta/ExpirationDialog.cpp src/dialogs/meta/ExpirationDialogCalendar.cpp
    src/dialogs/meta/DescriptionDialog.cpp src/dialogs/meta/keywords/KeywordsDialog.cpp
    src/dialogs/meta/keywords/KeywordChips.cpp src/dialogs/meta/keywords/KeywordChipsMotion.cpp
    src/dialogs/meta/keywords/chipNeon.cpp src/dialogs/meta/keywords/chipNeonGlow.cpp src/support/retrowave/tokens.cpp src/support/retrowave/glow.cpp
    ${STENCIL_SERVERCLIENT_SOURCES} ${STENCIL_FETCHGUARD_SOURCES}
    ${STENCIL_FILESTORE_SOURCES} src/io/deferredWrite.cpp src/io/deepLink.cpp src/support/pageSizeCombo.cpp src/support/colorSwatch.cpp src/support/sheets/pinnedSize.cpp src/support/icon/iconInline.cpp src/support/cursor/pointerCursor.cpp
    ${STENCIL_THEME_SOURCES}
    src/support/icon/iconSet.cpp ${STENCIL_MODALREVEAL_SOURCES}
    src/support/menu/menuReveal.cpp
    src/support/menu/popupSlide.cpp
    src/support/menu/SearchCombo.cpp src/support/menu/SearchComboPopup.cpp
    src/support/drag/dragOverlays.cpp src/support/drag/dropGlow.cpp src/support/dust/dragDust.cpp
    src/support/logo/logoStageRules.cpp src/support/logo/logoStageConfig.cpp src/support/logo/logoStageCloud.cpp
    src/support/logo/logoStageMotion.cpp
    src/support/vice/inks.cpp src/support/vice/text.cpp
    src/support/drag/markGlow.cpp
    src/support/drag/targetCorner.cpp
    resources/app.qrc src/support/sheets/dialogSheets.cpp
  LIBS stencil_core Qt6::Widgets Qt6::Network Qt6::Svg)

# The Projects window's header while a row is held (dialogs/projects/list/ProjectDragMenu): the ⋯,
# its menu's dwell, the flyout, leaving, dropping, and Close armed for the open project.
stencil_headless_test(stencil_projectdragmenu_headless
  SOURCES tests/dialogs/projects/list/ProjectDragMenu.headless.cpp
  LIBS stencil_gui_objs
  ENV STENCIL_NO_ANIM=1)
# …and its ⋯ under Neon: in and out in the header controls' light, with motion on.
stencil_headless_test(stencil_projectdragmenuneon_headless
  SOURCES tests/dialogs/projects/list/ProjectDragMenuNeon.headless.cpp
  LIBS stencil_gui_objs)

# Co-edit smoke over two connections as two editors; with no server reachable (STENCIL_TEST_SERVER,
# default http://localhost:8090) it exits 77, which ctest reports as skipped, never as passed.
stencil_headless_test(stencil_coedit_headless
  SOURCES tests/net/coEdit.headless.cpp tests/net/coEditOpen.headless.cpp tests/net/coEditMerge.headless.cpp
    ${STENCIL_SERVERCLIENT_SOURCES}
    resources/app.qrc   # the SSRF table a literal STENCIL_TEST_SERVER is judged by
  LIBS stencil_core Qt6::Gui Qt6::Network)
set_tests_properties(stencil_coedit_headless PROPERTIES SKIP_RETURN_CODE 77)

# The project list's nextCursor walk and its loop guards, against the in-process MockRest.
stencil_headless_test(stencil_serverlist_headless
  SOURCES tests/net/serverList.headless.cpp ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Gui Qt6::Network)

# POST /projects sends the optional fields a caller hands it (a copy's blank colour and expiry).
stencil_headless_test(stencil_servercreate_headless
  SOURCES tests/net/serverCreate.headless.cpp ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Gui Qt6::Network)

# ServerClient and LiveFeed over the shared server corpus (common/fixtures/server/): every request
# built as the corpus shows it, every answer and feed frame read back whole.
stencil_headless_test(stencil_servercorpus_headless
  SOURCES tests/net/serverCorpus.headless.cpp tests/net/serverCorpusFeed.headless.cpp
    src/net/LiveFeed.cpp ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  DEFS "STENCIL_CORPUS_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/../common/fixtures\""
    "STENCIL_OVERRIDES_JSON=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtureOverrides.json\""
  LIBS stencil_core Qt6::Gui Qt6::Network)
