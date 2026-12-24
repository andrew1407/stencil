# The shared widget and motion support: the theme, the notices, the modal shell, the dust and
# the controls' motion, the webcore skin, the icons, and the app's resources.

# The theme (support/theme.hpp) is three TUs: the accent resolution, the palette and the
# stylesheet build; with them the cache the sheets' drawn pictures are written to, and the pass that
# makes the applied sheet's translucent borders whole (support/sheets/solidBorders.hpp).
set(STENCIL_THEME_SOURCES
  src/support/theme/theme.cpp
  src/support/theme/themePalette.cpp
  src/support/theme/themeStylesheet.cpp
  src/support/sheets/artCache.cpp
  src/support/sheets/solidBorders.cpp)

# Notices (support/notify/Notifications.hpp): the router, the toast sink and the OS sink.
set(STENCIL_NOTIFY_SOURCES
  src/support/notify/Notifications.cpp
  src/support/notify/ToastStack.cpp
  src/support/notify/ToastStackReflow.cpp
  src/support/notify/SystemNotifier.cpp
  src/support/sheets/solidBorders.cpp)   # the toast's own sheet goes through solidSheet
# macOS banners go through UserNotifications, which is OS-provided, not a new dependency.
set(STENCIL_NOTIFY_LIBS)
if(APPLE)
  list(APPEND STENCIL_NOTIFY_SOURCES src/support/notify/macBannerMac.mm)
  set_source_files_properties(src/support/notify/macBannerMac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  find_library(STENCIL_USERNOTIFICATIONS_LIBRARY UserNotifications REQUIRED)
  find_library(STENCIL_FOUNDATION_LIBRARY Foundation REQUIRED)
  list(APPEND STENCIL_NOTIFY_LIBS ${STENCIL_USERNOTIFICATIONS_LIBRARY} ${STENCIL_FOUNDATION_LIBRARY})
endif()

# The shared modal shell (support/modalChrome.hpp) is five TUs: the parts, the install
# and confirm path, the prompt/choose dialogs, the footer and the about row.
set(STENCIL_MODALCHROME_SOURCES
  src/support/modal/cta/ctaGlyph.cpp
  src/support/modal/modalChrome.cpp
  src/support/modal/modalChromeInstall.cpp
  src/support/modal/modalChromePrompt.cpp
  src/support/modal/modalChromeFooter.cpp
  src/support/modal/about/footer.cpp)
# The about row names this app's version: the one project(stencil VERSION) declares.
set_source_files_properties(src/support/modal/about/footer.cpp
  PROPERTIES COMPILE_DEFINITIONS "STENCIL_DESKTOP_VERSION=\"${PROJECT_VERSION}\"")

# Motion and widget support split out of their headers: each group is several TUs
# defining one header's members, so every target that uses the header needs the group.
set(STENCIL_MODALREVEAL_SOURCES
  src/support/modal/modalReveal.cpp
  src/support/modal/modalDismiss.cpp
  src/support/display/macWindows.cpp
  src/support/modal/ModalBackdrop.cpp
  src/support/narrow/widthSteps.cpp)
set(STENCIL_APPTOOLTIP_SOURCES
  src/support/tip/AppTooltip.cpp
  src/support/tip/AppTooltipShow.cpp
  src/support/tip/AppTooltipFilter.cpp
  src/support/tip/tipFlight.cpp)

set(STENCIL_CONTROLREVEAL_SOURCES
  src/support/control/reveal/controlReveal.cpp
  src/support/control/reveal/controlRevealShow.cpp
  src/support/control/reveal/revealNeon.cpp
  src/support/control/reveal/revealRow.cpp
  src/support/control/reveal/modeGhost.cpp
  src/support/control/reveal/edgeFlight.cpp
  src/support/control/reveal/controlMotion.cpp
  src/support/control/reveal/controlRevealBar.cpp)

set(STENCIL_DUSTKIT_SOURCES
  src/support/dust/dustKit.cpp
  src/support/dust/dustKitSprites.cpp)

set(STENCIL_LOGOSTAGE_SOURCES
  src/support/logo/logoStageRules.cpp
  src/support/logo/logoStageConfig.cpp
  src/support/logo/logoStageMotion.cpp
  src/support/logo/logoStageCloud.cpp
  src/support/logo/typedLetter.cpp)

# The console text (support/console): the typewriter reveal and the prompt line both consoles type
# into, and the line grammar over commands.json, which travels alone into its headless suite.
set(STENCIL_CONSOLE_GRAMMAR_SOURCES src/support/console/consoleGrammar.cpp)
set(STENCIL_CONSOLETEXT_SOURCES
  src/support/console/TypewriterReveal.cpp
  src/support/console/PromptLine.cpp
  ${STENCIL_CONSOLE_GRAMMAR_SOURCES})

set(STENCIL_FILTERFADE_SOURCES
  src/support/theme/filterFade.cpp
  src/support/theme/filterFadeList.cpp)

# The webcore skin (support/webcore/): its table and rules, the picture, the overlay sheet and
# palette, the pixel icons, and the application look. The window's toggle is app/theme/ThemePainterSkins.cpp.
set(STENCIL_WEBCORE_SOURCES
  src/support/webcore/rules.cpp
  src/support/webcore/image.cpp
  src/support/webcore/stylesheet.cpp
  src/support/webcore/checkArt.cpp
  src/support/webcore/icons.cpp
  src/support/webcore/look.cpp)

# What every session skin shares (support/skin/): the table rules both skins' words are set by, and
# what the framed skins' painters see a widget as.
set(STENCIL_SKIN_SOURCES
  src/support/skin/skinTable.cpp
  src/support/skin/widgetKind.cpp)

# The aqua skin (support/aqua/): its table and rules, the wallpaper, the overlay sheet and palette,
# the glossy icons and the application look. The window's toggle is app/theme/ThemePainterSkins.cpp.
set(STENCIL_AQUA_SOURCES
  src/support/aqua/table.cpp
  src/support/aqua/wallpaper.cpp
  src/support/aqua/sheet.cpp
  src/support/aqua/icons.cpp
  src/support/aqua/indicators.cpp
  src/support/aqua/AquaCheckDelegate.cpp
  src/support/aqua/look.cpp)

# The retrowave skin (support/retrowave/): its tokens from the accent, its table and rules, the picture, the overlay
# sheet and palette, the neon icons, the painted light and its lamps, and the application look. The window's toggle is
# app/theme/ThemePainterSkins.cpp.
set(STENCIL_RETROWAVE_SOURCES
  src/support/retrowave/tokens.cpp
  src/support/retrowave/config.cpp
  src/support/retrowave/geometry.cpp
  src/support/retrowave/scene.cpp
  src/support/retrowave/icons.cpp
  src/support/retrowave/sheet.cpp
  src/support/retrowave/glow.cpp
  src/support/retrowave/rows/rowGlow.cpp
  src/support/retrowave/faces.cpp
  src/support/retrowave/lamps.cpp
  src/support/retrowave/frames.cpp
  src/support/retrowave/ground.cpp
  src/support/retrowave/look.cpp)

# The fractal-noise haze the vice camo, the destiny smoke and the creed fog are cut from (support/haze/).
set(STENCIL_HAZE_SOURCES
  src/support/haze/noise.cpp)

# CSS shadows painted exactly (support/cssShadow/): a box-shadow's offset, blur and spread, and a text-shadow under
# every run of a widget's words or a painter's own label, which the vice, playstencil and feelstencil skins lay.
set(STENCIL_CSSSHADOW_SOURCES
  src/support/cssShadow/box.cpp
  src/support/cssShadow/rounded.cpp
  src/support/cssShadow/textRun.cpp
  src/support/cssShadow/runCache.cpp
  src/support/cssShadow/label.cpp)

# The :focus-visible outline the playstencil and feelstencil skins draw (support/focusRing/): which focus shows it, and
# the per-window layer that strokes it.
set(STENCIL_FOCUSRING_SOURCES
  src/support/focusRing/rings.cpp)

# The vice skin (support/vice/): its tokens from the accent, its table, map picture and word, the overlay sheet and
# palette, the weapon-card icons, the painted cards, rims and tiles, and the application look. The window's toggle is
# app/theme/ThemePainterSkins.cpp.
set(STENCIL_VICE_SOURCES
  src/support/vice/inks.cpp
  src/support/vice/map.cpp
  src/support/vice/mark.cpp
  src/support/vice/icons.cpp
  src/support/vice/camo.cpp
  src/support/vice/paint.cpp
  src/support/vice/sheet.cpp
  src/support/vice/shadow.cpp
  src/support/vice/text.cpp
  src/support/vice/frames.cpp
  src/support/vice/outerBar.cpp
  src/support/vice/look.cpp)

# The destiny skin (support/destiny/): its tokens from the accent, its table and rules, the picture, the overlay sheet
# and palette, the silver emblems (runes/), the painted ground, its smoke and panels, and the application look.
set(STENCIL_DESTINY_SOURCES
  src/support/destiny/config.cpp
  src/support/destiny/rules.cpp
  src/support/destiny/sigil.cpp
  src/support/destiny/inks.cpp
  src/support/destiny/runes/shapes.cpp
  src/support/destiny/runes/editing.cpp
  src/support/destiny/runes/documents.cpp
  src/support/destiny/runes/chrome.cpp
  src/support/destiny/icons.cpp
  src/support/destiny/sheet.cpp
  src/support/destiny/ground.cpp
  src/support/destiny/frames.cpp
  src/support/destiny/look.cpp)

# The creed skin (support/creed/): its tokens from the accent, its table and rules, the picture, the page's sea of
# light and sky, the overlay sheet and palette, the key-prompt glyphs, the painted glass, and the application look.
set(STENCIL_CREED_SOURCES
  src/support/creed/config.cpp
  src/support/creed/rules.cpp
  src/support/creed/field.cpp
  src/support/creed/horizon.cpp
  src/support/creed/inks.cpp
  src/support/creed/sea.cpp
  src/support/creed/sky.cpp
  src/support/creed/icons.cpp
  src/support/creed/sheet.cpp
  src/support/creed/frames.cpp
  src/support/creed/litGlyphs.cpp
  src/support/creed/look.cpp)

# The playstencil skin (support/playstencil/): its tokens from the accent, its table and rules, the wave and the
# picture, the overlay sheet and palette, the lit glyphs, the painted sky and glass, and the application look.
set(STENCIL_PLAYSTENCIL_SOURCES
  src/support/playstencil/config.cpp
  src/support/playstencil/rules.cpp
  src/support/playstencil/wave.cpp
  src/support/playstencil/inks.cpp
  src/support/playstencil/glyphs.cpp
  src/support/playstencil/icons.cpp
  src/support/playstencil/sheet.cpp
  src/support/playstencil/sky.cpp
  src/support/playstencil/words.cpp
  src/support/playstencil/frames.cpp
  src/support/playstencil/look.cpp)

# The feelstencil skin (support/feelstencil/): its tokens from the accent, its table and rules, the picture, the overlay
# sheet and palette, the flat pictograms, the painted studio and sheets, the lifted tile, and the application look.
set(STENCIL_FEELSTENCIL_SOURCES
  src/support/feelstencil/config.cpp
  src/support/feelstencil/picture.cpp
  src/support/feelstencil/inks.cpp
  src/support/feelstencil/glyphs.cpp
  src/support/feelstencil/sheet.cpp
  src/support/feelstencil/studio.cpp
  src/support/feelstencil/lift.cpp
  src/support/feelstencil/onTile.cpp
  src/support/swatch/accent.cpp
  src/support/swatch/tileRows.cpp
  src/support/feelstencil/frames.cpp
  src/support/feelstencil/look.cpp)

# The seeded rules are ported value for value: JS never fuses a*b+c, and a fused multiply-add in the 43758× noise hash
# moves a mote by a pixel, so these compile without contraction.
set_source_files_properties(
  src/support/destiny/rules.cpp src/support/destiny/runes/shapes.cpp src/support/destiny/runes/editing.cpp
  src/support/destiny/runes/documents.cpp src/support/destiny/runes/chrome.cpp
  src/support/creed/rules.cpp src/support/creed/field.cpp src/support/playstencil/rules.cpp
  PROPERTIES COMPILE_OPTIONS "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-ffp-contract=off>")

set(STENCIL_THEMESWAP_SOURCES
  src/support/dust/ThemeSwapOverlay.cpp
  src/support/dust/ThemeSwapOverlayPaint.cpp)

# A row's and a keyword chip's own cloud and height slide (support/dust/rowDust.hpp over chipDust.hpp).
set(STENCIL_ROWDUST_SOURCES
  src/support/dust/chipDust.cpp
  src/support/dust/rowDust.cpp)

# Form-control state swaps (support/controlSwap.hpp) are split across three TUs: the
# checkbox/combo pixmaps and bookkeeping, the value-swap cloud overlay, and the app-wide
# event filter. They define one header's members, so they travel together — with the menu
# row's check swap (menuCheckSwap.hpp), which draws on the same constants.
set(STENCIL_CONTROLSWAP_SOURCES
  src/support/control/swap/controlSwap.cpp
  src/support/control/swap/controlSwapValue.cpp
  src/support/control/swap/controlSwapFilter.cpp
  src/support/control/swap/menuCheckSwap.cpp
  src/support/control/swap/checkHold.cpp
  src/support/control/swap/checkNeon.cpp)

# The toggle face swap is split across two TUs defining one header's functions (the
# frame maths and painting, then the live driver); every target that swaps a face needs
# both, so they travel under one name.
set(STENCIL_FACESWAP_SOURCES
  src/support/theme/faceSwap.cpp
  src/support/theme/faceSwapDriver.cpp
  src/support/sheets/solidBorders.cpp)   # a face's sheet goes through solidSheet

# The disintegration cloud (support/DisintegrateOverlay.hpp) is split across five TUs
# defining one class: the maths, the factories, the per-instance state, the paint and the
# three mote flights. Every target that flies dust needs the whole set.
set(STENCIL_DISINTEGRATE_SOURCES
  src/support/motion/DisintegrateOverlay.cpp
  src/support/motion/DisintegrateFactory.cpp
  src/support/motion/DisintegrateState.cpp
  src/support/motion/DisintegratePaint.cpp
  src/support/motion/DisintegrateMotes.cpp)

# Per-icon hover motion (support/icon/iconMotion.hpp) is split across five TUs: the spec
# table read off the glyph canon, the pose maths and markup, the two runners, a painted
# glyph's clock (tab strips), and the app-wide event filter. Every target that hovers an icon needs the set.
set(STENCIL_ICONMOTION_SOURCES
  src/support/icon/iconMotion.cpp
  src/support/icon/iconMotionPose.cpp
  src/support/icon/iconMotionRunner.cpp
  src/support/icon/iconMotionPainted.cpp
  src/support/icon/iconMotionFilter.cpp)

# The per-widget sheets the chat, the window and the dialogs wear (support/sheets/).
set(STENCIL_SHEETS_SOURCES
  src/support/sheets/chatSheets.cpp
  src/support/sheets/windowSheets.cpp
  src/support/sheets/dialogSheets.cpp
  src/support/sheets/pinnedSize.cpp)

list(APPEND STENCIL_GUI_SOURCES
  ${STENCIL_THEME_SOURCES}
  ${STENCIL_SHEETS_SOURCES}
  ${STENCIL_NOTIFY_SOURCES}
  src/support/pageSizeCombo.cpp
  src/support/colorSwatch.cpp
  src/support/toolbarLook/toolbarLayout.cpp
  src/support/toolbarLook/toolbarLayoutMoves.cpp
  src/support/icon/iconInline.cpp
  src/support/cursor/pointerCursor.cpp
  src/support/menu/menuReveal.cpp
  src/support/menu/popupSlide.cpp
  ${STENCIL_MODALREVEAL_SOURCES}
  src/support/genie/GenieGhost.cpp
  src/support/genie/neonPaint.cpp
  src/support/genie/stripPaint.cpp
  src/support/genie/ghostLabel.cpp
  src/support/genie/SurfaceCover.cpp
  src/support/tune/motionTable.cpp
  src/support/modal/hoverResync.cpp
  ${STENCIL_MODALCHROME_SOURCES}
  src/support/menu/SearchCombo.cpp
  src/support/menu/SearchComboPopup.cpp
  src/support/menu/comboAltPeek.cpp
  src/support/tip/altPeek.cpp
  ${STENCIL_APPTOOLTIP_SOURCES}
  ${STENCIL_CONTROLREVEAL_SOURCES}
  ${STENCIL_CONTROLSWAP_SOURCES}
  ${STENCIL_DUSTKIT_SOURCES}
  ${STENCIL_LOGOSTAGE_SOURCES}
  src/support/logo/breathingMark.cpp
  ${STENCIL_CONSOLETEXT_SOURCES}
  ${STENCIL_FILTERFADE_SOURCES}
  ${STENCIL_THEMESWAP_SOURCES}
  ${STENCIL_ROWDUST_SOURCES}
  ${STENCIL_SKIN_SOURCES}
  ${STENCIL_WEBCORE_SOURCES}
  ${STENCIL_AQUA_SOURCES}
  ${STENCIL_RETROWAVE_SOURCES}
  ${STENCIL_HAZE_SOURCES}
  ${STENCIL_CSSSHADOW_SOURCES}
  ${STENCIL_FOCUSRING_SOURCES}
  ${STENCIL_VICE_SOURCES}
  ${STENCIL_DESTINY_SOURCES}
  ${STENCIL_CREED_SOURCES}
  ${STENCIL_PLAYSTENCIL_SOURCES}
  ${STENCIL_FEELSTENCIL_SOURCES}
  ${STENCIL_DISINTEGRATE_SOURCES}
  ${STENCIL_ICONMOTION_SOURCES}
  ${STENCIL_FACESWAP_SOURCES}
  src/support/icon/iconSet.cpp
  src/support/menu/MenuHotkeys.cpp
  src/support/icon/motionIcons.cpp
  src/support/icon/pageFit/pageFitIcons.cpp
  src/support/control/UnderlineTabBar.cpp
  src/support/control/dblReset.cpp
  src/support/aqua/UnderlineTabBarAqua.cpp
  src/support/webcore/UnderlineTabBarWebcore.cpp
  src/support/retrowave/tabs/UnderlineTabBarRetrowave.cpp
  src/support/control/numericInput.cpp
  src/support/drag/iconDrag.cpp
  src/support/drag/iconDragMachine.cpp
  src/support/drag/listItemDrag.cpp
  src/support/drag/dragOverlays.cpp
  src/support/drag/dropGlow.cpp
  src/support/dust/dragDust.cpp
  src/support/drag/markGlow.cpp
  src/support/drag/targetCorner.cpp
  src/support/drag/colorDrag.cpp
  src/support/drag/colorDragCells.cpp
  src/support/drag/dropSpots.cpp
  src/support/drag/sizeDrag.cpp
  src/support/share/exportPreview.cpp
  src/support/share/menuDoubleClick.cpp
  src/support/session/SessionLease.cpp
  resources/app.qrc)
