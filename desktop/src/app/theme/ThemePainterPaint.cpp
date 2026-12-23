// ThemePainter's theme pass: paint() and the restyling that follows a theme, accent or skin change, each tint read
// off one palette built for the pass; the skin's answers come through the installed look strategy.
// Browser twin: ui/bindings/theme.js and the sessions under ui/skin/.
#include "ThemePainter.hpp"
#include "MainWindow.hpp"
#include "SiblingWindows.hpp"
#include "../../support/look/LookRooms.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/skin/skinMetrics.hpp"
#include "../../support/skin/skinFont.hpp"
#include "../../support/retrowave/tokens.hpp"
#include "../../support/skinPrefs.hpp"
#include "ProjectTitleController.hpp"
#include "ChatSessionController.hpp"
#include "ChatFullscreen.hpp"
#include "ToastStack.hpp"
#include "toolbarMetrics.hpp"
#include "CanvasWidget.hpp"
#include "CanvasTooltip.hpp"
#include "../../support/sheets/windowSheets.hpp"
#include "../../support/sheets/solidBorders.hpp"
#include "../../support/dockGrip.hpp"
#include "DropZonesOverlay.hpp"
#include "ChatMenuPanel.hpp"
#include "ScriptMenuPanel.hpp"
#include "iconSet.hpp"
#include "IncognitoOverlay.hpp"
#include "LogoHoverFx.hpp"
#include "Notifications.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "theme.hpp"
#include "PillScrollBars.hpp"
#include "tipContent.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/dust/ThemeSwapOverlay.hpp"
#include "../../support/modal/ModalBackdrop.hpp"

#include <QComboBox>
#include <QCursor>
#include <QScrollArea>
#include <QToolButton>
#include <utility>

namespace stencil::gui {

  namespace {
    // `isFresh`: a window's first paint re-polishes the widgets it built before it, whatever is applied.
    void restyleAppOnce(const QWidget& w, bool dark, const QString& accent, const QString& themeMode, bool isFresh) {
      support::WornSheet& applied = support::lookSlot<support::WornSheet>();
      const int skin = int(support::skin());
      if (!isFresh && !applied.sheet.isEmpty() && applied.dark == dark && applied.skin == skin &&
          applied.accent == accent && support::sheetOver(w) == applied.sheet)
        return;
      QString sheet = support::skinLook().stylesheet(dark, accent);
      if (sheet.isEmpty()) sheet = buildStylesheet(dark, accent);
      // Every translucent border on more than one side, made one whole ring (support/sheets/solidBorders.hpp).
      const Palette pal = themePalette(dark, accent);
      const QColor ground = pal.bgContainer.alpha() == 255 ? pal.bgContainer : pal.bgPage;
      support::setSheetGround(ground);
      sheet = support::solidBorders(sheet, ground);
      applied = support::WornSheet{dark, skin, accent, themeMode, sheet, buildQPalette(dark, accent)};
      support::dressSheets();
    }
  }  // namespace

  void ThemePainter::paint(bool keyed) {
    if (hooks.painted->held) return;
    const support::LookScope worn(&w);
    // A preview paints an accent the settings pass never saw (previewAccent).
    if (const auto& on = support::lookSlot<support::WornSheet>(); !on.sheet.isEmpty() && on.accent != hooks.settings->accentColor)
      support::LookRooms::own(&w, hooks.projectHost->incognito);
    support::lookSlot<support::WornSheet>().themeMode = hooks.settings->themeMode;   // its palette may not move with it
    const bool dark = paintingDark();
    const QString accent = hooks.settings->accentColor;
    support::setSkinDark(dark);   // before any icon is asked for: the skin's art has two faces
    support::wearBodyFont();
    support::applySkinMetrics(hooks.editor());
    // What the palette pass paints from; the macOS menu retint also reads the menu bar and theme mode.
    const QString passKey = QStringLiteral("%1|%2|%3|%4|%5").arg(int(dark)).arg(accent).arg(int(support::skin()))
                                .arg(int(hooks.settings->nativeMenuBar)).arg(hooks.settings->themeMode);
    if (keyed && hooks.painted->done && passKey == hooks.painted->passKey && !hooks.painted->swapping()) {
      const Palette pal = themePalette(dark, accent);
      restyleSettingsLook(pal, support::skinLook().iconInk(pal, dark));
      return;
    }
    hooks.painted->passKey = passKey;
    // A real palette change gets the browser's flood-from-the-centre wipe. Never under reduced
    // motion, and never while one is in flight - stacking snapshots tore the window.
    const bool paletteMoved = dark != hooks.painted->dark || accent != hooks.painted->accent;
    // Under CLI mode the stage paints the Zig console's own wipe, so no flood goes over it.
    const bool swapping = hooks.painted->done && !support::motionReduced() && !hooks.painted->swapping() && paletteMoved &&
                          !hooks.painted->silent && !hooks.console->cliModeOn();
    ThemeSwapOverlay* wipe = nullptr;
    QList<QPointer<ThemeSwapOverlay>> wipes;
    if (swapping) {
      const bool themeFlipped = dark != hooks.painted->dark;
      const QPoint origin = wipeOrigin(themeFlipped);
      // Its open dialogs too; an accent alone pours from the top; the wake takes the palette being erased, read first.
      const Palette old = themePalette(hooks.painted->dark, hooks.painted->accent);
      // Photographed in the face being left: a skin's moving sky paints from the face in force, not the sheet.
      support::setSkinDark(hooks.painted->dark);
      wipes = ThemeSwapOverlay::captureWindows(&w, origin, old.accent, old.textKey, hooks.painted->dark, !themeFlipped);
      support::setSkinDark(dark);
      hooks.painted->wipe = wipe = wipes.value(0);
    }
    // The global re-polish depends only on (dark, accent); keyed off paletteMoved, not `swapping`:
    // a change mid-wipe skips the wipe but must still restyle.
    const bool isFresh = !hooks.painted->done;
    const bool restyleApp = isFresh || paletteMoved;
    const bool repolishAll = isFresh && !std::exchange(hooks.painted->redress, false);   // a first paint; a redress only when the sheet moved
    hooks.painted->done = true;
    hooks.painted->dark = dark;
    hooks.painted->accent = accent;
    // Application level so menus, popups and native chrome are themed too; a widget-level sheet
    // left the menubar unthemed on Fedora. Once per look app-wide: a sibling's echo finds it applied.
    if (restyleApp) restyleAppOnce(w, dark, accent, hooks.settings->themeMode, repolishAll);
    // Tooltips are rich text with literal colours (tipContent.hpp), re-taken from the palette on
    // every swap.
    const Palette pal = themePalette(dark, accent);   // built once for the pass: every tint below reads it
    setTooltipPalette(pal);
    if (hooks.overlays->tooltip) hooks.overlays->tooltip->restyle();   // the canvas readout follows the skin
    const auto [first, second] = support::skinLook().particleStops(accentPrimary(accent), pal, dark);
    support::setParticlePalette(first, second, dark);
    // An open accent popover keeps its ✓ on the applied accent, whichever route moved it.
    remarkAccentPopover();
    // Scrollbar thumbs are painted pills (support/control/PillScrollBars.hpp); a stylesheet cannot round
    // or accent them.
    // Retrowave's are tubes: the edge colour ringed in the neon, all neon under the pointer, over the deep track.
    const support::SkinLookStrategy::ThumbInk thumb = support::skinLook().thumbInk();
    ScrollBarPill::setTube(thumb.tubeGround, thumb.tubeRing);
    ScrollBarPill::setColors(thumb.rest.isValid() ? thumb.rest : canvasScrollThumb(dark),
                             thumb.hot.isValid() ? thumb.hot : canvasScrollThumbHover(dark, accent));
    restyleParts(pal, dark);

    // Settings' live accent/theme rows restyle a window its modal backdrop froze on open; with
    // nothing moved, re-photographing it only made the blurred backdrop blink.
    if (restyleApp)
      support::ModalBackdrop::retakeOn(&w, wipe ? QList<QWidget*>{wipe} : QList<QWidget*>{});

    for (const QPointer<ThemeSwapOverlay>& fx : wipes) if (fx) fx->start();
  }

  // Start the wipe at the icon that owns the change, as the browser blooms from its toggle; the
  // cursor may be up at the menu bar.
  QPoint ThemePainter::wipeOrigin(bool themeFlipped) {
    QWidget* anchor = themeFlipped ? hooks.buttonForAction(hooks.acts->theme) : nullptr;
    if (!anchor) anchor = hooks.tools->logoBtn;
    QPoint origin(-1, -1);
    if (anchor && anchor->isVisible())
      origin = anchor->mapTo(&w, anchor->rect().center());
    else {
      const QPoint c = w.mapFromGlobal(QCursor::pos());   // last resort: the pointer
      if (w.rect().contains(c)) origin = c;
    }
    return origin;
  }

  void ThemePainter::restyleParts(const Palette& pal, bool dark) {
    const QString& accent = hooks.painted->accent;
    hooks.canvas()->setDark(dark);
    hooks.canvas()->setAccent(accent);
    hooks.overlays->incognito->setTheme(dark, accent);
    if (hooks.overlays->dropZones) hooks.overlays->dropZones->setColors(pal.accent, pal.textKey, pal.textMuted, pal.bgContainer);
    hooks.console->onThemeApplied();
    if (hooks.dockChrome->panelGrip || hooks.dockChrome->chatEdge) {
      const support::SkinLookStrategy::GripInk grip = support::skinLook().gripInk(pal, dark);
      if (hooks.dockChrome->panelGrip) hooks.dockChrome->panelGrip->setColors(grip.rest, grip.lit);
      if (hooks.dockChrome->chatEdge) hooks.dockChrome->chatEdge->setColors(grip.rest, grip.lit);
    }
    hooks.acts->theme->setText(dark ? "Light Theme" : "Dark Theme");

    const QColor iconCol = support::skinLook().iconInk(pal, dark);
    styleActionIcons(dark, iconCol);
    // styleActionIcons() reset the copy/save glyphs; re-apply the split-compare override on top.
    hooks.exportMenus->syncSplitCopyDownloadSlot();
    retintMenuIconsForSystem(dark, iconCol);
    // A row's ✕ is red, or under a neon skin lit like every glyph (browser tiles.css: the coord table's buttons in --rw-c).
    if (hooks.selPanel()) hooks.selPanel()->restyleIcons(iconCol, support::skinTraits().hasNeonGlyphs ? iconCol : pal.danger);
    if (hooks.selectedLineBar()) hooks.selectedLineBar()->restyleIcons(iconCol);
    restyleSettingsLook(pal, iconCol);
    const QColor menuInk = support::skinTraits().hasNeonGlyphs ? iconCol : QColor();   // tiles.css: menu glyphs lit too
    if (hooks.chatDock()) hooks.chatDock()->restyleIcons(pal, menuInk);
    if (hooks.fullscreen->state.chat) hooks.fullscreen->state.chat->restyle(pal);
    if (hooks.chatSession()->chatMenuPanel)
      asChatMenu(hooks.chatSession()->chatMenuPanel)->restyle(pal, menuInk);
    if (hooks.ctxMenu->scriptPanel)
      asScriptMenu(hooks.ctxMenu->scriptPanel)->restyle(pal);
    if (hooks.tools->logoBtn) hooks.tools->logoBtn->setIcon(QIcon(makeLogoPixmap(HEADER_LOGO)));   // frame tracks the accent colour
    if (hooks.tools->logoFx) asLogoFx(hooks.tools->logoFx)->themeChanged();   // mid-hover accent cycle: fx keeps the pixels
    if (hooks.notify())
      hooks.notify()->toasts()->setColors(pal.accent, pal.danger);
  }

}  // namespace stencil::gui
